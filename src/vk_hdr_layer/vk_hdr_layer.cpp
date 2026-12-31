// VK_LAYER_TSR_hdr: a Vulkan layer of Twin Snakes Decomp's own, loaded only into the game (main.cpp
// points the Vulkan loader at it: an implicit layer enabled by TSR_HDR_LAYER=1, found before - so
// above - gamescope's WSI layer). Dawn's Vulkan swap chains always use the sRGB color space and Dawn
// has no setting for another, so for HDR output
// (Linux, the Steam Deck's gamescope; Windows when Vulkan is used) this layer
//   - turns on VK_EXT_swapchain_colorspace (the HDR color spaces) when the instance is created,
//   - shows Dawn the HDR formats the surface offers - R16G16B16A16_SFLOAT with scRGB, A2B10G10R10
//     with HDR10 - also under the sRGB color space Dawn looks for, and notes which it saw, and
//   - creates a swap chain of such a format in the HDR color space while the game asked for HDR
//     (tsr_hdr_layer_set_mode), so what Aurora writes (scRGB, or PQ in BT.2020) is shown as HDR.
// Everything else passes through. MIT, as the rest of Twin Snakes Decomp.
#include <vulkan/vk_layer.h>
#include <vulkan/vulkan.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>

#ifdef _WIN32
#define TSR_EXPORT extern "C" __declspec(dllexport)
#else
#define TSR_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace {

template <typename T>
void* dispatchKey(T handle) {
  return *reinterpret_cast<void**>(handle);
}

struct InstanceData {
  PFN_vkGetInstanceProcAddr gipa = nullptr;
  PFN_vkDestroyInstance destroy = nullptr;
  PFN_vkGetPhysicalDeviceSurfaceFormatsKHR formats = nullptr;
  PFN_vkGetPhysicalDeviceSurfaceFormats2KHR formats2 = nullptr;
};
struct DeviceData {
  PFN_vkGetDeviceProcAddr gdpa = nullptr;
  PFN_vkDestroyDevice destroy = nullptr;
  PFN_vkCreateSwapchainKHR createSwapchain = nullptr;
};

std::mutex g_lock;
std::unordered_map<void*, InstanceData> g_instances;
std::unordered_map<void*, DeviceData> g_devices;
std::atomic<int> g_mode{0};  // asked by the game: 0 SDR, 1 scRGB, 2 HDR10
std::atomic<int> g_caps{0};  // offered by the last surface asked: bit 0 scRGB, bit 1 HDR10
std::atomic<int> g_used{0};  // the last swap chain made: 0 sRGB, 1 scRGB, 2 HDR10
std::atomic<int> g_colorspaceExt{-1};  // VK_EXT_swapchain_colorspace on the instance: 1 yes, 0 no
std::atomic<VkFormat> g_hdr10Format{VK_FORMAT_A2B10G10R10_UNORM_PACK32};

InstanceData instanceData(void* key) {
  std::lock_guard lock{g_lock};
  const auto it = g_instances.find(key);
  return it == g_instances.end() ? InstanceData{} : it->second;
}
DeviceData deviceData(void* key) {
  std::lock_guard lock{g_lock};
  const auto it = g_devices.find(key);
  return it == g_devices.end() ? DeviceData{} : it->second;
}

// The surface's formats with the HDR ones also listed under the sRGB color space (what Dawn uses)
template <typename F>
std::vector<VkSurfaceFormatKHR> withHdr(F&& query) {
  std::vector<VkSurfaceFormatKHR> v = query();
  bool scrgb = false, hdr10 = false;
  VkFormat h10 = VK_FORMAT_A2B10G10R10_UNORM_PACK32;
  for (const auto& f : v) {
    if (f.colorSpace == VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT && f.format == VK_FORMAT_R16G16B16A16_SFLOAT) scrgb = true;
    if (f.colorSpace == VK_COLOR_SPACE_HDR10_ST2084_EXT && f.format == VK_FORMAT_A2B10G10R10_UNORM_PACK32) {
      hdr10 = true;
      h10 = f.format;
    }
  }
  g_caps.store((scrgb ? 1 : 0) | (hdr10 ? 2 : 0));
  g_hdr10Format.store(h10);
  const auto add = [&](VkFormat fmt) {
    for (const auto& f : v)
      if (f.format == fmt && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) return;
    v.push_back({fmt, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR});
  };
  if (scrgb) add(VK_FORMAT_R16G16B16A16_SFLOAT);
  if (hdr10) add(h10);
  return v;
}

VKAPI_ATTR VkResult VKAPI_CALL SurfaceFormats(VkPhysicalDevice pd, VkSurfaceKHR surface, uint32_t* count,
                                              VkSurfaceFormatKHR* out) {
  const InstanceData id = instanceData(dispatchKey(pd));
  if (!id.formats) return VK_ERROR_INITIALIZATION_FAILED;
  VkResult err = VK_SUCCESS;
  const auto v = withHdr([&] {
    uint32_t n = 0;
    err = id.formats(pd, surface, &n, nullptr);
    std::vector<VkSurfaceFormatKHR> r(n);
    if (err == VK_SUCCESS && n) err = id.formats(pd, surface, &n, r.data());
    r.resize(n);
    return r;
  });
  if (err != VK_SUCCESS && err != VK_INCOMPLETE) return err;
  if (!out) {
    *count = static_cast<uint32_t>(v.size());
    return VK_SUCCESS;
  }
  const uint32_t n = std::min<uint32_t>(*count, static_cast<uint32_t>(v.size()));
  std::memcpy(out, v.data(), n * sizeof(VkSurfaceFormatKHR));
  *count = n;
  return n < v.size() ? VK_INCOMPLETE : VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL SurfaceFormats2(VkPhysicalDevice pd, const VkPhysicalDeviceSurfaceInfo2KHR* info,
                                               uint32_t* count, VkSurfaceFormat2KHR* out) {
  const InstanceData id = instanceData(dispatchKey(pd));
  if (!id.formats2) return VK_ERROR_INITIALIZATION_FAILED;
  VkResult err = VK_SUCCESS;
  const auto v = withHdr([&] {
    uint32_t n = 0;
    err = id.formats2(pd, info, &n, nullptr);
    std::vector<VkSurfaceFormat2KHR> r(n, VkSurfaceFormat2KHR{VK_STRUCTURE_TYPE_SURFACE_FORMAT_2_KHR});
    if (err == VK_SUCCESS && n) err = id.formats2(pd, info, &n, r.data());
    r.resize(n);
    std::vector<VkSurfaceFormatKHR> f;
    for (const auto& e : r) f.push_back(e.surfaceFormat);
    return f;
  });
  if (err != VK_SUCCESS && err != VK_INCOMPLETE) return err;
  if (!out) {
    *count = static_cast<uint32_t>(v.size());
    return VK_SUCCESS;
  }
  const uint32_t n = std::min<uint32_t>(*count, static_cast<uint32_t>(v.size()));
  for (uint32_t i = 0; i < n; ++i) out[i].surfaceFormat = v[i];
  *count = n;
  return n < v.size() ? VK_INCOMPLETE : VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL CreateSwapchain(VkDevice device, const VkSwapchainCreateInfoKHR* ci,
                                               const VkAllocationCallbacks* alloc, VkSwapchainKHR* out) {
  const DeviceData dd = deviceData(dispatchKey(device));
  if (!dd.createSwapchain) return VK_ERROR_INITIALIZATION_FAILED;
  VkSwapchainCreateInfoKHR c = *ci;
  int used = 0;
  const int mode = g_mode.load(), caps = g_caps.load();
  if (c.imageColorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
    if (mode == 1 && (caps & 1) && c.imageFormat == VK_FORMAT_R16G16B16A16_SFLOAT) {
      c.imageColorSpace = VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT;
      used = 1;
    } else if (mode == 2 && (caps & 2) && c.imageFormat == g_hdr10Format.load()) {
      c.imageColorSpace = VK_COLOR_SPACE_HDR10_ST2084_EXT;
      used = 2;
    }
  }
  const VkResult r = dd.createSwapchain(device, &c, alloc, out);
  if (r == VK_SUCCESS) g_used.store(used);
  return r;
}

VKAPI_ATTR void VKAPI_CALL DestroyDevice(VkDevice device, const VkAllocationCallbacks* alloc) {
  const void* key = dispatchKey(device);
  const DeviceData dd = deviceData(const_cast<void*>(key));
  {
    std::lock_guard lock{g_lock};
    g_devices.erase(const_cast<void*>(key));
  }
  if (dd.destroy) dd.destroy(device, alloc);
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL GetDeviceProcAddr(VkDevice device, const char* name);

VKAPI_ATTR VkResult VKAPI_CALL CreateDevice(VkPhysicalDevice pd, const VkDeviceCreateInfo* ci,
                                            const VkAllocationCallbacks* alloc, VkDevice* out) {
  auto* link = static_cast<VkLayerDeviceCreateInfo*>(const_cast<void*>(ci->pNext));
  while (link && !(link->sType == VK_STRUCTURE_TYPE_LOADER_DEVICE_CREATE_INFO && link->function == VK_LAYER_LINK_INFO))
    link = static_cast<VkLayerDeviceCreateInfo*>(const_cast<void*>(link->pNext));
  if (!link) return VK_ERROR_INITIALIZATION_FAILED;
  const PFN_vkGetInstanceProcAddr gipa = link->u.pLayerInfo->pfnNextGetInstanceProcAddr;
  const PFN_vkGetDeviceProcAddr gdpa = link->u.pLayerInfo->pfnNextGetDeviceProcAddr;
  link->u.pLayerInfo = link->u.pLayerInfo->pNext;
  const auto create = reinterpret_cast<PFN_vkCreateDevice>(gipa(VK_NULL_HANDLE, "vkCreateDevice"));
  if (!create) return VK_ERROR_INITIALIZATION_FAILED;
  const VkResult r = create(pd, ci, alloc, out);
  if (r != VK_SUCCESS) return r;
  DeviceData dd;
  dd.gdpa = gdpa;
  dd.destroy = reinterpret_cast<PFN_vkDestroyDevice>(gdpa(*out, "vkDestroyDevice"));
  dd.createSwapchain = reinterpret_cast<PFN_vkCreateSwapchainKHR>(gdpa(*out, "vkCreateSwapchainKHR"));
  std::lock_guard lock{g_lock};
  g_devices[dispatchKey(*out)] = dd;
  return r;
}

VKAPI_ATTR void VKAPI_CALL DestroyInstance(VkInstance instance, const VkAllocationCallbacks* alloc) {
  void* key = dispatchKey(instance);
  const InstanceData id = instanceData(key);
  {
    std::lock_guard lock{g_lock};
    g_instances.erase(key);
  }
  if (id.destroy) id.destroy(instance, alloc);
}

VKAPI_ATTR VkResult VKAPI_CALL CreateInstance(const VkInstanceCreateInfo* ci, const VkAllocationCallbacks* alloc,
                                              VkInstance* out) {
  auto* link = static_cast<VkLayerInstanceCreateInfo*>(const_cast<void*>(ci->pNext));
  while (link && !(link->sType == VK_STRUCTURE_TYPE_LOADER_INSTANCE_CREATE_INFO && link->function == VK_LAYER_LINK_INFO))
    link = static_cast<VkLayerInstanceCreateInfo*>(const_cast<void*>(link->pNext));
  if (!link) return VK_ERROR_INITIALIZATION_FAILED;
  const PFN_vkGetInstanceProcAddr gipa = link->u.pLayerInfo->pfnNextGetInstanceProcAddr;
  VkLayerInstanceLink* const next = link->u.pLayerInfo->pNext;
  link->u.pLayerInfo = next;
  const auto create = reinterpret_cast<PFN_vkCreateInstance>(gipa(VK_NULL_HANDLE, "vkCreateInstance"));
  if (!create) return VK_ERROR_INITIALIZATION_FAILED;
  // the HDR color spaces: VK_EXT_swapchain_colorspace, if Dawn did not ask for it and the system has it
  std::vector<const char*> exts(ci->ppEnabledExtensionNames, ci->ppEnabledExtensionNames + ci->enabledExtensionCount);
  bool have = false;
  for (const char* e : exts) have |= std::strcmp(e, VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME) == 0;
  VkResult r;
  if (have) {
    r = create(ci, alloc, out);
  } else {
    exts.push_back(VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME);
    VkInstanceCreateInfo with = *ci;
    with.enabledExtensionCount = static_cast<uint32_t>(exts.size());
    with.ppEnabledExtensionNames = exts.data();
    r = create(&with, alloc, out);
    have = r == VK_SUCCESS;
    if (r == VK_ERROR_EXTENSION_NOT_PRESENT) {
      link->u.pLayerInfo = next;  // (the layers below moved it along: from here again)
      r = create(ci, alloc, out);
    }
  }
  if (r != VK_SUCCESS) return r;
  g_colorspaceExt.store(have ? 1 : 0);
  InstanceData id;
  id.gipa = gipa;
  id.destroy = reinterpret_cast<PFN_vkDestroyInstance>(gipa(*out, "vkDestroyInstance"));
  id.formats = reinterpret_cast<PFN_vkGetPhysicalDeviceSurfaceFormatsKHR>(gipa(*out, "vkGetPhysicalDeviceSurfaceFormatsKHR"));
  id.formats2 = reinterpret_cast<PFN_vkGetPhysicalDeviceSurfaceFormats2KHR>(gipa(*out, "vkGetPhysicalDeviceSurfaceFormats2KHR"));
  std::lock_guard lock{g_lock};
  g_instances[dispatchKey(*out)] = id;
  return r;
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL GetInstanceProcAddr(VkInstance instance, const char* name);

PFN_vkVoidFunction ownFunction(const char* name) {
#define TSR_HOOK(fn, impl)                                                                                             \
  if (std::strcmp(name, fn) == 0) return reinterpret_cast<PFN_vkVoidFunction>(impl)
  TSR_HOOK("vkGetInstanceProcAddr", GetInstanceProcAddr);
  TSR_HOOK("vkGetDeviceProcAddr", GetDeviceProcAddr);
  TSR_HOOK("vkCreateInstance", CreateInstance);
  TSR_HOOK("vkDestroyInstance", DestroyInstance);
  TSR_HOOK("vkCreateDevice", CreateDevice);
  TSR_HOOK("vkDestroyDevice", DestroyDevice);
  TSR_HOOK("vkGetPhysicalDeviceSurfaceFormatsKHR", SurfaceFormats);
  TSR_HOOK("vkGetPhysicalDeviceSurfaceFormats2KHR", SurfaceFormats2);
  TSR_HOOK("vkCreateSwapchainKHR", CreateSwapchain);
#undef TSR_HOOK
  return nullptr;
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL GetDeviceProcAddr(VkDevice device, const char* name) {
  if (std::strcmp(name, "vkGetDeviceProcAddr") == 0 || std::strcmp(name, "vkDestroyDevice") == 0 ||
      std::strcmp(name, "vkCreateSwapchainKHR") == 0)
    return ownFunction(name);
  const DeviceData dd = deviceData(dispatchKey(device));
  return dd.gdpa ? dd.gdpa(device, name) : nullptr;
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL GetInstanceProcAddr(VkInstance instance, const char* name) {
  if (const auto own = ownFunction(name)) return own;
  if (!instance) return nullptr;
  const InstanceData id = instanceData(dispatchKey(instance));
  return id.gipa ? id.gipa(instance, name) : nullptr;
}

} // namespace

// --- for the game (found in the layer the loader loaded: dlopen / GetModuleHandle) -------------------
TSR_EXPORT void tsr_hdr_layer_set_mode(int mode) { g_mode.store(mode); }
TSR_EXPORT int tsr_hdr_layer_caps() { return g_caps.load(); }
TSR_EXPORT int tsr_hdr_layer_used() { return g_used.load(); }
TSR_EXPORT int tsr_hdr_layer_colorspace_ext() { return g_colorspaceExt.load(); }

// --- the loader's interface ------------------------------------------------------------------------
TSR_EXPORT VKAPI_ATTR VkResult VKAPI_CALL vkNegotiateLoaderLayerInterfaceVersion(VkNegotiateLayerInterface* v) {
  if (!v || v->sType != LAYER_NEGOTIATE_INTERFACE_STRUCT) return VK_ERROR_INITIALIZATION_FAILED;
  if (v->loaderLayerInterfaceVersion >= 2) {
    v->pfnGetInstanceProcAddr = GetInstanceProcAddr;
    v->pfnGetDeviceProcAddr = GetDeviceProcAddr;
    v->pfnGetPhysicalDeviceProcAddr = nullptr;
  }
  if (v->loaderLayerInterfaceVersion > 2) v->loaderLayerInterfaceVersion = 2;
  return VK_SUCCESS;
}

TSR_EXPORT VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance instance, const char* name) {
  return GetInstanceProcAddr(instance, name);
}

TSR_EXPORT VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetDeviceProcAddr(VkDevice device, const char* name) {
  return GetDeviceProcAddr(device, name);
}

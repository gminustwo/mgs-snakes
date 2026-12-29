# Online co-op's transport for the Windows build (src/runtime/netrelay.cpp): libdatachannel (WebRTC
# data channels and the room service's WebSocket) with libjuice, usrsctp and plog, over Mbed TLS.
# Static libraries from pinned sources (SHA-256 checked), compiled with clang-cl like the port.
#   powershell -ExecutionPolicy Bypass -File tools\build_netdeps.ps1 [-Prefix build\netdeps-win]
# CMake finds them there (R2_NETDEPS); without them online co-op is left out of the build.
param([string]$Prefix = "", [string]$Sources = "", [int]$Jobs = 0)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if (-not $Prefix) { $Prefix = Join-Path $root "build\netdeps-win" }
if (-not $Sources) { $Sources = Join-Path $root "build\netdeps-src" }
if (-not $Jobs) { $Jobs = [Math]::Max(2, [int]($env:NUMBER_OF_PROCESSORS / 2)) }
if (Test-Path "$Prefix\lib\datachannel.lib") { Write-Host "netdeps: built ($Prefix)"; exit 0 }
New-Item -ItemType Directory -Force $Prefix, $Sources, "$Prefix\lib", "$Prefix\include", "$Prefix\licenses" | Out-Null

$ldc = "0.24.9"; $mbed = "3.6.8"
$juice = "9924b454794e00237192c799b7d07d9c7b00af2e"
$sctp = "6a768c4618ca2442cfda21064075f84ff94c1863"
$plog = "94899e0b926ac1b0f4750bfbd495167b4a6ae9ef"
function Get-Source($url, $sha, $file) {
    $to = Join-Path $Sources $file
    if (-not (Test-Path $to)) { curl.exe -fsSL --proto "=https" -o "$to.part" $url; if ($LASTEXITCODE) { throw "download: $url" }; Move-Item "$to.part" $to }
    if ((Get-FileHash $to -Algorithm SHA256).Hash -ne $sha) { throw "checksum: $file" }
}
$gh = "https://github.com"
Get-Source "$gh/paullouisageneau/libdatachannel/archive/refs/tags/v$ldc.tar.gz" 8ac109b6b490942d9b4852885f6269fd4718332069acf8b5c0339d935fa7f0fe "libdatachannel-$ldc.tar.gz"
Get-Source "$gh/paullouisageneau/libjuice/archive/$juice.tar.gz" fae77ffe265e7d0634d70b19fe4d1b19de7268a2f89b48691a49768095f00338 "libjuice-$($juice.Substring(0,7)).tar.gz"
Get-Source "$gh/paullouisageneau/usrsctp/archive/$sctp.tar.gz" ffa7076ee8b93d10a7048af9a45be38bf45f3b05cecfa4334c087120898be1ed "usrsctp-$($sctp.Substring(0,7)).tar.gz"
Get-Source "$gh/SergiusTheBest/plog/archive/$plog.tar.gz" 92a08bce559b5f28aa88d3fd9071567414b9f43a83fe2a05a6dd14f1da536072 "plog-$($plog.Substring(0,7)).tar.gz"
Get-Source "$gh/Mbed-TLS/mbedtls/releases/download/mbedtls-$mbed/mbedtls-$mbed.tar.bz2" bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b "mbedtls-$mbed.tar.bz2"

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
}
$cl = @("$vs\VC\Tools\Llvm\x64\bin\clang-cl.exe", "$env:ProgramFiles\LLVM\bin\clang-cl.exe", "C:\msys64\ucrt64\bin\clang-cl.exe", "C:\msys64\clang64\bin\clang-cl.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $cl) { throw "clang-cl not found" }
$ninja = (Get-Command ninja -ErrorAction SilentlyContinue).Source
if (-not $ninja) { $ninja = "C:\msys64\ucrt64\bin\ninja.exe" }
if (Test-Path "$env:ProgramFiles\CMake\bin") { $env:PATH = "$env:ProgramFiles\CMake\bin;$env:PATH" }

$b = Join-Path $Prefix "work"
New-Item -ItemType Directory -Force $b | Out-Null
function Expand-Source($file, $to) {
    if (Test-Path $to) { Remove-Item -Recurse -Force $to }
    New-Item -ItemType Directory -Force $to | Out-Null
    & "$env:SystemRoot\System32\tar.exe" -xf (Join-Path $Sources $file) -C $to --strip-components 1
    if ($LASTEXITCODE) { throw "unpack: $file" }
}
function Edit-Source($file, $from, $to) {  # one exact change, checked
    $t = [IO.File]::ReadAllText($file).Replace("`r`n", "`n")
    if (-not $t.Contains($from)) { throw "expected text missing in $file" }
    [IO.File]::WriteAllText($file, $t.Replace($from, $to))
}
# the build folder's name stays out of the libraries (libjuice logs with __FILE__)
$map = "/clang:-ffile-prefix-map=$b=netdeps /clang:-ffile-prefix-map=$($b.Replace('\','/'))=netdeps"
$cm = @("-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_MAKE_PROGRAM=$ninja", "-DCMAKE_C_COMPILER=$cl", "-DCMAKE_CXX_COMPILER=$cl",
    "-DCMAKE_C_FLAGS=$map", "-DCMAKE_CXX_FLAGS=$map /EHsc", "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL", "-DCMAKE_POLICY_DEFAULT_CMP0091=NEW",
    "-DCMAKE_IGNORE_PREFIX_PATH=C:/msys64/ucrt64;C:/msys64/mingw64;C:/msys64/clang64;C:/msys64/usr", "-DCMAKE_DISABLE_FIND_PACKAGE_PkgConfig=ON")
function Invoke-CMake { cmake @args; if ($LASTEXITCODE) { throw "cmake $($args -join ' ')" } }

Expand-Source "mbedtls-$mbed.tar.bz2" "$b\mbedtls"
Edit-Source "$b\mbedtls\include\mbedtls\mbedtls_config.h" "//#define MBEDTLS_SSL_DTLS_SRTP`n" "#define MBEDTLS_SSL_DTLS_SRTP`n"
Invoke-CMake -S "$b\mbedtls" -B "$b\mbedtls\out" @cm -DENABLE_PROGRAMS=OFF -DENABLE_TESTING=OFF -DUSE_SHARED_MBEDTLS_LIBRARY=OFF -DUSE_STATIC_MBEDTLS_LIBRARY=ON -DMBEDTLS_FATAL_WARNINGS=OFF "-DCMAKE_INSTALL_PREFIX=$b\mbedtls-inst"
Invoke-CMake --build "$b\mbedtls\out" -j $Jobs
Invoke-CMake --install "$b\mbedtls\out"

Expand-Source "libdatachannel-$ldc.tar.gz" "$b\ldc"
Expand-Source "libjuice-$($juice.Substring(0,7)).tar.gz" "$b\ldc\deps\libjuice"
Expand-Source "usrsctp-$($sctp.Substring(0,7)).tar.gz" "$b\ldc\deps\usrsctp"
Expand-Source "plog-$($plog.Substring(0,7)).tar.gz" "$b\ldc\deps\plog"
# On Windows libdatachannel turns a wss:// socket's certificate check off (OpenSSL cannot read the
# system's roots); over Mbed TLS with the roots handed in (netrelay.cpp) it works: keep it on.
Edit-Source "$b\ldc\src\impl\websocket.cpp" "#ifdef _WIN32`n`t`tif (std::exchange(verify, false))" "#if defined(_WIN32) && !USE_MBEDTLS`n`t`tif (std::exchange(verify, false))"
Invoke-CMake -S "$b\ldc" -B "$b\ldc\out" @cm -DUSE_MBEDTLS=ON -DNO_MEDIA=ON -DNO_EXAMPLES=ON -DNO_TESTS=ON -DBUILD_SHARED_LIBS=OFF "-DCMAKE_PREFIX_PATH=$b\mbedtls-inst" "-DMbedTLS_ROOT=$b\mbedtls-inst"
Invoke-CMake --build "$b\ldc\out" -j $Jobs --target datachannel-static

Copy-Item "$b\mbedtls-inst\lib\mbed*.lib" "$Prefix\lib"
foreach ($n in "juice", "usrsctp") {
    $f = Get-ChildItem "$b\ldc\out" -Recurse -Filter "$n*.lib" | Select-Object -First 1
    Copy-Item $f.FullName "$Prefix\lib\$n.lib"
}
Copy-Item -Recurse -Force "$b\mbedtls\include\mbedtls", "$b\mbedtls\include\psa", "$b\ldc\include\rtc" "$Prefix\include"
if (-not (Test-Path "$Prefix\include\rtc\version.h")) { Copy-Item (Get-ChildItem "$b\ldc\out" -Recurse -Filter version.h | Select-Object -First 1).FullName "$Prefix\include\rtc" }
$l = "$Prefix\licenses"
Copy-Item "$b\ldc\LICENSE" "$l\libdatachannel-LICENSE.txt"; Copy-Item "$b\ldc\deps\libjuice\LICENSE" "$l\libjuice-LICENSE.txt"
Copy-Item "$b\ldc\deps\usrsctp\LICENSE.md" "$l\usrsctp-LICENSE.md"; Copy-Item "$b\ldc\deps\plog\LICENSE" "$l\plog-LICENSE.txt"
Copy-Item "$b\mbedtls\LICENSE" "$l\mbedtls-LICENSE.txt"
$dc = Get-ChildItem "$b\ldc\out" -Filter "datachannel*.lib" | Select-Object -First 1
Copy-Item $dc.FullName "$Prefix\lib\datachannel.lib"  # (last: its presence says the build is whole)
Write-Host "netdeps: $((Get-ChildItem "$Prefix\lib").Name -join ' ')"

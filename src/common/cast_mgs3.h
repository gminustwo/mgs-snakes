#pragma once
// Metal Gear Solid 3's bodies, from its PlayStation 2 disc
#include "cast_mgs2.h"

namespace cast {

// parts: kind 'm', the name "<stage>:<the model's number in hexadecimal>" (the names behind the numbers are not known)
bool readMgs3(Files& files, const std::vector<Wear>& parts, Body& out, std::string& err);

}  // namespace cast

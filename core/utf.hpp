#pragma once
#include <string>

namespace eink {
std::u32string utf8ToU32(const std::string& s);
std::string u32ToUtf8(const std::u32string& s);
}  // namespace eink

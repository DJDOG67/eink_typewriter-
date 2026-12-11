#pragma once
#include <cstdint>
#include <vector>

namespace eink::fontgen {

// otf 글꼴로 cps의 글자를 64px/44px로 그려 font.bin 형식의 바이트를 만든다.
// 글꼴에 없는 글자는 빠진다. cps는 정렬·중복 제거된다.
std::vector<uint8_t> buildFont(const std::vector<uint8_t>& otf, std::vector<char32_t> cps, int bpp);

// 원고지에 쓰는 기본 글자: ASCII 0x20~0x7E + core/wongoji.cpp 의 문장부호
std::vector<char32_t> basicChars();
std::vector<char32_t> ks2350Hangul();
std::vector<char32_t> allHangul();

}  // namespace eink::fontgen

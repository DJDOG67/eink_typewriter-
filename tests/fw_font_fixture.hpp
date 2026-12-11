#pragma once
#include <fstream>
#include <iterator>
#include <vector>

#include "glyph_font.hpp"
#include "tools/fontgen/font_builder.hpp"

// 테스트용 작은 글꼴 (가 나 다 A . , 와 ASCII 몇 개)
inline eink::fw::GlyphFont& testFont() {
  static std::vector<uint8_t> bin = [] {
    std::ifstream f(EINK_FONT_PATH, std::ios::binary);
    std::vector<uint8_t> otf((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return eink::fontgen::buildFont(otf, {U'가', U'나', U'다', U'A', U'a', U'b', U'.', U',', U' '}, 4);
  }();
  static eink::fw::MemorySource src(bin.data(), bin.size());
  static eink::fw::GlyphFont font;
  if (!font.isOpen()) font.open(src);
  return font;
}

#include "platform/pc/font.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>

#define STB_TRUETYPE_IMPLEMENTATION
#include "third_party/stb_truetype.h"

namespace eink::pc {

Font::Font() : info_(new stbtt_fontinfo{}) {}
Font::~Font() { delete static_cast<stbtt_fontinfo*>(info_); }

bool Font::load(const std::string& path) {
  std::ifstream f(std::filesystem::u8path(path), std::ios::binary);  // 한글 경로
  if (!f) return false;
  data_.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
  if (data_.empty()) return false;
  auto* info = static_cast<stbtt_fontinfo*>(info_);
  const int offset = stbtt_GetFontOffsetForIndex(data_.data(), 0);
  return offset >= 0 && stbtt_InitFont(info, data_.data(), offset) != 0;
}

int Font::ascent(int pixelHeight) const {
  auto* info = static_cast<stbtt_fontinfo*>(info_);
  int a = 0, d = 0, g = 0;
  stbtt_GetFontVMetrics(info, &a, &d, &g);
  return static_cast<int>(a * stbtt_ScaleForPixelHeight(info, static_cast<float>(pixelHeight)));
}

const Glyph& Font::glyph(char32_t cp, int pixelHeight) {
  const auto key = std::make_pair(cp, pixelHeight);
  auto it = cache_.find(key);
  if (it != cache_.end()) return it->second;

  auto* info = static_cast<stbtt_fontinfo*>(info_);
  Glyph g;
  const float scale = stbtt_ScaleForPixelHeight(info, static_cast<float>(pixelHeight));
  int adv = 0, lsb = 0;
  stbtt_GetCodepointHMetrics(info, static_cast<int>(cp), &adv, &lsb);
  g.advance = adv * scale;
  unsigned char* bmp = stbtt_GetCodepointBitmap(info, 0, scale, static_cast<int>(cp), &g.width,
                                                &g.height, &g.xoff, &g.yoff);
  if (bmp) {
    g.alpha.assign(bmp, bmp + g.width * g.height);
    stbtt_FreeBitmap(bmp, nullptr);
  }
  return cache_.emplace(key, std::move(g)).first->second;
}

}  // namespace eink::pc

#include "tools/fontgen/font_builder.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#define STB_TRUETYPE_IMPLEMENTATION
#include "third_party/stb_truetype.h"

namespace eink::fontgen {

namespace {

constexpr int kSizes[2] = {64, 44};

void put32(std::vector<uint8_t>& v, size_t at, uint32_t x) {
  v[at] = x & 0xFF;
  v[at + 1] = (x >> 8) & 0xFF;
  v[at + 2] = (x >> 16) & 0xFF;
  v[at + 3] = (x >> 24) & 0xFF;
}

int clampI8(int v) { return std::max(-128, std::min(127, v)); }

void appendGlyph(std::vector<uint8_t>& out, stbtt_fontinfo& info, char32_t cp, int px, int bpp) {
  const float scale = stbtt_ScaleForPixelHeight(&info, static_cast<float>(px));
  int adv = 0, lsb = 0;
  stbtt_GetCodepointHMetrics(&info, static_cast<int>(cp), &adv, &lsb);
  int w = 0, h = 0, xoff = 0, yoff = 0;
  unsigned char* bmp = stbtt_GetCodepointBitmap(&info, 0, scale, static_cast<int>(cp), &w, &h, &xoff, &yoff);
  w = std::min(w, 255);
  h = std::min(h, 255);
  out.push_back(static_cast<uint8_t>(static_cast<int8_t>(clampI8(xoff))));
  out.push_back(static_cast<uint8_t>(static_cast<int8_t>(clampI8(yoff))));
  out.push_back(static_cast<uint8_t>(bmp ? w : 0));
  out.push_back(static_cast<uint8_t>(bmp ? h : 0));
  out.push_back(static_cast<uint8_t>(std::min(255, static_cast<int>(std::lround(adv * scale)))));
  if (!bmp) return;
  for (int y = 0; y < h; ++y) {
    if (bpp == 1) {
      for (int x = 0; x < w; x += 8) {
        uint8_t b = 0;
        for (int k = 0; k < 8 && x + k < w; ++k)
          if (bmp[y * w + x + k] >= 128) b |= static_cast<uint8_t>(0x80 >> k);
        out.push_back(b);
      }
    } else {
      for (int x = 0; x < w; x += 2) {
        const int a = (bmp[y * w + x] * 15 + 127) / 255;
        const int b = x + 1 < w ? (bmp[y * w + x + 1] * 15 + 127) / 255 : 0;
        out.push_back(static_cast<uint8_t>((a << 4) | b));
      }
    }
  }
  stbtt_FreeBitmap(bmp, nullptr);
}

}  // namespace

std::vector<uint8_t> buildFont(const std::vector<uint8_t>& otf, std::vector<char32_t> cps, int bpp) {
  stbtt_fontinfo info;
  const int offset = stbtt_GetFontOffsetForIndex(otf.data(), 0);
  if (offset < 0 || !stbtt_InitFont(&info, otf.data(), offset)) return {};
  std::sort(cps.begin(), cps.end());
  cps.erase(std::unique(cps.begin(), cps.end()), cps.end());
  cps.erase(std::remove_if(cps.begin(), cps.end(),
                           [&](char32_t c) { return stbtt_FindGlyphIndex(&info, static_cast<int>(c)) == 0 && c != U' '; }),
            cps.end());

  int asc = 0, desc = 0, gap = 0;
  stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
  std::vector<uint8_t> out(14 + cps.size() * 12, 0);
  std::memcpy(out.data(), "EKF1", 4);
  out[4] = static_cast<uint8_t>(bpp == 1 ? 1 : 4);
  out[5] = 2;
  for (int s = 0; s < 2; ++s) {
    out[6 + s] = static_cast<uint8_t>(kSizes[s]);
    out[8 + s] = static_cast<uint8_t>(std::lround(asc * stbtt_ScaleForPixelHeight(&info, static_cast<float>(kSizes[s]))));
  }
  put32(out, 10, static_cast<uint32_t>(cps.size()));
  for (size_t i = 0; i < cps.size(); ++i) {
    const size_t e = 14 + i * 12;
    put32(out, e, static_cast<uint32_t>(cps[i]));
    for (int s = 0; s < 2; ++s) {
      put32(out, e + 4 + 4 * static_cast<size_t>(s), static_cast<uint32_t>(out.size()));
      appendGlyph(out, info, cps[i], kSizes[s], out[4]);
    }
  }
  return out;
}

std::vector<char32_t> basicChars() {
  std::vector<char32_t> v;
  for (char32_t c = 0x20; c <= 0x7E; ++c) v.push_back(c);
  // core/wongoji.cpp 의 문장부호 중 ASCII가 아닌 것
  for (char32_t c : {0x2026, 0x00B7, 0x201C, 0x201D, 0x2018, 0x2019, 0x300C, 0x300D, 0x300E, 0x300F, 0x00AB,
                     0x00BB, 0x3002, 0x3001})
    v.push_back(c);
  return v;
}

std::vector<char32_t> ks2350Hangul() {
  static const char32_t table[] = {
#include "tools/fontgen/ks2350.inc"
  };
  return std::vector<char32_t>(std::begin(table), std::end(table));
}

std::vector<char32_t> allHangul() {
  std::vector<char32_t> v;
  for (char32_t c = 0xAC00; c <= 0xD7A3; ++c) v.push_back(c);
  return v;
}

}  // namespace eink::fontgen

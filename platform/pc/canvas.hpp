#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "platform/pc/font.hpp"

namespace eink::pc {

// ARGB8888 소프트웨어 그림판. 창마다 하나씩 그린 뒤 텍스처로 올린다.
class Canvas {
 public:
  Canvas(int w, int h) : w_(w), h_(h), px_(static_cast<size_t>(w * h), 0xFF000000u) {}
  int width() const { return w_; }
  int height() const { return h_; }
  const uint32_t* pixels() const { return px_.data(); }

  void clear(uint32_t argb);
  void fill(int x, int y, int w, int h, uint32_t argb);
  void frame(int x, int y, int w, int h, int t, uint32_t argb);
  void glyph(const Glyph& g, int penX, int baseline, uint32_t argb);
  // 글자를 그리고 너비를 돌려준다.
  int text(Font& font, const std::u32string& s, int x, int baseline, int size, uint32_t argb);
  int measure(Font& font, const std::u32string& s, int size);

 private:
  int w_, h_;
  std::vector<uint32_t> px_;
};

}  // namespace eink::pc

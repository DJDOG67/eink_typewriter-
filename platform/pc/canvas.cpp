#include "platform/pc/canvas.hpp"

#include <algorithm>

namespace eink::pc {

void Canvas::clear(uint32_t argb) { std::fill(px_.begin(), px_.end(), argb); }

void Canvas::fill(int x, int y, int w, int h, uint32_t argb) {
  const int x0 = std::max(0, x), y0 = std::max(0, y);
  const int x1 = std::min(w_, x + w), y1 = std::min(h_, y + h);
  for (int yy = y0; yy < y1; ++yy)
    for (int xx = x0; xx < x1; ++xx) px_[static_cast<size_t>(yy * w_ + xx)] = argb;
}

void Canvas::frame(int x, int y, int w, int h, int t, uint32_t argb) {
  fill(x, y, w, t, argb);
  fill(x, y + h - t, w, t, argb);
  fill(x, y, t, h, argb);
  fill(x + w - t, y, t, h, argb);
}

void Canvas::glyph(const Glyph& g, int penX, int baseline, uint32_t argb) {
  const uint32_t r = (argb >> 16) & 0xFF, gr = (argb >> 8) & 0xFF, b = argb & 0xFF;
  for (int j = 0; j < g.height; ++j) {
    const int y = baseline + g.yoff + j;
    if (y < 0 || y >= h_) continue;
    for (int i = 0; i < g.width; ++i) {
      const int x = penX + g.xoff + i;
      if (x < 0 || x >= w_) continue;
      const uint32_t a = g.alpha[static_cast<size_t>(j * g.width + i)];
      if (a == 0) continue;
      uint32_t& d = px_[static_cast<size_t>(y * w_ + x)];
      const uint32_t dr = (d >> 16) & 0xFF, dg = (d >> 8) & 0xFF, db = d & 0xFF;
      const uint32_t nr = (r * a + dr * (255 - a)) / 255;
      const uint32_t ng = (gr * a + dg * (255 - a)) / 255;
      const uint32_t nb = (b * a + db * (255 - a)) / 255;
      d = 0xFF000000u | (nr << 16) | (ng << 8) | nb;
    }
  }
}

int Canvas::text(Font& font, const std::u32string& s, int x, int baseline, int size, uint32_t argb) {
  float pen = static_cast<float>(x);
  for (char32_t c : s) {
    const Glyph& g = font.glyph(c, size);
    glyph(g, static_cast<int>(pen + 0.5f), baseline, argb);
    pen += g.advance;
  }
  return static_cast<int>(pen + 0.5f) - x;
}

int Canvas::measure(Font& font, const std::u32string& s, int size) {
  float pen = 0;
  for (char32_t c : s) pen += font.glyph(c, size).advance;
  return static_cast<int>(pen + 0.5f);
}

}  // namespace eink::pc

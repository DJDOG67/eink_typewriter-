#pragma once
#include <cstdint>

#include "core/wongoji.hpp"
#include "glyph_font.hpp"

namespace eink::fw {

// 원고지 기하 — PC 시뮬레이터(platform/pc/sdl_display.cpp)와 같은 값
constexpr int kScreenW = 1872, kScreenH = 1404;
constexpr int kCell = 80, kPitch = 120, kLeft = 136, kTop = 102, kLine = 2;
constexpr int kCellBoxH = 92;  // 칸 80 + 커서 줄까지

// 4비트 회색: 0 = 검정, 15 = 흰색
constexpr uint8_t kGrayBg = 13, kGrayGrid = 11, kGrayInk = 1, kGrayBlack = 0;

struct Rect {
  int x = 0, y = 0, w = 0, h = 0;
  bool operator==(const Rect& o) const { return x == o.x && y == o.y && w == o.w && h == o.h; }
};
Rect cellRect(int row, int col);  // col은 kCols(줄 끝 커서)까지
Rect rowRect(int row);
Rect fullRect();

// 1872×1404, 한 바이트에 두 픽셀 (왼쪽 픽셀이 위 4비트). mem은 kScreenW*kScreenH/2 바이트.
class Framebuffer {
 public:
  static constexpr int kStride = kScreenW / 2;
  static constexpr int kBytes = kStride * kScreenH;
  explicit Framebuffer(uint8_t* mem) : mem_(mem) {}
  void clear(uint8_t gray);
  void fillRect(int x, int y, int w, int h, uint8_t gray);
  void set(int x, int y, uint8_t gray);
  uint8_t at(int x, int y) const;
  // 잉크 농도(0..15)만큼 배경을 ink 쪽으로 섞는다
  void blit(const GlyphView& g, int penX, int baseline, uint8_t ink);
  const uint8_t* rowPtr(int y) const { return mem_ + static_cast<size_t>(y) * kStride; }

 private:
  uint8_t* mem_;
};

void drawPage(Framebuffer& fb, GlyphFont& font, const Page& page, CellPos cursor, bool showCursor);
void drawCell(Framebuffer& fb, GlyphFont& font, const Page& page, int row, int col, CellPos cursor, bool showCursor);

}  // namespace eink::fw

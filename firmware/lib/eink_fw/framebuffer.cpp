#include "framebuffer.hpp"

#include <algorithm>
#include <cstring>

namespace eink::fw {

namespace {
constexpr int kFullPx = kSizeFull;
constexpr int kHalfPx = kSizeHalf;

bool isLowerLeftMark(char32_t c) { return c == U'.' || c == U',' || c == 0x3002 || c == 0x3001; }
}  // namespace

Rect cellRect(int row, int col) { return {kLeft + col * kCell, kTop + row * kPitch, kCell, kCellBoxH}; }
Rect rowRect(int row) { return {kLeft, kTop + row * kPitch, (kCols + 1) * kCell, kCellBoxH}; }
Rect fullRect() { return {0, 0, kScreenW, kScreenH}; }

void Framebuffer::clear(uint8_t gray) {
  const uint8_t b = static_cast<uint8_t>((gray << 4) | (gray & 0x0F));
  std::memset(mem_, b, kBytes);
}

void Framebuffer::set(int x, int y, uint8_t gray) {
  if (x < 0 || y < 0 || x >= kScreenW || y >= kScreenH) return;
  uint8_t& b = mem_[static_cast<size_t>(y) * kStride + static_cast<size_t>(x / 2)];
  if (x % 2 == 0) b = static_cast<uint8_t>((b & 0x0F) | ((gray & 0x0F) << 4));
  else b = static_cast<uint8_t>((b & 0xF0) | (gray & 0x0F));
}

uint8_t Framebuffer::at(int x, int y) const {
  if (x < 0 || y < 0 || x >= kScreenW || y >= kScreenH) return 0;
  const uint8_t b = mem_[static_cast<size_t>(y) * kStride + static_cast<size_t>(x / 2)];
  return x % 2 == 0 ? static_cast<uint8_t>(b >> 4) : static_cast<uint8_t>(b & 0x0F);
}

void Framebuffer::fillRect(int x, int y, int w, int h, uint8_t gray) {
  const int x0 = std::max(0, x), y0 = std::max(0, y);
  const int x1 = std::min(kScreenW, x + w), y1 = std::min(kScreenH, y + h);
  for (int yy = y0; yy < y1; ++yy)
    for (int xx = x0; xx < x1; ++xx) set(xx, yy, gray);
}

void Framebuffer::blit(const GlyphView& g, int penX, int baseline, uint8_t ink) {
  for (int j = 0; j < g.h; ++j)
    for (int i = 0; i < g.w; ++i) {
      const int a = g.ink(i, j);
      if (a == 0) continue;
      const int x = penX + g.xoff + i, y = baseline + g.yoff + j;
      const int bg = at(x, y);
      set(x, y, static_cast<uint8_t>(bg - ((bg - ink) * a + 7) / 15));
    }
}

namespace {

void drawText(Framebuffer& fb, GlyphFont& font, const std::u32string& t, int x, int top) {
  if (t.empty() || t == U" ") return;
  GlyphView g;
  if (t.size() == 1 && isLowerLeftMark(t[0])) {
    if (font.glyph(t[0], kFullPx, &g)) fb.blit(g, x + 10, top + kCell - 14, kGrayInk);
    return;
  }
  if (t.size() == 1) {
    if (!font.glyph(t[0], kFullPx, &g)) return;
    const int size = font.pixelSize(kFullPx);
    fb.blit(g, x + (kCell - g.advance) / 2, top + (kCell - size) / 2 + font.ascent(kFullPx), kGrayInk);
    return;
  }
  const int half = kCell / 2;
  const int size = font.pixelSize(kHalfPx);
  for (size_t i = 0; i < t.size() && i < 2; ++i) {
    if (!font.glyph(t[i], kHalfPx, &g)) continue;
    fb.blit(g, x + static_cast<int>(i) * half + (half - g.advance) / 2,
            top + (kCell - size) / 2 + font.ascent(kHalfPx), kGrayInk);
  }
}

void drawGridCell(Framebuffer& fb, int row, int col) {
  if (col >= kCols) return;
  const int x = kLeft + col * kCell, top = kTop + row * kPitch;
  fb.fillRect(x, top, kCell, kLine, kGrayGrid);
  fb.fillRect(x, top + kCell - kLine, kCell, kLine, kGrayGrid);
  fb.fillRect(x, top, kLine, kCell, kGrayGrid);
  if (col == kCols - 1) fb.fillRect(x + kCell - kLine, top, kLine, kCell, kGrayGrid);
  else fb.fillRect(x + kCell, top, kLine, kCell, kGrayGrid);  // 오른쪽 이웃의 왼쪽 선
}

void drawCursor(Framebuffer& fb, int row, int col) {
  const int x = kLeft + col * kCell;
  const int y = kTop + row * kPitch + kCell + 6;
  fb.fillRect(x + 8, y, kCell - 16, 2, kGrayInk);
}

}  // namespace

void drawCell(Framebuffer& fb, GlyphFont& font, const Page& page, int row, int col, CellPos cursor, bool showCursor) {
  if (row < 0 || row >= kRows || col < 0 || col > kCols) return;
  const Rect r = cellRect(row, col);
  fb.fillRect(r.x + (col > 0 ? kLine : 0), r.y, r.w - (col > 0 ? kLine : 0), r.h, kGrayBg);
  if (col > 0) drawGridCell(fb, row, col - 1);  // 왼쪽 경계선은 이웃과 공유
  drawGridCell(fb, row, col);
  if (col < kCols) drawText(fb, font, page.cells[row][col].text, r.x, r.y);
  if (showCursor && cursor.row == row && cursor.col == col) drawCursor(fb, row, col);
}

void drawPage(Framebuffer& fb, GlyphFont& font, const Page& page, CellPos cursor, bool showCursor) {
  fb.clear(kGrayBg);
  for (int r = 0; r < kRows; ++r)
    for (int c = 0; c < kCols; ++c) {
      drawGridCell(fb, r, c);
    }
  for (int r = 0; r < kRows; ++r)
    for (int c = 0; c < kCols; ++c) drawText(fb, font, page.cells[r][c].text, kLeft + c * kCell, kTop + r * kPitch);
  if (showCursor && cursor.row >= 0 && cursor.row < kRows) drawCursor(fb, cursor.row, cursor.col);
}

}  // namespace eink::fw

#include "platform/pc/sdl_display.hpp"

#include <SDL.h>

#include <algorithm>

namespace eink::pc {

namespace {
constexpr uint32_t kBg = 0xFFD6D6D2u;
constexpr uint32_t kGrid = 0xFFBDBDB7u;
constexpr uint32_t kInk = 0xFF1E1E1Cu;
constexpr uint32_t kBlack = 0xFF101010u;
constexpr int kCell = 80, kPitch = 120, kLeft = 136, kTop = 102, kLine = 2;
constexpr int kFull = 64, kHalf = 44;
}  // namespace

SdlDisplay::SdlDisplay(Font& font, int partialRefreshMs) : font_(font), partialMs_(partialRefreshMs) {}

uint64_t SdlDisplay::now() const { return SDL_GetTicks64(); }

void SdlDisplay::showPage(const hal::PageView& view) {
  if (!view.page) return;
  pendingPage_ = *view.page;
  pendingCursor_ = view.cursor;
  pendingShowCursor_ = view.showCursor;
  pendingDue_ = std::max<uint64_t>(now() + static_cast<uint64_t>(partialMs_), blackUntil_);
  pending_ = true;
}

void SdlDisplay::fullRefresh() {
  blackUntil_ = now() + 500;
  if (pending_) pendingDue_ = std::max(pendingDue_, blackUntil_);
}

bool SdlDisplay::update(uint64_t t) {
  if (firstDraw_) {
    firstDraw_ = false;
    render();
    return true;
  }
  if (t < blackUntil_) {
    if (!black_) {
      black_ = true;
      canvas_.clear(kBlack);
      return true;
    }
    return false;
  }
  bool changed = false;
  if (black_) {
    black_ = false;
    changed = true;
  }
  if (pending_ && t >= pendingDue_) {
    shown_ = pendingPage_;
    cursor_ = pendingCursor_;
    showCursor_ = pendingShowCursor_;
    pending_ = false;
    changed = true;
  }
  if (changed) render();
  return changed;
}

void SdlDisplay::render() {
  canvas_.clear(kBg);
  const int ascentFull = font_.ascent(kFull);
  const int ascentHalf = font_.ascent(kHalf);
  for (int r = 0; r < kRows; ++r) {
    const int top = kTop + r * kPitch;
    canvas_.fill(kLeft, top, kCols * kCell, kLine, kGrid);
    canvas_.fill(kLeft, top + kCell - kLine, kCols * kCell, kLine, kGrid);
    for (int c = 0; c <= kCols; ++c) canvas_.fill(kLeft + c * kCell - (c == kCols ? kLine : 0), top, kLine, kCell, kGrid);

    for (int c = 0; c < kCols; ++c) {
      const std::u32string& t = shown_.cells[r][c].text;
      if (t.empty() || t == U" ") continue;
      const int x = kLeft + c * kCell;
      if (t.size() == 1 && (t[0] == U'.' || t[0] == U',' || t[0] == U'\u3002' || t[0] == U'\u3001')) {
        // 원고지 관례: 마침표·쉼표는 칸의 왼쪽 아래
        canvas_.text(font_, t, x + 10, top + kCell - 14, kFull, kInk);
      } else if (t.size() == 1) {
        const int w = canvas_.measure(font_, t, kFull);
        canvas_.text(font_, t, x + (kCell - w) / 2, top + (kCell - kFull) / 2 + ascentFull, kFull, kInk);
      } else {
        const int half = kCell / 2;
        for (size_t i = 0; i < t.size() && i < 2; ++i) {
          const std::u32string one(1, t[i]);
          const int w = canvas_.measure(font_, one, kHalf);
          canvas_.text(font_, one, x + static_cast<int>(i) * half + (half - w) / 2,
                       top + (kCell - kHalf) / 2 + ascentHalf, kHalf, kInk);
        }
      }
    }
  }
  if (showCursor_ && cursor_.row >= 0 && cursor_.row < kRows) {
    const int x = kLeft + cursor_.col * kCell;
    const int y = kTop + cursor_.row * kPitch + kCell + 6;
    canvas_.fill(x + 8, y, kCell - 16, 2, kInk);
  }
}

}  // namespace eink::pc

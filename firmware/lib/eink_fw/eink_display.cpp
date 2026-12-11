#include "eink_display.hpp"

namespace eink::fw {

namespace {
void drawWarning(Framebuffer& fb) {
  const int x = 1828, y = 1362;
  for (int i = 0; i < 24; ++i) {
    fb.fillRect(x + i, y + i, 3, 3, kGrayBlack);
    fb.fillRect(x + 23 - i, y + i, 3, 3, kGrayBlack);
  }
}
}  // namespace

void EinkDisplay::setOnline(bool on) {
  online_ = on;
  if (on) fullPending_ = true;  // 다시 꽂히면 화면 전체를 새로
}

void EinkDisplay::apply(const std::vector<RefreshOp>& ops) {
  if (!online_) return;
  for (const RefreshOp& op : ops) {
    const Rect area = op.full ? fullRect() : op.area;
    if (!drv_.loadArea(info_.imgBufAddr, fb_, area) || !drv_.display(area, op.wave)) {
      online_ = false;  // 빠짐 판정은 PanelInputs가 한다. 여기서는 더 보내지 않을 뿐.
      return;
    }
  }
}

void EinkDisplay::showPage(const hal::PageView& view) {
  if (!view.page) return;
  const Page& next = *view.page;
  const bool full = first_ || fullPending_;
  std::vector<RefreshOp> ops;
  if (full) {
    drawPage(fb_, font_, next, view.cursor, view.showCursor);
    if (storageWarning_) drawWarning(fb_);
    ops = policy_.onShow(shown_, next, cur_, view.cursor, true, nowMs_);
  } else {
    for (int r = 0; r < kRows; ++r)
      for (int c = 0; c <= kCols; ++c) {
        const bool text = c < kCols && shown_.cells[r][c].text != next.cells[r][c].text;
        const bool wasCur = showCur_ && cur_.row == r && cur_.col == c;
        const bool isCur = view.showCursor && view.cursor.row == r && view.cursor.col == c;
        if (text || wasCur != isCur) drawCell(fb_, font_, next, r, c, view.cursor, view.showCursor);
      }
    ops = policy_.onShow(shown_, next, showCur_ ? cur_ : CellPos{0, -1, -1},
                         view.showCursor ? view.cursor : CellPos{0, -1, -1}, false, nowMs_);
  }
  shown_ = next;
  cur_ = view.cursor;
  showCur_ = view.showCursor;
  // online일 때만 "보냈다"로 친다. 빠져 있는 동안은 다음 꽂힘에서 전체 갱신.
  if (online_) {
    first_ = false;
    fullPending_ = false;
  }
  apply(ops);
}

void EinkDisplay::redrawAll() {
  drawPage(fb_, font_, shown_, cur_, showCur_);
  if (storageWarning_) drawWarning(fb_);
  if (online_) {
    first_ = false;
    fullPending_ = false;
  }
  apply(policy_.onShow(shown_, shown_, cur_, cur_, true, nowMs_));
}

void EinkDisplay::tick(uint32_t nowMs) {
  nowMs_ = nowMs;
  apply(policy_.onTick(nowMs));
}

}  // namespace eink::fw

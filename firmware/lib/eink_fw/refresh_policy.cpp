#include "refresh_policy.hpp"

namespace eink::fw {

std::vector<RefreshOp> RefreshPolicy::onShow(const Page& prev, const Page& next, CellPos prevCur, CellPos cur,
                                             bool pageChanged, uint32_t nowMs) {
  std::vector<RefreshOp> ops;
  if (pageChanged) {
    duRows_.clear();
    ops.push_back({fullRect(), Wave::GC16, true});
    return ops;
  }
  for (int r = 0; r < kRows; ++r) {
    int runStart = -1;
    auto flush = [&](int endCol) {
      if (runStart < 0) return;
      Rect a = cellRect(r, runStart);
      a.w = (endCol - runStart) * kCell;
      ops.push_back({a, Wave::DU, false});
      duRows_.insert(r);
      runStart = -1;
    };
    for (int c = 0; c <= kCols; ++c) {
      bool changed = c < kCols && prev.cells[r][c].text != next.cells[r][c].text;
      changed |= prevCur.row == r && prevCur.col == c && !(cur.row == r && cur.col == c);
      changed |= cur.row == r && cur.col == c && !(prevCur.row == r && prevCur.col == c);
      if (changed && runStart < 0) runStart = c;
      if (!changed) flush(c);
    }
    flush(kCols + 1);
  }
  if (!ops.empty()) lastDuMs_ = nowMs;
  if (prevCur.row != cur.row && prevCur.row >= 0 && prevCur.row < kRows) {
    ops.push_back({rowRect(prevCur.row), Wave::GC16, false});
    duRows_.erase(prevCur.row);
  }
  return ops;
}

std::vector<RefreshOp> RefreshPolicy::onTick(uint32_t nowMs) {
  std::vector<RefreshOp> ops;
  if (duRows_.empty() || nowMs - lastDuMs_ < static_cast<uint32_t>(idleMs_)) return ops;
  for (int r : duRows_) ops.push_back({rowRect(r), Wave::GC16, false});
  duRows_.clear();
  return ops;
}

}  // namespace eink::fw

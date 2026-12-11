#include "core/lever.hpp"

namespace eink {

LeverAction LeverDetector::press(uint64_t ms) {
  down_ = true;
  downAt_ = ms;
  finished_ = false;
  return LeverAction::None;
}

LeverAction LeverDetector::release(uint64_t ms) {
  if (!down_) return LeverAction::None;
  down_ = false;
  if (finished_) {  // 길게 눌러 이미 Finish를 냈다
    havePending_ = false;
    return LeverAction::None;
  }
  if (havePending_ && ms - lastParagraphAt_ <= kDoubleMs) {
    havePending_ = false;
    return LeverAction::Scene;
  }
  havePending_ = true;
  lastParagraphAt_ = ms;
  return LeverAction::Paragraph;
}

LeverAction LeverDetector::tick(uint64_t ms) {
  if (down_ && !finished_ && ms - downAt_ >= kHoldMs) {
    finished_ = true;
    return LeverAction::Finish;
  }
  return LeverAction::None;
}

}  // namespace eink

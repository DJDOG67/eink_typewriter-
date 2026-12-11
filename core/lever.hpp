#pragma once
#include <cstdint>

namespace eink {

enum class LeverAction { None, Paragraph, Scene, Finish };

// 캐리지 레버 판별.
// 놓을 때 즉시 Paragraph. 앞선 Paragraph로부터 1500ms 안에 다시 놓으면 Scene.
// 누른 채 2000ms가 되면 tick이 Finish를 한 번 낸다.
class LeverDetector {
 public:
  static constexpr uint64_t kDoubleMs = 1500;
  static constexpr uint64_t kHoldMs = 2000;

  LeverAction press(uint64_t ms);
  LeverAction release(uint64_t ms);
  LeverAction tick(uint64_t ms);

 private:
  bool down_ = false;
  uint64_t downAt_ = 0;
  bool finished_ = false;
  bool havePending_ = false;  // 직전 놓기가 Paragraph였음
  uint64_t lastParagraphAt_ = 0;
};

}  // namespace eink

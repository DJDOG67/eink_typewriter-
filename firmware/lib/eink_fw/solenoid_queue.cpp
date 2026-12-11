#include "solenoid_queue.hpp"

#include <algorithm>

namespace eink::fw {

void SolenoidQueue::push(Coil c, int onMs, int restAfterMs) {
  std::lock_guard<std::mutex> g(m_);
  items_.push_back({c, std::max(0, onMs), std::max(0, restAfterMs)});
}

uint8_t SolenoidQueue::tick(uint32_t now) {
  std::lock_guard<std::mutex> g(m_);
  for (;;) {
    if (!active_) {
      if (items_.empty()) return 0;
      cur_ = items_.front();
      items_.pop_front();
      active_ = true;
      start_ = now;
    }
    const uint32_t onEnd = start_ + static_cast<uint32_t>(cur_.onMs);
    const uint32_t end = onEnd + static_cast<uint32_t>(std::max(cur_.restMs, gapMs_));
    if (static_cast<int32_t>(now - onEnd) < 0) return static_cast<uint8_t>(1u << static_cast<int>(cur_.coil));
    if (static_cast<int32_t>(now - end) < 0) return 0;
    active_ = false;  // 다음 항목으로
  }
}

}  // namespace eink::fw

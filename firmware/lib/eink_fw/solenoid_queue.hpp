#pragma once
#include <cstdint>
#include <deque>
#include <mutex>

namespace eink::fw {

enum class Coil : uint8_t { Bell = 0, Trip = 1, Odo = 2 };

// 솔레노이드 펄스를 줄 세워 하나씩 실행한다 (동시에 두 개 금지, 전류 1.1A씩).
// push는 주 루프에서, tick은 입력·코일 작업(다른 코어)에서 부르므로 잠금으로 보호한다.
class SolenoidQueue {
 public:
  explicit SolenoidQueue(int gapMs) : gapMs_(gapMs) {}
  void push(Coil c, int onMs, int restAfterMs);
  // 지금 켜야 할 코일의 비트(1 << Coil). 많아야 한 비트.
  uint8_t tick(uint32_t nowMs);
  bool idle() const {
    std::lock_guard<std::mutex> g(m_);
    return !active_ && items_.empty();
  }
  size_t pending() const {
    std::lock_guard<std::mutex> g(m_);
    return items_.size();
  }

 private:
  struct Item {
    Coil coil;
    int onMs, restMs;
  };
  mutable std::mutex m_;
  int gapMs_;
  std::deque<Item> items_;
  bool active_ = false;
  Item cur_{Coil::Bell, 0, 0};
  uint32_t start_ = 0;
};

}  // namespace eink::fw

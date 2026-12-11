#pragma once
#include <cstdint>
#include <deque>

namespace eink::fw {

enum class Coil : uint8_t { Bell = 0, Trip = 1, Odo = 2 };

// 솔레노이드 펄스를 줄 세워 하나씩 실행한다 (동시에 두 개 금지, 전류 1.1A씩).
class SolenoidQueue {
 public:
  explicit SolenoidQueue(int gapMs) : gapMs_(gapMs) {}
  void push(Coil c, int onMs, int restAfterMs);
  // 지금 켜야 할 코일의 비트(1 << Coil). 많아야 한 비트.
  uint8_t tick(uint32_t nowMs);
  bool idle() const { return !active_ && items_.empty(); }
  size_t pending() const { return items_.size(); }

 private:
  struct Item {
    Coil coil;
    int onMs, restMs;
  };
  int gapMs_;
  std::deque<Item> items_;
  bool active_ = false;
  Item cur_{Coil::Bell, 0, 0};
  uint32_t start_ = 0;
};

}  // namespace eink::fw

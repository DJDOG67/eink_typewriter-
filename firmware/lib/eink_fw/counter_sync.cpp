#include "counter_sync.hpp"

#include <algorithm>

namespace eink::fw {

void MechOutputs::ring(BellTone tone, bool covered) {
  switch (tone) {
    case BellTone::Tick:
      if (!covered && cfg_.tickMs > 0) q_.push(Coil::Bell, cfg_.tickMs, 0);
      break;
    case BellTone::Ding:
      q_.push(Coil::Bell, cfg_.dingMs, 0);
      break;
    case BellTone::DingDing:
      q_.push(Coil::Bell, cfg_.dingMs, cfg_.dingGapMs);
      q_.push(Coil::Bell, cfg_.dingMs, 0);
      break;
  }
}

void MechOutputs::sync(Coil coil, int value, int* sent) {
  if (value == *sent) return;
  if (value > *sent) {
    const int n = std::min(value - *sent, kMaxPulsesPerShow);
    for (int i = 0; i < n; ++i) q_.push(coil, cfg_.counterPulseMs, cfg_.counterRestMs);
  }
  // 줄었으면(손 리셋·날짜 리셋) 누르지 않고 기준만 맞춘다
  *sent = value;
  dirty_ = true;
}

void MechOutputs::show(int trip, int odo) {
  sync(Coil::Trip, trip, &st_.sentTrip);
  sync(Coil::Odo, odo, &st_.sentOdo);
}

bool MechOutputs::stateDirty() {
  const bool d = dirty_;
  dirty_ = false;
  return d;
}

}  // namespace eink::fw

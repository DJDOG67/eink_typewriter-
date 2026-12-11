#pragma once
#include "fw_config.hpp"
#include "hal/hal.hpp"
#include "solenoid_queue.hpp"

namespace eink::fw {

// 벨(솔레노이드 1개)과 기계식 TRIP/ODO 카운터(솔레노이드 2개).
// 기계 카운터는 값을 받을 수 없으므로 보낸 칸 수(HwState)를 기억하고 차이만큼 누른다.
class MechOutputs : public hal::Bell, public hal::CounterMech {
 public:
  static constexpr int kMaxPulsesPerShow = 20;
  MechOutputs(SolenoidQueue& q, const FwConfig& cfg, HwState& st) : q_(q), cfg_(cfg), st_(st) {}
  void ring(BellTone tone, bool covered) override;
  void show(int trip, int odo) override;
  // hw_state.json을 다시 써야 하면 true (한 번 읽으면 지워짐)
  bool stateDirty();

 private:
  SolenoidQueue& q_;
  const FwConfig& cfg_;
  HwState& st_;
  bool dirty_ = false;
  void sync(Coil coil, int value, int* sent);
};

}  // namespace eink::fw

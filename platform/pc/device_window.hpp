#pragma once
#include <cstdint>

#include "core/tally.hpp"
#include "hal/hal.hpp"
#include "platform/pc/canvas.hpp"
#include "platform/pc/font.hpp"

namespace eink::pc {

// 장치 창: TRIP/ODO 숫자 바퀴와 물리 장치 상태 표시. 360×300.
class DevicePanel : public hal::CounterMech {
 public:
  static constexpr int kW = 360, kH = 330;  // 아래 30px은 저장 실패 알림 줄
  explicit DevicePanel(Font& font) : font_(font) {}

  void show(int trip, int odo) override { trip_ = trip; odo_ = odo; dirty_ = true; }
  void flash(BellTone tone, bool covered, uint64_t nowMs);

  // 상태를 그린다. 바뀌었으면 true.
  bool update(const hal::DeviceStatus& s, uint64_t nowMs);
  const Canvas& canvas() const { return canvas_; }

 private:
  Font& font_;
  Canvas canvas_{kW, kH};
  int trip_ = 0, odo_ = 0;
  bool dirty_ = true;
  hal::DeviceStatus last_{};
  bool haveLast_ = false;
  uint64_t flashUntil_ = 0;
  bool flashCovered_ = false;
  BellTone flashTone_ = BellTone::Tick;
  bool flashing_ = false;

  void render(const hal::DeviceStatus& s);
  void wheel(int x, int y, const char32_t* label, int value);
};

}  // namespace eink::pc

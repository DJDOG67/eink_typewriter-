#pragma once
#include <SDL.h>

#include "hal/hal.hpp"
#include "platform/pc/device_window.hpp"

namespace eink::pc {

// 사인파 벨. covered면 소리 없이 장치 창에 "진동"만 표시.
class SdlBell : public hal::Bell {
 public:
  explicit SdlBell(DevicePanel& panel);
  ~SdlBell() override;
  void ring(BellTone tone, bool covered) override;

 private:
  DevicePanel& panel_;
  SDL_AudioDeviceID dev_ = 0;
  int rate_ = 44100;
};

}  // namespace eink::pc

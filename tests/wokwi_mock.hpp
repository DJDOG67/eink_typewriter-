#pragma once
// Wokwi 칩 API를 PC에서 흉내 내서, 가짜 칩(firmware/wokwi/chips/*.chip.c)을 실제 드라이버와 맞물려 시험한다.
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

// wokwi-api.h 의 timer_t 가 POSIX timer_t 와 이름이 겹쳐서, PC에서는 이름을 바꿔 읽는다
#include <ctime>
#define timer_t wokwi_timer_t
extern "C" {
#include "firmware/wokwi/chips/wokwi-api.h"
void it8951_chip_init(void);
void mcp23017_chip_init(void);
}
#undef timer_t

namespace wokwi_mock {

struct Pin {
  std::string name;
  int chip = 0;      // 몇 번째 chip_init 에서 만들어졌나
  uint32_t mode = 0;
  uint32_t value = 0;  // 출력 값 또는 바깥에서 건 값
  bool external = false;  // 시험 쪽에서 값을 걸었나
  pin_watch_config_t watch{};
  bool watched = false;
};

struct World {
  std::vector<Pin> pins;
  std::vector<std::pair<std::string, uint32_t>> attrs;  // 이름, 값
  std::map<std::string, uint32_t> attrValues;           // 시험에서 넣는 값
  std::vector<spi_config_t> spis;
  uint8_t* spiBuf = nullptr;
  uint32_t spiCount = 0;
  std::vector<i2c_config_t> i2cs;
  std::vector<timer_config_t> timers;
  std::vector<uint8_t> fb;  // RGBA
  uint32_t fbW = 936, fbH = 702;
  int currentChip = 0;
  // 입력 핀을 읽을 때 부르는 함수 (없으면 출력 값/풀업)
  std::function<uint32_t(int pin)> readHook;
};

World& world();
void reset();
int findPin(const std::string& name, int chip);

}  // namespace wokwi_mock

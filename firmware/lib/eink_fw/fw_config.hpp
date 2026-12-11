#pragma once
#include <string>

namespace eink::fw {

// SD 카드 /config.ini. 없거나 깨진 항목은 기본값.
struct FwConfig {
  int dailyGoal = 10;
  int vcom = -1500;  // mV
  int tickMs = 6;
  int dingMs = 25;
  int dingGapMs = 180;
  int counterPulseMs = 30;
  int counterRestMs = 70;
  int solenoidGapMs = 40;
  int grayRedrawIdleMs = 2000;
  int reversePixels = 0;  // 실물 화면에서 4픽셀 묶음이 뒤집혀 보이면 1
};
FwConfig parseFwConfig(const std::string& text);

// SD 카드 /hw_state.json — 기계 카운터에 보낸 칸 수와 마지막 날짜.
struct HwState {
  int sentTrip = 0;
  int sentOdo = 0;
  std::string lastDate;
};
HwState parseHwState(const std::string& json);
std::string toJson(const HwState& s);

struct DateTime {
  int y = 0, mo = 0, d = 0, h = 0, mi = 0;
};
// "date 2026-12-11 17:30" → true. 2024~2099년의 실제 날짜만.
bool parseDateCommand(const std::string& line, DateTime* out);

}  // namespace eink::fw

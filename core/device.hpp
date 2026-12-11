#pragma once
#include <cstdint>
#include <string>

#include "core/lever.hpp"
#include "core/manuscript.hpp"
#include "core/tally.hpp"
#include "core/wongoji.hpp"
#include "hal/hal.hpp"

namespace eink {

struct Config {
  int dailyGoal = 10;
  uint64_t autosaveIdleMs = 60000;  // 마지막 입력 뒤 이만큼 쉬면 자동 저장
};

// 타자기 전체 상태 기계. 하드웨어는 hal 인터페이스로만 다룬다.
class Device {
 public:
  Device(hal::Display& display, hal::Bell& bell, hal::CounterMech& counter, hal::Storage& storage,
         hal::Clock& clock, Config config);

  void start();

  void key(char ascii);
  void backspace();
  void left();
  void right();
  void toggleLanguage();

  void leverDown();
  void leverUp();
  void tick();

  void setMode(Mode m);
  void toggleSheet();
  void toggleBellCover();
  void resetTrip();

  hal::DeviceStatus status() const;
  int trip() const { return tally_.trip(); }
  int odo() const { return tally_.odo(); }

 private:
  hal::Display& display_;
  hal::Bell& bell_;
  hal::CounterMech& counter_;
  hal::Storage& storage_;
  hal::Clock& clock_;
  Config config_;

  Manuscript ms_;
  Tally tally_;
  LeverDetector lever_;
  LayoutResult layout_;

  bool sheetIn_ = false;
  bool on_ = false;
  bool cover_ = false;
  bool leverDown_ = false;
  int shownPage_ = -1;
  std::string lastSaved_;
  bool saveFailed_ = false;
  bool autosavePending_ = false;
  uint64_t lastEditMs_ = 0;

  void relayout();
  void afterEdit();
  void draw();
  void handle(LeverAction a);
  void save();
  bool saveText(const std::string& text);
  void saveState();
};

}  // namespace eink

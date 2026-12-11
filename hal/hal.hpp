#pragma once
#include <cstdint>
#include <optional>
#include <string>

#include "core/manuscript.hpp"
#include "core/tally.hpp"
#include "core/wongoji.hpp"

// 하드웨어 연결 규약. core는 이 인터페이스만 부르고, platform/*가 구현한다.
namespace eink::hal {

struct PageView {
  const Page* page = nullptr;
  CellPos cursor;
  bool showCursor = true;
};

struct Display {
  virtual ~Display() = default;
  virtual void showPage(const PageView& view) = 0;  // 부분 새로고침
  virtual void fullRefresh() = 0;                   // 전체 새로고침 (검게 깜빡임)
};

struct Bell {
  virtual ~Bell() = default;
  virtual void ring(BellTone tone, bool covered) = 0;  // covered면 소리 대신 진동
};

struct CounterMech {
  virtual ~CounterMech() = default;
  virtual void show(int trip, int odo) = 0;
};

struct Storage {
  virtual ~Storage() = default;
  virtual int saveVersion(const std::string& date, const std::string& text) = 0;  // 새 번호, 덮어쓰기 금지
  virtual std::optional<std::string> loadLatest() = 0;
  virtual std::optional<std::string> loadState() = 0;
  virtual void saveState(const std::string& json) = 0;
};

struct Clock {
  virtual ~Clock() = default;
  virtual uint64_t nowMs() = 0;
  virtual std::string today() = 0;  // "YYYY-MM-DD"
};

struct DeviceStatus {
  Mode mode = Mode::Draft;
  bool sheetIn = false;
  bool on = false;
  bool bellCovered = false;
  bool leverDown = false;
  bool hangul = true;
  bool saveFailed = false;  // 마지막 저장이 실패했으면 true
};

}  // namespace eink::hal

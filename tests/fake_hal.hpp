#pragma once
#include <map>
#include <vector>

#include "core/device.hpp"
#include "hal/hal.hpp"

namespace eink::test {

struct FakeDisplay : hal::Display {
  int shows = 0;
  int fullRefreshes = 0;
  hal::PageView last;
  void showPage(const hal::PageView& v) override { ++shows; last = v; }
  void fullRefresh() override { ++fullRefreshes; }
};

struct FakeBell : hal::Bell {
  std::vector<BellTone> tones;
  bool lastCovered = false;
  void ring(BellTone t, bool covered) override { tones.push_back(t); lastCovered = covered; }
  int count(BellTone t) const { int n = 0; for (auto x : tones) if (x == t) ++n; return n; }
};

struct FakeCounter : hal::CounterMech {
  int trip = -1, odo = -1;
  void show(int t, int o) override { trip = t; odo = o; }
};

struct FakeStorage : hal::Storage {
  int saves = 0;
  int failNext = 0;  // 다음 n번 저장 실패
  std::string lastText;
  std::optional<std::string> latest;
  std::optional<std::string> state;
  int saveVersion(const std::string&, const std::string& text) override {
    if (failNext > 0) { --failNext; return -1; }
    ++saves; lastText = text; latest = text; return saves; }
  std::optional<std::string> loadLatest() override { return latest; }
  std::optional<std::string> loadState() override { return state; }
  void saveState(const std::string& json) override { state = json; }
};

struct FakeClock : hal::Clock {
  uint64_t ms = 0;
  uint64_t nowMs() override { return ms; }
  std::string today() override { return "2026-12-11"; }
};

struct Rig {
  FakeDisplay display;
  FakeBell bell;
  FakeCounter counter;
  FakeStorage storage;
  FakeClock clock;
  Device dev{display, bell, counter, storage, clock, Config{}};
};

}  // namespace eink::test

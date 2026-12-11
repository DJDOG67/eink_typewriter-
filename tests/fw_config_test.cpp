#include <doctest/doctest.h>

#include "fw_config.hpp"

using namespace eink::fw;

TEST_CASE("config_defaults_on_garbage") {
  auto c = parseFwConfig("vcom=abc\ntickMs=999999\ndingMs=\n");
  CHECK(c.vcom == -1500);
  CHECK(c.tickMs == 6);
  CHECK(c.dingMs == 25);
}
TEST_CASE("config_reads_values") {
  auto c = parseFwConfig("# 설정\r\ndailyGoal=12\r\nvcom = -1530\r\ncounterPulseMs=45\n");
  CHECK(c.dailyGoal == 12);
  CHECK(c.vcom == -1530);
  CHECK(c.counterPulseMs == 45);
  CHECK(c.reversePixels == 0);
  CHECK(parseFwConfig("reversePixels=1").reversePixels == 1);
  CHECK(parseFwConfig("reversePixels=7").reversePixels == 0);
  CHECK(c.grayRedrawIdleMs == 2000);
}
TEST_CASE("hwstate_roundtrip") {
  HwState s;
  s.sentTrip = 3;
  s.sentOdo = 120;
  s.lastDate = "2026-12-11";
  auto r = parseHwState(toJson(s));
  CHECK(r.sentTrip == 3);
  CHECK(r.sentOdo == 120);
  CHECK(r.lastDate == "2026-12-11");
}
TEST_CASE("hwstate_broken_is_zero") {
  auto r = parseHwState("{\"sentTrip\":");
  CHECK(r.sentTrip == 0);
  CHECK(r.sentOdo == 0);
  CHECK(r.lastDate.empty());
}
TEST_CASE("date_command_ok") {
  DateTime d;
  REQUIRE(parseDateCommand("date 2026-12-11 17:30", &d));
  CHECK(d.y == 2026);
  CHECK(d.mo == 12);
  CHECK(d.d == 11);
  CHECK(d.h == 17);
  CHECK(d.mi == 30);
  CHECK(parseDateCommand("date 2028-02-29 00:00\r", &d));  // 윤년
}
TEST_CASE("date_command_rejects") {
  DateTime d;
  CHECK_FALSE(parseDateCommand("date 2026-02-30 10:00", &d));
  CHECK_FALSE(parseDateCommand("date 2019-01-01 00:00", &d));
  CHECK_FALSE(parseDateCommand("dat 2026-12-11 17:30", &d));
  CHECK_FALSE(parseDateCommand("date 2026-12-11 24:00", &d));
  CHECK_FALSE(parseDateCommand("date 2026-1-1 1:1", &d));
}

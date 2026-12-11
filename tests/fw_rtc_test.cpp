#include <doctest/doctest.h>

#include "fake_buses.hpp"
#include "rtc_ds3231.hpp"

using namespace eink::fw;
using namespace eink::fw::test;

TEST_CASE("rtc_write_then_read") {
  FakeMcpBus bus;  // 레지스터만 기억하는 I2C 가짜로 충분
  DateTime t{2026, 12, 11, 17, 30};
  REQUIRE(rtcWrite(bus, t));
  CHECK(bus.regs[0x68][0x00] == 0x00);  // 초
  CHECK(bus.regs[0x68][0x01] == 0x30);  // BCD
  CHECK(bus.regs[0x68][0x02] == 0x17);
  CHECK(bus.regs[0x68][0x04] == 0x11);
  CHECK(bus.regs[0x68][0x05] == 0x12);
  CHECK(bus.regs[0x68][0x06] == 0x26);
  DateTime r;
  REQUIRE(rtcRead(bus, &r));
  CHECK(r.y == 2026);
  CHECK(r.mo == 12);
  CHECK(r.d == 11);
  CHECK(r.h == 17);
  CHECK(r.mi == 30);
  CHECK(dateString(r) == "2026-12-11");
}
TEST_CASE("rtc_lost_power_is_invalid") {
  FakeMcpBus bus;
  REQUIRE(rtcWrite(bus, DateTime{2026, 12, 11, 17, 30}));
  bus.regs[0x68][0x0F] = 0x80;  // OSF
  DateTime r;
  CHECK_FALSE(rtcRead(bus, &r));
}
TEST_CASE("rtc_missing_or_garbage") {
  FakeMcpBus bus;
  DateTime r;
  bus.fail = true;
  CHECK_FALSE(rtcRead(bus, &r));
  FakeMcpBus empty;  // 레지스터가 0 → 2000-00-00
  CHECK_FALSE(rtcRead(empty, &r));
}

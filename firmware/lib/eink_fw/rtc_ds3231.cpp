#include "rtc_ds3231.hpp"

#include <cstdio>

namespace eink::fw {

using namespace ds3231;

namespace {
uint8_t toBcd(int v) { return static_cast<uint8_t>(((v / 10) << 4) | (v % 10)); }
int fromBcd(uint8_t b) { return (b >> 4) * 10 + (b & 0x0F); }
}  // namespace

bool rtcRead(I2cBus& bus, DateTime* out) {
  uint8_t r[7];
  uint8_t status = 0;
  if (!bus.read(kAddr, kRegSeconds, r, 7)) return false;
  if (bus.read(kAddr, kRegStatus, &status, 1) && (status & 0x80)) return false;  // 전원을 잃었음
  DateTime t;
  t.mi = fromBcd(r[1] & 0x7F);
  t.h = fromBcd(r[2] & 0x3F);  // 24시간제로 씀
  t.d = fromBcd(r[4] & 0x3F);
  t.mo = fromBcd(r[5] & 0x1F);
  t.y = 2000 + fromBcd(r[6]);
  if (t.y < 2024 || t.mo < 1 || t.mo > 12 || t.d < 1 || t.d > 31 || t.h > 23 || t.mi > 59) return false;
  *out = t;
  return true;
}

bool rtcWrite(I2cBus& bus, const DateTime& t) {
  const uint8_t d[8] = {kRegSeconds, 0, toBcd(t.mi), toBcd(t.h), 1, toBcd(t.d), toBcd(t.mo), toBcd(t.y % 100)};
  if (!bus.write(kAddr, d, sizeof d)) return false;
  const uint8_t clr[2] = {kRegStatus, 0x00};  // OSF 지우기 (DS1307에서는 RAM 한 바이트)
  bus.write(kAddr, clr, 2);
  return true;
}

std::string dateString(const DateTime& t) {
  char buf[16];
  std::snprintf(buf, sizeof buf, "%04d-%02d-%02d", t.y, t.mo, t.d);
  return buf;
}

}  // namespace eink::fw

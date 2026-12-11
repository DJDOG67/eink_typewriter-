#include <doctest/doctest.h>

#include <vector>

#include "counter_sync.hpp"
#include "solenoid_queue.hpp"

using namespace eink;
using namespace eink::fw;

namespace {
struct Pulse {
  int coil;
  uint32_t start, end;  // [start, end)
};
// 1ms씩 돌리며 켜진 구간을 모은다
std::vector<Pulse> runQueue(SolenoidQueue& q, uint32_t from, uint32_t to, bool* overlap = nullptr) {
  std::vector<Pulse> out;
  int cur = -1;
  uint32_t since = 0;
  for (uint32_t t = from; t <= to; ++t) {
    const uint8_t m = q.tick(t);
    if (overlap && (m & (m - 1))) *overlap = true;
    const int c = m == 0 ? -1 : (m == 1 ? 0 : m == 2 ? 1 : 2);
    if (c != cur) {
      if (cur >= 0) out.push_back({cur, since, t});
      cur = c;
      since = t;
    }
  }
  if (cur >= 0) out.push_back({cur, since, to + 1});
  return out;
}
int count(const std::vector<Pulse>& p, Coil c) {
  int n = 0;
  for (auto& x : p) n += x.coil == static_cast<int>(c);
  return n;
}
struct Rig {
  FwConfig cfg;
  HwState st;
  SolenoidQueue q{40};
  MechOutputs m{q, cfg, st};
};
}  // namespace

TEST_CASE("never_two_solenoids_at_once") {
  Rig r;
  r.m.ring(BellTone::DingDing, false);
  r.m.show(2, 3);
  bool overlap = false;
  auto p = runQueue(r.q, 0, 3000, &overlap);
  CHECK_FALSE(overlap);
  CHECK(count(p, Coil::Bell) == 2);
  CHECK(count(p, Coil::Trip) == 2);
  CHECK(count(p, Coil::Odo) == 3);
  for (size_t i = 1; i < p.size(); ++i) CHECK(p[i].start - p[i - 1].end >= 40);
  CHECK(r.q.idle());
}
TEST_CASE("ding_length") {
  Rig r;
  r.m.ring(BellTone::Ding, false);
  auto p = runQueue(r.q, 100, 500);
  REQUIRE(p.size() == 1);
  CHECK(p[0].end - p[0].start == 25);
}
TEST_CASE("dingding_gap") {
  Rig r;
  r.m.ring(BellTone::DingDing, false);
  auto p = runQueue(r.q, 0, 1000);
  REQUIRE(p.size() == 2);
  CHECK(p[1].start - p[0].end == 180);
}
TEST_CASE("tick_skipped_when_covered") {
  Rig r;
  r.m.ring(BellTone::Tick, true);
  CHECK(r.q.idle());
  r.m.ring(BellTone::Tick, false);
  auto p = runQueue(r.q, 0, 200);
  REQUIRE(p.size() == 1);
  CHECK(p[0].end - p[0].start == 6);
  r.m.ring(BellTone::Ding, true);  // 덮개가 닫혀도 띵은 보낸다 (진동은 기구로)
  CHECK_FALSE(r.q.idle());
}
TEST_CASE("trip_pulses_difference") {
  Rig r;
  r.st.sentTrip = 2;
  r.st.sentOdo = 10;
  r.m.show(4, 12);
  auto p = runQueue(r.q, 0, 2000);
  CHECK(count(p, Coil::Trip) == 2);
  CHECK(count(p, Coil::Odo) == 2);
  for (auto& x : p) CHECK(x.end - x.start == 30);
  CHECK(r.st.sentTrip == 4);
  CHECK(r.st.sentOdo == 12);
  CHECK(r.m.stateDirty());
  CHECK_FALSE(r.m.stateDirty());
}
TEST_CASE("trip_decrease_sends_no_pulse") {
  Rig r;
  r.st.sentTrip = 7;
  r.st.sentOdo = 30;
  r.m.show(0, 30);
  CHECK(r.q.idle());
  CHECK(r.st.sentTrip == 0);
  CHECK(r.m.stateDirty());
  r.m.show(0, 30);
  CHECK_FALSE(r.m.stateDirty());
}
TEST_CASE("boot_catchup_capped") {
  Rig r;
  r.m.show(0, 100);
  auto p = runQueue(r.q, 0, 20000);
  CHECK(count(p, Coil::Odo) == 20);
  CHECK(r.st.sentOdo == 100);
}

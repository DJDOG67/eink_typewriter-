#include <doctest/doctest.h>

#include "fake_buses.hpp"
#include "key_matrix.hpp"
#include "mcp23017.hpp"
#include "panel_inputs.hpp"

using namespace eink;
using namespace eink::fw;
using namespace eink::fw::test;

namespace {
// 키 이름으로 행·열 찾기
std::pair<int, int> find(KeyKind kind, char plain = 0) {
  for (int r = 0; r < kMatrixRows; ++r)
    for (int c = 0; c < kMatrixCols; ++c) {
      const KeyDef d = keyAt(r, c);
      if (d.kind == kind && (plain == 0 || d.plain == plain)) return {r, c};
    }
  return {-1, -1};
}
struct Keys {
  uint16_t rows[kMatrixRows] = {};
  void set(std::pair<int, int> k, bool down) {
    if (down) rows[k.first] |= static_cast<uint16_t>(1u << k.second);
    else rows[k.first] &= static_cast<uint16_t>(~(1u << k.second));
  }
};
std::vector<KeyEvent> run(KeyMatrix& m, Keys& k, uint32_t from, uint32_t to) {
  std::vector<KeyEvent> all;
  for (uint32_t t = from; t <= to; t += 5) {
    auto e = m.feed(k.rows, t);
    all.insert(all.end(), e.begin(), e.end());
  }
  return all;
}
}  // namespace

TEST_CASE("layout_has_60_keys") {
  CHECK(keyCount() == 60);
  CHECK(keyAt(0, 13).kind == KeyKind::Backspace);
  CHECK(keyAt(1, 4).plain == 'r');
  CHECK(keyAt(1, 4).shifted == 'R');
  CHECK(keyAt(2, 12).kind == KeyKind::Enter);
  CHECK(keyAt(2, 13).kind == KeyKind::None);
  CHECK(keyAt(4, 1).kind == KeyKind::Language);
  CHECK(keyAt(4, 2).plain == ' ');
  CHECK(keyAt(4, 6).kind == KeyKind::Right);
  CHECK(keyAt(3, 1).plain == 'z');
}
TEST_CASE("mcp_begin_writes_iodir_and_pullups") {
  FakeMcpBus bus;
  Mcp23017Matrix m(bus);
  REQUIRE(m.begin());
  CHECK(bus.regs[0x20][mcp::kIodirA] == 0xFF);
  CHECK(bus.regs[0x20][mcp::kIodirB] == 0xFF);
  CHECK(bus.regs[0x20][mcp::kGppuA] == 0xFF);
  CHECK(bus.regs[0x20][mcp::kGppuB] == 0xFF);
  CHECK((bus.regs[0x21][mcp::kIodirA] & 0x1F) == 0);  // 행 5개 출력
  CHECK(bus.regs[0x21][mcp::kOlatA] == 0xFF);
}
TEST_CASE("scan_reports_pressed") {
  FakeMcpBus bus;
  bus.pressed[1][4] = true;
  bus.pressed[4][2] = true;
  Mcp23017Matrix m(bus);
  REQUIRE(m.begin());
  uint16_t rows[5];
  REQUIRE(m.scan(rows));
  CHECK(rows[0] == 0);
  CHECK(rows[1] == (1 << 4));
  CHECK(rows[4] == (1 << 2));
  CHECK(bus.regs[0x21][mcp::kOlatA] == 0xFF);  // 끝나면 모든 행을 HIGH로
  bus.fail = true;
  CHECK_FALSE(m.scan(rows));
}
TEST_CASE("scan_avoids_gpa7_gpb7") {
  FakeMcpBus bus;
  bus.pressed[2][8] = true;   // k (열 9) → GPB1
  bus.pressed[1][7] = true;   // u (열 8) → GPB0
  bus.pressed[0][13] = true;  // Backspace (열 14) → GPB6
  Mcp23017Matrix m(bus);
  REQUIRE(m.begin());
  uint16_t rows[5];
  REQUIRE(m.scan(rows));
  CHECK(rows[2] == (1 << 8));
  CHECK(rows[1] == (1 << 7));
  CHECK(rows[0] == (1 << 13));
}
TEST_CASE("debounce_needs_two_scans") {
  KeyMatrix m;
  Keys k;
  k.set(find(KeyKind::Char, 'r'), true);
  CHECK(m.feed(k.rows, 0).empty());
  auto e = m.feed(k.rows, 5);
  REQUIRE(e.size() == 1);
  CHECK(e[0].kind == KeyEvent::Char);
  CHECK(e[0].ch == 'r');
  k.set(find(KeyKind::Char, 'r'), false);  // 한 번 튐
  CHECK(m.feed(k.rows, 10).empty());
  k.set(find(KeyKind::Char, 'r'), true);
  CHECK(m.feed(k.rows, 15).empty());
}
TEST_CASE("shift_r_is_R") {
  KeyMatrix m;
  Keys k;
  k.set(find(KeyKind::Shift), true);
  run(m, k, 0, 20);
  k.set(find(KeyKind::Char, 'r'), true);
  auto e = run(m, k, 25, 40);
  REQUIRE(e.size() == 1);
  CHECK(e[0].ch == 'R');
  Keys k2;
  KeyMatrix m2;
  k2.set(find(KeyKind::Shift), true);
  k2.set(find(KeyKind::Char, '1'), true);
  auto e2 = run(m2, k2, 0, 20);  // 같은 스캔에 눌려도 Shift가 먼저
  REQUIRE(e2.size() == 1);
  CHECK(e2[0].ch == '!');
}
TEST_CASE("backspace_repeats_after_500ms") {
  KeyMatrix m;
  Keys k;
  k.set(find(KeyKind::Backspace), true);
  auto e = run(m, k, 0, 495);
  CHECK(e.size() == 1);
  e = run(m, k, 500, 650);
  CHECK(e.size() >= 3);
  for (auto& x : e) CHECK(x.kind == KeyEvent::Backspace);
}
TEST_CASE("letter_does_not_repeat") {
  KeyMatrix m;
  Keys k;
  k.set(find(KeyKind::Char, 'a'), true);
  CHECK(run(m, k, 0, 2000).size() == 1);
}
TEST_CASE("enter_down_up") {
  KeyMatrix m;
  Keys k;
  k.set(find(KeyKind::Enter), true);
  auto e = run(m, k, 0, 100);
  REQUIRE(e.size() == 1);
  CHECK(e[0].kind == KeyEvent::Enter);
  CHECK(e[0].down);
  k.set(find(KeyKind::Enter), false);
  e = run(m, k, 105, 200);
  REQUIRE(e.size() == 1);
  CHECK_FALSE(e[0].down);
}
TEST_CASE("language_and_inert_keys") {
  KeyMatrix m;
  Keys k;
  k.set(find(KeyKind::Language), true);
  k.set({4, 3}, true);  // 변환: 아무 일 없음
  auto e = run(m, k, 0, 100);
  REQUIRE(e.size() == 1);
  CHECK(e[0].kind == KeyEvent::Language);
}

TEST_CASE("selector_decodes_three_modes") {
  PanelInputs p;
  RawInputs r;
  r.selA_low = true;
  auto c = p.feed(r, 0);
  REQUIRE(c.mode.has_value());
  CHECK(*c.mode == Mode::Draft);
  r.selA_low = false;
  p.feed(r, 5);
  c = p.feed(r, 20);
  REQUIRE(c.mode.has_value());
  CHECK(*c.mode == Mode::Revise);
  r.selB_low = true;
  p.feed(r, 25);
  c = p.feed(r, 40);
  REQUIRE(c.mode.has_value());
  CHECK(*c.mode == Mode::Archive);
}
TEST_CASE("lever_debounced_10ms") {
  PanelInputs p;
  RawInputs r;
  auto c = p.feed(r, 0);
  REQUIRE(c.lever.has_value());
  CHECK_FALSE(*c.lever);
  r.leverLow = true;
  CHECK_FALSE(p.feed(r, 5).lever.has_value());
  r.leverLow = false;  // 튐
  CHECK_FALSE(p.feed(r, 8).lever.has_value());
  r.leverLow = true;
  CHECK_FALSE(p.feed(r, 10).lever.has_value());
  c = p.feed(r, 20);
  REQUIRE(c.lever.has_value());
  CHECK(*c.lever);
}
TEST_CASE("sheet_inserted_after_probe") {
  PanelInputs p;
  RawInputs r;
  auto c = p.feed(r, 0);
  REQUIRE(c.sheet.has_value());
  CHECK_FALSE(*c.sheet);
  CHECK_FALSE(c.probeNeeded);
  r.hrdy = true;
  c = p.feed(r, 50);
  CHECK(c.probeNeeded);
  p.probeResult(false, 50);
  CHECK_FALSE(p.feed(r, 100).probeNeeded);  // 200ms 간격
  c = p.feed(r, 260);
  CHECK(c.probeNeeded);
  p.probeResult(true, 260);
  c = p.feed(r, 265);
  REQUIRE(c.sheet.has_value());
  CHECK(*c.sheet);
  CHECK(p.sheetIn());
}
TEST_CASE("sheet_removed_after_hrdy_low_1s") {
  PanelInputs p;
  RawInputs r;
  r.hrdy = true;
  p.feed(r, 0);
  p.probeResult(true, 0);
  p.feed(r, 5);
  r.hrdy = false;
  CHECK_FALSE(p.feed(r, 100).sheet.has_value());
  CHECK_FALSE(p.feed(r, 1050).sheet.has_value());
  auto c = p.feed(r, 1105);
  REQUIRE(c.sheet.has_value());
  CHECK_FALSE(*c.sheet);
}
TEST_CASE("short_hrdy_glitch_keeps_sheet") {
  PanelInputs p;
  RawInputs r;
  r.hrdy = true;
  p.feed(r, 0);
  p.probeResult(true, 0);
  p.feed(r, 5);
  r.hrdy = false;
  p.feed(r, 100);
  r.hrdy = true;
  p.feed(r, 900);
  r.hrdy = false;
  CHECK_FALSE(p.feed(r, 1500).sheet.has_value());
  CHECK(p.sheetIn());
}

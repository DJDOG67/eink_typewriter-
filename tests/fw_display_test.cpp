#include <doctest/doctest.h>

#include <memory>

#include "day_rollover.hpp"
#include "eink_display.hpp"
#include "fake_buses.hpp"
#include "fw_font_fixture.hpp"

using namespace eink;
using namespace eink::fw;
using namespace eink::fw::test;

namespace {
struct Rig {
  FakeIt8951 dev;
  It8951 drv{dev};
  std::unique_ptr<uint8_t[]> mem{new uint8_t[Framebuffer::kBytes]};
  Framebuffer fb{mem.get()};
  RefreshPolicy pol{2000};
  EinkDisplay disp{drv, fb, testFont(), pol};
  Page page{};
  Rig() {
    DevInfo info;
    drv.init(-1500, &info);
    disp.setDevInfo(info);
    disp.setOnline(true);
    dev.shows.clear();
  }
  void show(CellPos cur) {
    hal::PageView v;
    v.page = &page;
    v.cursor = cur;
    v.showCursor = true;
    disp.showPage(v);
  }
};
int dark(const Framebuffer& fb, int x0, int y0) {
  int n = 0;
  for (int y = y0 + 4; y < y0 + 76; ++y)
    for (int x = x0 + 4; x < x0 + 76; ++x) n += fb.at(x, y) <= 3;
  return n;
}
}  // namespace

TEST_CASE("first_show_is_full_gc16") {
  Rig r;
  r.show(CellPos{0, 0, 1});
  REQUIRE(r.dev.shows.size() == 1);
  CHECK(r.dev.shows[0].w == 1872);
  CHECK(r.dev.shows[0].mode == it8951::kModeGc16);
}
TEST_CASE("show_sends_du_for_typed_cell") {
  Rig r;
  r.show(CellPos{0, 0, 1});
  r.dev.shows.clear();
  r.page.cells[0][1].text = U"가";
  r.show(CellPos{0, 0, 2});
  REQUIRE(r.dev.shows.size() == 1);
  CHECK(r.dev.shows[0].mode == it8951::kModeDu);
  CHECK(r.dev.shows[0].x == 136 + 80);
  CHECK(r.dev.shows[0].w == 160);
  CHECK(dark(r.fb, 136 + 80, 102) > 100);
}
TEST_CASE("full_refresh_then_show_is_gc16_full") {
  Rig r;
  r.show(CellPos{0, 0, 1});
  r.dev.shows.clear();
  r.disp.fullRefresh();
  r.page = Page{};
  r.show(CellPos{0, 0, 1});
  REQUIRE(r.dev.shows.size() == 1);
  CHECK(r.dev.shows[0].w == 1872);
  CHECK(r.dev.shows[0].mode == it8951::kModeGc16);
}
TEST_CASE("idle_tick_restores_gray") {
  Rig r;
  r.disp.tick(0);
  r.show(CellPos{0, 0, 1});
  r.page.cells[0][1].text = U"가";
  r.disp.tick(100);
  r.show(CellPos{0, 0, 2});
  r.dev.shows.clear();
  r.disp.tick(2200);
  REQUIRE(r.dev.shows.size() == 1);
  CHECK(r.dev.shows[0].mode == it8951::kModeGc16);
  CHECK(r.dev.shows[0].w == 1680);
}
TEST_CASE("redraw_all_after_reinit") {
  Rig r;
  r.page.cells[0][1].text = U"가";
  r.show(CellPos{0, 0, 2});
  r.dev.shows.clear();
  r.disp.setOnline(true);
  r.disp.redrawAll();
  REQUIRE(r.dev.shows.size() == 1);
  CHECK(r.dev.shows[0].w == 1872);
  CHECK(dark(r.fb, 136 + 80, 102) > 100);
}
TEST_CASE("offline_writes_no_spi") {
  Rig r;
  r.disp.setOnline(false);
  const int before = r.dev.transfers;
  r.page.cells[0][1].text = U"가";
  r.show(CellPos{0, 0, 2});
  CHECK(r.dev.transfers == before);
  CHECK(dark(r.fb, 136 + 80, 102) > 100);  // 프레임 버퍼는 갱신됨
}
TEST_CASE("spi_failure_goes_offline") {
  Rig r;
  r.show(CellPos{0, 0, 1});
  r.dev.present = false;
  r.page.cells[0][1].text = U"가";
  r.show(CellPos{0, 0, 2});
  CHECK_FALSE(r.disp.online());
}

TEST_CASE("date_change_resets_trip_once") {
  DayRollover d;
  HwState st;
  st.lastDate = "2026-12-11";
  CHECK_FALSE(d.check("2026-12-11", st));
  CHECK(d.check("2026-12-12", st));
  CHECK(st.lastDate == "2026-12-12");
  CHECK_FALSE(d.check("2026-12-12", st));
}
TEST_CASE("first_date_only_records") {
  DayRollover d;
  HwState st;
  CHECK_FALSE(d.check("2026-12-11", st));
  CHECK(st.lastDate == "2026-12-11");
}
TEST_CASE("invalid_date_never_resets") {
  DayRollover d;
  HwState st;
  st.lastDate = "2026-12-11";
  CHECK_FALSE(d.check("2000-01-01", st));
  CHECK_FALSE(d.check("", st));
  CHECK_FALSE(d.check("garbage!!!", st));
  CHECK_FALSE(d.check("2026-13-01", st));
  CHECK(st.lastDate == "2026-12-11");
}

TEST_CASE("sd_warning_survives_full_redraw") {
  Rig r;
  r.disp.setStorageWarning(true);
  r.show(CellPos{0, 0, 1});
  int dark = 0;
  for (int y = 1360; y < 1390; ++y)
    for (int x = 1824; x < 1856; ++x) dark += r.fb.at(x, y) <= 3;
  CHECK(dark > 20);
  r.disp.fullRefresh();
  r.show(CellPos{0, 0, 1});
  r.disp.redrawAll();
  dark = 0;
  for (int y = 1360; y < 1390; ++y)
    for (int x = 1824; x < 1856; ++x) dark += r.fb.at(x, y) <= 3;
  CHECK(dark > 20);
}

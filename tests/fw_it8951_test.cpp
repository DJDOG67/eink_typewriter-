#include <doctest/doctest.h>

#include <memory>

#include "fake_buses.hpp"
#include "it8951.hpp"

using namespace eink::fw;
using namespace eink::fw::test;

namespace {
struct Fb {
  std::unique_ptr<uint8_t[]> mem{new uint8_t[Framebuffer::kBytes]};
  Framebuffer fb{mem.get()};
};
}  // namespace

TEST_CASE("init_reads_devinfo_and_sets_vcom") {
  FakeIt8951 dev;
  It8951 drv(dev);
  DevInfo info;
  REQUIRE(drv.init(-1530, &info));
  CHECK(info.width == 1872);
  CHECK(info.height == 1404);
  CHECK(info.imgBufAddr == 0x001236E0);
  CHECK(dev.vcom == 1530);
  CHECK(dev.regs[it8951::kRegI80Cpcr] == 1);
  CHECK(dev.resets == 1);
}
TEST_CASE("probe_does_not_reset") {
  FakeIt8951 dev;
  It8951 drv(dev);
  DevInfo info;
  REQUIRE(drv.probe(&info));
  CHECK(info.width == 1872);
  CHECK(dev.resets == 0);
}
TEST_CASE("load_area_aligns_to_4px") {
  CHECK(It8951::align4(Rect{137, 10, 80, 5}) == Rect{136, 10, 84, 5});
  CHECK(It8951::align4(Rect{136, 10, 80, 5}) == Rect{136, 10, 80, 5});
  FakeIt8951 dev;
  It8951 drv(dev);
  Fb f;
  f.fb.clear(13);
  REQUIRE(drv.loadArea(0x1000, f.fb, Rect{137, 10, 80, 5}));
  REQUIRE(dev.loads.size() == 1);
  CHECK(dev.loads[0].x == 136);
  CHECK(dev.loads[0].w == 84);
  CHECK(dev.pixelWords.size() == 84 / 4 * 5);
  CHECK(dev.regs[it8951::kRegLisar] == 0x1000);
  CHECK(dev.regs[it8951::kRegLisar + 2] == 0);
  CHECK(dev.commands.back() == it8951::kLdImgEnd);
}
TEST_CASE("display_sends_mode") {
  FakeIt8951 dev;
  It8951 drv(dev);
  REQUIRE(drv.display(Rect{136, 102, 80, 92}, Wave::DU));
  REQUIRE(drv.display(Rect{0, 0, 1872, 1404}, Wave::GC16));
  REQUIRE(dev.shows.size() == 2);
  CHECK(dev.shows[0].mode == it8951::kModeDu);
  CHECK(dev.shows[0].x == 136);
  CHECK(dev.shows[1].mode == it8951::kModeGc16);
}
TEST_CASE("hrdy_timeout_returns_false") {
  FakeIt8951 dev;
  dev.readyFlag = false;
  It8951 drv(dev);
  DevInfo info;
  CHECK_FALSE(drv.init(-1500, &info));
  CHECK(dev.transfers < 50);
  dev.present = false;
  dev.readyFlag = true;
  CHECK_FALSE(drv.probe(&info));
}
TEST_CASE("probe_rejects_wrong_panel") {
  FakeIt8951 dev;
  dev.width = 0xFFFF;
  It8951 drv(dev);
  DevInfo info;
  CHECK_FALSE(drv.probe(&info));
}
TEST_CASE("pixels_arrive_in_order") {
  FakeIt8951 dev;
  It8951 drv(dev);
  Fb f;
  f.fb.clear(15);
  f.fb.set(8, 0, 1);
  f.fb.set(9, 0, 2);
  f.fb.set(10, 0, 3);
  f.fb.set(11, 0, 4);
  REQUIRE(drv.loadArea(0, f.fb, Rect{8, 0, 4, 1}));
  REQUIRE(dev.pixelWords.size() == 1);
  CHECK(dev.pixelWords[0] == 0x4321);  // 첫 픽셀이 아래 4비트 (little endian 팩)
  drv.setReversePacking(true);
  REQUIRE(drv.loadArea(0, f.fb, Rect{8, 0, 4, 1}));
  CHECK(dev.pixelWords[0] == 0x1234);
}

TEST_CASE("waits_for_slow_refresh_by_time") {
  FakeIt8951 dev;
  It8951 drv(dev);
  dev.busyUntil = 1200;  // GC16 · INIT 처럼 오래 걸리는 갱신
  REQUIRE(drv.display(Rect{0, 0, 1872, 1404}, Wave::GC16));
  CHECK(dev.clock >= 1200);
  CHECK(dev.clock < 1400);
}
TEST_CASE("gives_up_on_stuck_refresh") {
  FakeIt8951 dev;
  It8951 drv(dev);
  dev.busyUntil = 100000;
  CHECK_FALSE(drv.display(Rect{0, 0, 80, 80}, Wave::DU));
  CHECK(dev.clock <= 6000);
}

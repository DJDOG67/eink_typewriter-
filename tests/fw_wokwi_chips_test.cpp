// Wokwi 가짜 칩을 PC에서 실제 펌웨어 드라이버(It8951, Mcp23017Matrix)와 맞물려 시험한다.
#include <doctest/doctest.h>

#include <memory>

#include "it8951.hpp"
#include "mcp23017.hpp"
#include "wokwi_mock.hpp"

using namespace eink::fw;
using namespace wokwi_mock;

namespace {

// 드라이버의 SpiBus → 가짜 IT8951 칩의 SPI
struct ChipSpi : SpiBus {
  int cs, hrdy;
  ChipSpi() : cs(findPin("CS", 0)), hrdy(findPin("HRDY", 0)) {}
  void fire(uint32_t v) {
    auto& p = world().pins[static_cast<size_t>(cs)];
    p.value = v;
    p.external = true;
    if (p.watched) p.watch.pin_change(p.watch.user_data, cs, v);
  }
  void select(bool on) override { fire(on ? 0 : 1); }
  uint16_t transfer16(uint16_t w) override {
    uint8_t* b = world().spiBuf;
    if (!b) return 0xFFFF;
    const uint16_t reply = static_cast<uint16_t>((b[0] << 8) | b[1]);
    b[0] = static_cast<uint8_t>(w >> 8);
    b[1] = static_cast<uint8_t>(w & 0xFF);
    const spi_config_t& c = world().spis[0];
    c.done(c.user_data, b, 2);
    return reply;
  }
  bool ready() override { return world().pins[static_cast<size_t>(hrdy)].value != 0; }
  bool waitReady(uint32_t) override { return ready(); }
  void reset() override {}
  uint32_t t = 0;
  uint32_t nowMs() override { return t; }
  void sleepMs(uint32_t ms) override { t += ms; }
};

void startIt8951(bool inserted) {
  reset();
  world().attrValues["inserted"] = inserted ? 1 : 0;
  world().currentChip = 0;
  it8951_chip_init();
}

int fbGray(int x, int y) { return world().fb[static_cast<size_t>((y * 936 + x) * 4)]; }

}  // namespace

TEST_CASE("wokwi_it8951_talks_to_driver") {
  startIt8951(true);
  ChipSpi bus;
  It8951 drv(bus);
  DevInfo info;
  REQUIRE(drv.init(-1500, &info));
  CHECK(info.width == 1872);
  CHECK(info.height == 1404);

  std::unique_ptr<uint8_t[]> mem(new uint8_t[Framebuffer::kBytes]);
  Framebuffer fb(mem.get());
  fb.clear(15);
  fb.fillRect(200, 100, 40, 40, 0);  // 검은 사각형
  REQUIRE(drv.loadArea(info.imgBufAddr, fb, fullRect()));
  REQUIRE(drv.display(fullRect(), Wave::GC16));
  CHECK(fbGray(110, 60) < 30);   // (220,120)/2 → 검정
  CHECK(fbGray(50, 20) > 200);   // 흰 곳
}
TEST_CASE("wokwi_it8951_removed_hrdy_low") {
  startIt8951(false);
  ChipSpi bus;
  CHECK_FALSE(bus.ready());
  It8951 drv(bus);
  DevInfo info;
  CHECK_FALSE(drv.probe(&info));
  world().attrValues["inserted"] = 1;
  world().timers[0].callback(world().timers[0].user_data);
  CHECK(bus.ready());
  CHECK(drv.probe(&info));
}

namespace {
// 드라이버의 I2cBus → 가짜 MCP23017 칩 두 개
struct ChipI2c : I2cBus {
  const i2c_config_t* dev(uint8_t addr) {
    for (auto& c : world().i2cs)
      if (c.address == addr) return &c;
    return nullptr;
  }
  bool write(uint8_t addr, const uint8_t* d, size_t n) override {
    auto* c = dev(addr);
    if (!c) return false;
    c->connect(c->user_data, addr, true);
    for (size_t i = 0; i < n; ++i) c->write(c->user_data, d[i]);
    c->disconnect(c->user_data);
    return true;
  }
  bool read(uint8_t addr, uint8_t reg, uint8_t* out, size_t n) override {
    auto* c = dev(addr);
    if (!c) return false;
    c->connect(c->user_data, addr, true);
    c->write(c->user_data, reg);
    c->connect(c->user_data, addr, false);  // 반복 시작
    for (size_t i = 0; i < n; ++i) out[i] = c->read(c->user_data);
    c->disconnect(c->user_data);
    return true;
  }
};
}  // namespace

TEST_CASE("wokwi_mcp23017_matrix_scan") {
  reset();
  world().attrValues["address"] = 0x20;
  world().currentChip = 0;
  mcp23017_chip_init();
  world().attrValues["address"] = 0x21;
  world().currentChip = 1;
  mcp23017_chip_init();
  // 버튼: 열 칩 GPA4 ↔ 행 칩 GPA1 (r 키)
  const int col = findPin("GPA4", 0), row = findPin("GPA1", 1);
  bool pressed = true;
  world().readHook = [&](int pin) -> uint32_t {
    const Pin& p = world().pins[static_cast<size_t>(pin)];
    if (pin == col && pressed) {
      const Pin& r = world().pins[static_cast<size_t>(row)];
      if (r.mode == OUTPUT_LOW || (r.mode == OUTPUT && r.value == 0)) return 0;
    }
    if (p.mode == INPUT_PULLUP) return 1;
    return p.value;
  };
  ChipI2c bus;
  Mcp23017Matrix m(bus);
  REQUIRE(m.begin());
  uint16_t rows[kMatrixRows];
  REQUIRE(m.scan(rows));
  CHECK(rows[0] == 0);
  CHECK(rows[1] == (1 << 4));
  CHECK(rows[2] == 0);
  pressed = false;
  REQUIRE(m.scan(rows));
  CHECK(rows[1] == 0);
}

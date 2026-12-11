#pragma once
#include <deque>
#include <map>
#include <vector>

#include "buses.hpp"
#include "it8951.hpp"

namespace eink::fw::test {

// IT8951을 흉내 내는 SPI 장치. 받은 워드열을 명령으로 해석해 상태를 남긴다.
struct FakeIt8951 : SpiBus {
  bool present = true;   // 화면 판이 꽂혀 있나
  bool readyFlag = true;
  int width = 1872, height = 1404;
  uint32_t imgBuf = 0x001236E0;

  // 관찰용
  std::vector<uint16_t> commands;
  std::map<uint16_t, uint16_t> regs;
  int vcom = 0;
  int resets = 0;
  struct Area { int x, y, w, h; };
  std::vector<Area> loads;
  struct Show { int x, y, w, h, mode; };
  std::vector<Show> shows;
  std::vector<uint16_t> pixelWords;  // 마지막 load의 픽셀 워드
  int transfers = 0;

  void select(bool on) override {
    if (on) { inSession_ = true; first_ = true; }
    else inSession_ = false;
  }
  bool ready() override { return present && readyFlag; }
  bool waitReady(uint32_t) override { return ready(); }
  void reset() override { ++resets; }
  uint32_t clock = 0;
  uint32_t busyUntil = 0;  // 이 시각까지 LUTAFSR != 0 (화면 갱신 중)
  uint32_t nowMs() override { return clock; }
  void sleepMs(uint32_t ms) override { clock += ms; }
  uint16_t transfer16(uint16_t w) override {
    ++transfers;
    if (!present) return 0xFFFF;
    if (first_) {
      first_ = false;
      pre_ = w;
      readDummy_ = (w == it8951::kPreRead);
      return 0;
    }
    if (pre_ == it8951::kPreCmd) { startCommand(w); return 0; }
    if (pre_ == it8951::kPreWrite) { data(w); return 0; }
    if (pre_ == it8951::kPreRead) {
      if (readDummy_) { readDummy_ = false; return 0; }
      if (out_.empty()) return 0;
      const uint16_t v = out_.front();
      out_.pop_front();
      return v;
    }
    return 0;
  }

 private:
  bool inSession_ = false, first_ = false, readDummy_ = false;
  uint16_t pre_ = 0, cmd_ = 0;
  std::vector<uint16_t> args_;
  std::deque<uint16_t> out_;

  void startCommand(uint16_t c) {
    commands.push_back(c);
    cmd_ = c;
    args_.clear();
    if (c == it8951::kGetDevInfo) {
      out_.clear();
      out_.push_back(static_cast<uint16_t>(width));
      out_.push_back(static_cast<uint16_t>(height));
      out_.push_back(static_cast<uint16_t>(imgBuf & 0xFFFF));
      out_.push_back(static_cast<uint16_t>(imgBuf >> 16));
      for (int i = 0; i < 16; ++i) out_.push_back(0x3030);
    }
    if (c == it8951::kLdImgArea) pixelWords.clear();
  }
  void data(uint16_t w) {
    if (cmd_ == it8951::kLdImgArea && args_.size() >= 5) { pixelWords.push_back(w); return; }
    args_.push_back(w);
    if (cmd_ == it8951::kRegWr && args_.size() == 2) regs[args_[0]] = args_[1];
    if (cmd_ == it8951::kRegRd && args_.size() == 1) {
      out_.clear();
      out_.push_back(args_[0] == it8951::kRegLutAfsr ? (clock < busyUntil ? 1 : 0) : regs[args_[0]]);
    }
    if (cmd_ == it8951::kVcom && args_.size() == 2 && args_[0] == 1) vcom = args_[1];
    if (cmd_ == it8951::kLdImgArea && args_.size() == 5) loads.push_back({args_[1], args_[2], args_[3], args_[4]});
    if (cmd_ == it8951::kDpyArea && args_.size() == 5) shows.push_back({args_[0], args_[1], args_[2], args_[3], args_[4]});
  }
};

}  // namespace eink::fw::test

namespace eink::fw::test {

// MCP23017 두 개를 흉내 내는 I2C 버스. pressed[r][c]면 행이 LOW일 때 그 열이 LOW.
struct FakeMcpBus : I2cBus {
  std::map<uint8_t, std::map<uint8_t, uint8_t>> regs;  // addr → reg → value
  bool pressed[5][14] = {};
  bool fail = false;
  std::vector<std::pair<uint8_t, std::vector<uint8_t>>> writes;

  bool write(uint8_t addr, const uint8_t* d, size_t n) override {
    if (fail || n == 0) return false;
    writes.push_back({addr, std::vector<uint8_t>(d, d + n)});
    for (size_t i = 1; i < n; ++i) regs[addr][static_cast<uint8_t>(d[0] + i - 1)] = d[i];
    return true;
  }
  bool read(uint8_t addr, uint8_t reg, uint8_t* out, size_t n) override {
    if (fail) return false;
    for (size_t i = 0; i < n; ++i) out[i] = value(addr, static_cast<uint8_t>(reg + i));
    return true;
  }
  uint8_t value(uint8_t addr, uint8_t reg) {
    if (addr == 0x20 && (reg == 0x12 || reg == 0x13)) {
      const uint8_t olat = regs[0x21].count(0x14) ? regs[0x21][0x14] : 0xFF;
      // 열 1~7 = GPA0~6, 열 8~14 = GPB0~6 (GPA7·GPB7은 요즘 칩에서 입력이 안 됨)
      uint8_t a = 0xFF, b = 0xFF;
      for (int r = 0; r < 5; ++r)
        if (!(olat & (1 << r)))
          for (int c = 0; c < 14; ++c)
            if (pressed[r][c]) {
              if (c < 7) a &= static_cast<uint8_t>(~(1 << c));
              else b &= static_cast<uint8_t>(~(1 << (c - 7)));
            }
      return reg == 0x12 ? a : b;
    }
    return regs[addr][reg];
  }
};

}  // namespace eink::fw::test

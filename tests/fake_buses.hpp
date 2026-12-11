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
      out_.push_back(args_[0] == it8951::kRegLutAfsr ? 0 : regs[args_[0]]);
    }
    if (cmd_ == it8951::kVcom && args_.size() == 2 && args_[0] == 1) vcom = args_[1];
    if (cmd_ == it8951::kLdImgArea && args_.size() == 5) loads.push_back({args_[1], args_[2], args_[3], args_[4]});
    if (cmd_ == it8951::kDpyArea && args_.size() == 5) shows.push_back({args_[0], args_[1], args_[2], args_[3], args_[4]});
  }
};

}  // namespace eink::fw::test

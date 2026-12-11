#include "it8951.hpp"

#include <algorithm>
#include <cstdlib>

namespace eink::fw {

using namespace it8951;

Rect It8951::align4(Rect r) {
  const int x0 = r.x & ~3;
  const int x1 = (r.x + r.w + 3) & ~3;
  return {x0, r.y, x1 - x0, r.h};
}

bool It8951::command(uint16_t cmd) {
  if (!bus_.waitReady(kTimeoutMs)) return false;
  bus_.select(true);
  bus_.transfer16(kPreCmd);
  const bool ok = bus_.waitReady(kTimeoutMs);
  if (ok) bus_.transfer16(cmd);
  bus_.select(false);
  return ok;
}

bool It8951::writeWord(uint16_t w) { return writeArgs(&w, 1); }

bool It8951::writeArgs(const uint16_t* args, int n) {
  for (int i = 0; i < n; ++i) {
    if (!bus_.waitReady(kTimeoutMs)) return false;
    bus_.select(true);
    bus_.transfer16(kPreWrite);
    const bool ok = bus_.waitReady(kTimeoutMs);
    if (ok) bus_.transfer16(args[i]);
    bus_.select(false);
    if (!ok) return false;
  }
  return true;
}

bool It8951::readWords(uint16_t* out, int n) {
  if (!bus_.waitReady(kTimeoutMs)) return false;
  bus_.select(true);
  bus_.transfer16(kPreRead);
  bool ok = bus_.waitReady(kTimeoutMs);
  if (ok) bus_.transfer16(0);  // 더미
  for (int i = 0; ok && i < n; ++i) {
    ok = bus_.waitReady(kTimeoutMs);
    if (ok) out[i] = bus_.transfer16(0);
  }
  bus_.select(false);
  return ok;
}

bool It8951::writeReg(uint16_t reg, uint16_t value) {
  const uint16_t a[2] = {reg, value};
  return command(kRegWr) && writeArgs(a, 2);
}

bool It8951::readReg(uint16_t reg, uint16_t* value) {
  return command(kRegRd) && writeWord(reg) && readWords(value, 1);
}

bool It8951::devInfo(DevInfo* out) {
  uint16_t w[20] = {};
  if (!command(kGetDevInfo) || !readWords(w, 20)) return false;
  // 패널 크기가 말이 되는지 확인 (빠진 상태에서는 0xFFFF나 0이 읽힌다)
  if (w[0] == 0 || w[0] > 4096 || w[1] == 0 || w[1] > 4096) return false;
  out->width = w[0];
  out->height = w[1];
  out->imgBufAddr = static_cast<uint32_t>(w[2]) | (static_cast<uint32_t>(w[3]) << 16);
  return true;
}

bool It8951::probe(DevInfo* out) { return devInfo(out); }

bool It8951::init(int vcomMv, DevInfo* out) {
  bus_.reset();
  if (!devInfo(out)) return false;
  if (!command(kSysRun)) return false;
  if (!writeReg(kRegI80Cpcr, 0x0001)) return false;  // 팩 모드
  const uint16_t vc[2] = {1, static_cast<uint16_t>(std::abs(vcomMv))};
  return command(kVcom) && writeArgs(vc, 2);
}

bool It8951::waitDisplayReady(uint32_t timeoutMs) {
  // 앞선 화면 갱신(LUT)이 끝날 때까지 시간으로 기다린다. 너무 오래 걸리면 포기.
  const uint32_t start = bus_.nowMs();
  for (;;) {
    uint16_t v = 0xFFFF;
    if (!readReg(kRegLutAfsr, &v)) return false;
    if (v == 0) return true;
    if (bus_.nowMs() - start >= timeoutMs) return false;
    bus_.sleepMs(5);
  }
}

bool It8951::loadArea(uint32_t imgBufAddr, const Framebuffer& fb, Rect area) {
  const Rect r = align4(area);
  if (r.w <= 0 || r.h <= 0) return true;
  if (!waitDisplayReady()) return false;
  if (!writeReg(kRegLisar + 2, static_cast<uint16_t>(imgBufAddr >> 16)) ||
      !writeReg(kRegLisar, static_cast<uint16_t>(imgBufAddr & 0xFFFF)))
    return false;
  const uint16_t args[5] = {static_cast<uint16_t>((0 << 8) | (kBpp4 << 4) | 0), static_cast<uint16_t>(r.x),
                            static_cast<uint16_t>(r.y), static_cast<uint16_t>(r.w), static_cast<uint16_t>(r.h)};
  if (!command(kLdImgArea) || !writeArgs(args, 5)) return false;

  // 픽셀: 한 세션에 쭉 보낸다 (프리앰블 한 번)
  if (!bus_.waitReady(kTimeoutMs)) return false;
  bus_.select(true);
  bus_.transfer16(kPreWrite);
  bool ok = true;
  for (int y = r.y; ok && y < r.y + r.h; ++y) {
    for (int x = r.x; x < r.x + r.w; x += 4) {
      const uint16_t p0 = fb.at(x, y), p1 = fb.at(x + 1, y), p2 = fb.at(x + 2, y), p3 = fb.at(x + 3, y);
      const uint16_t word = reverse_ ? static_cast<uint16_t>((p0 << 12) | (p1 << 8) | (p2 << 4) | p3)
                                     : static_cast<uint16_t>(p0 | (p1 << 4) | (p2 << 8) | (p3 << 12));
      if (!bus_.waitReady(kTimeoutMs)) {
        ok = false;
        break;
      }
      bus_.transfer16(word);
    }
  }
  bus_.select(false);
  return ok && command(kLdImgEnd);
}

bool It8951::display(Rect area, Wave wave) {
  const Rect r = align4(area);
  const uint16_t mode = wave == Wave::DU ? kModeDu : kModeGc16;
  const uint16_t args[5] = {static_cast<uint16_t>(r.x), static_cast<uint16_t>(r.y), static_cast<uint16_t>(r.w),
                            static_cast<uint16_t>(r.h), mode};
  return waitDisplayReady() && command(kDpyArea) && writeArgs(args, 5);
}

bool It8951::clearAll() {
  const uint16_t args[5] = {0, 0, static_cast<uint16_t>(kScreenW), static_cast<uint16_t>(kScreenH), kModeInit};
  // INIT은 오래 걸리므로 끝날 때까지 여기서 기다려 둔다
  return waitDisplayReady() && command(kDpyArea) && writeArgs(args, 5) && waitDisplayReady(kClearTimeoutMs);
}

bool It8951::sleep() { return command(kSleep); }

}  // namespace eink::fw

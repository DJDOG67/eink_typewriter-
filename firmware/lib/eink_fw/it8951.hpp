#pragma once
#include <cstdint>

#include "buses.hpp"
#include "framebuffer.hpp"
#include "refresh_policy.hpp"

// IT8951 (Waveshare 7.8" e-Paper HAT) — SPI 프로토콜
//   명령:  [0x6000][명령]
//   쓰기:  [0x0000][데이터...]
//   읽기:  [0x1000][더미][데이터...]
// 매 워드 앞에서 HRDY를 기다린다. 기다림에는 시간 제한이 있어 화면 판을 빼도 멈추지 않는다.
namespace eink::fw {

namespace it8951 {
constexpr uint16_t kPreCmd = 0x6000, kPreWrite = 0x0000, kPreRead = 0x1000;
constexpr uint16_t kSysRun = 0x0001, kSleep = 0x0003, kRegRd = 0x0010, kRegWr = 0x0011;
constexpr uint16_t kLdImgArea = 0x0021, kLdImgEnd = 0x0022, kDpyArea = 0x0034, kVcom = 0x0039;
constexpr uint16_t kGetDevInfo = 0x0302;
constexpr uint16_t kRegI80Cpcr = 0x0004, kRegLisar = 0x0208, kRegLutAfsr = 0x1224;
constexpr uint16_t kModeInit = 0, kModeDu = 1, kModeGc16 = 2;
constexpr uint16_t kBpp4 = 2;
constexpr uint32_t kTimeoutMs = 1000;
constexpr uint32_t kRefreshTimeoutMs = 3000;  // GC16 ~0.5초, INIT ~2초
constexpr uint32_t kClearTimeoutMs = 5000;
}  // namespace it8951

struct DevInfo {
  int width = 0, height = 0;
  uint32_t imgBufAddr = 0;
};

class It8951 {
 public:
  explicit It8951(SpiBus& bus) : bus_(bus) {}
  // 리셋 → 장치 정보 → 팩 모드 → VCOM. vcomMv는 음수(-1530) 그대로 넘긴다.
  bool init(int vcomMv, DevInfo* out);
  // 꽂힘 확인용: 리셋 없이 장치 정보만 읽는다
  bool probe(DevInfo* out);
  bool loadArea(uint32_t imgBufAddr, const Framebuffer& fb, Rect area);
  bool display(Rect area, Wave wave);
  bool clearAll();  // INIT 모드 전체 지우기 (켤 때 한 번)
  bool sleep();
  // 실물에서 4픽셀 묶음 순서가 뒤집혀 보이면 true (config.ini reversePixels=1)
  void setReversePacking(bool on) { reverse_ = on; }

  static Rect align4(Rect r);  // x, 너비를 4픽셀 단위로

 private:
  SpiBus& bus_;
  bool reverse_ = false;

  bool command(uint16_t cmd);
  bool writeWord(uint16_t w);
  bool writeArgs(const uint16_t* args, int n);
  bool readWords(uint16_t* out, int n);
  bool writeReg(uint16_t reg, uint16_t value);
  bool readReg(uint16_t reg, uint16_t* value);
  bool waitDisplayReady(uint32_t timeoutMs = it8951::kRefreshTimeoutMs);
  bool devInfo(DevInfo* out);
};

}  // namespace eink::fw

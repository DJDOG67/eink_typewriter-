#pragma once
#include <cstdint>
#include <optional>

#include "core/manuscript.hpp"

namespace eink::fw {

struct RawInputs {
  bool leverLow = false;  // 홀 센서: 자석이 가까우면 LOW = 당겨짐
  bool selA_low = false;  // LOW = 초고
  bool selB_low = false;  // LOW = 보관 (둘 다 HIGH = 퇴고)
  bool coverLow = false;  // 리드 스위치: LOW = 덮개 닫힘
  bool hrdy = false;      // IT8951 HRDY (풀다운: 빠지면 LOW)
};

// 레버·셀렉터·덮개 10ms 디바운스, 화면 판 꽂힘 판정.
class PanelInputs {
 public:
  static constexpr uint32_t kDebounceMs = 10, kProbeEveryMs = 200, kRemovedAfterMs = 1000;
  struct Changes {
    std::optional<bool> lever;  // true = 당겨짐
    std::optional<bool> cover;  // true = 닫힘
    std::optional<bool> sheet;  // true = 꽂힘
    std::optional<Mode> mode;
    bool probeNeeded = false;   // IT8951에 장치 정보를 물어보라
  };
  Changes feed(const RawInputs& raw, uint32_t nowMs);
  void probeResult(bool ok, uint32_t nowMs);
  bool sheetIn() const { return sheetIn_; }

 private:
  struct Deb {
    bool stable = false, cand = false, init = false;
    uint32_t since = 0;
    // 바뀌었으면 true
    bool feed(bool v, uint32_t now);
  };
  Deb lever_, cover_, selA_, selB_;
  bool first_ = true;
  bool sheetIn_ = false;
  bool pendingSheet_ = false;
  bool probed_ = false;
  uint32_t lastProbe_ = 0;
  bool lowTiming_ = false;
  uint32_t lowSince_ = 0;
  Mode mode() const;
};

}  // namespace eink::fw

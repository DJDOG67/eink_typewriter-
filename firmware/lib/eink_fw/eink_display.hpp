#pragma once
#include <cstdint>

#include "framebuffer.hpp"
#include "glyph_font.hpp"
#include "hal/hal.hpp"
#include "it8951.hpp"
#include "refresh_policy.hpp"

namespace eink::fw {

// hal::Display 구현: 프레임 버퍼에 그리고, 갱신 정책대로 IT8951에 보낸다.
// 화면 판이 빠져 있으면(offline) 프레임 버퍼만 고치고 SPI는 쓰지 않는다.
class EinkDisplay : public hal::Display {
 public:
  EinkDisplay(It8951& drv, Framebuffer& fb, GlyphFont& font, RefreshPolicy& policy)
      : drv_(drv), fb_(fb), font_(font), policy_(policy) {}
  void setDevInfo(const DevInfo& d) { info_ = d; }
  void showPage(const hal::PageView& view) override;
  void fullRefresh() override { fullPending_ = true; }
  void tick(uint32_t nowMs);
  bool online() const { return online_; }
  // 꽂혀서 초기화가 끝나면 true. 다음 그림은 전체 갱신.
  void setOnline(bool on);
  // 지금 원고를 처음부터 다시 그려 전체 갱신 (다시 꽂힌 뒤 등)
  void redrawAll();
  // SD 카드에 저장할 수 없을 때: 원고지 밖 오른쪽 아래 구석에 작은 ✕ (전체 그림마다 다시 그림)
  void setStorageWarning(bool on) { storageWarning_ = on; }

 private:
  It8951& drv_;
  Framebuffer& fb_;
  GlyphFont& font_;
  RefreshPolicy& policy_;
  DevInfo info_;
  Page shown_{};
  CellPos cur_{0, 0, 0};
  bool showCur_ = false;
  bool first_ = true;
  bool fullPending_ = true;
  bool online_ = false;
  uint32_t nowMs_ = 0;
  bool storageWarning_ = false;
  void apply(const std::vector<RefreshOp>& ops);
};

}  // namespace eink::fw

#pragma once
#include <cstdint>

#include "core/wongoji.hpp"
#include "hal/hal.hpp"
#include "platform/pc/canvas.hpp"
#include "platform/pc/font.hpp"

namespace eink::pc {

// 원고지 화면. 논리 해상도 1872×1404에 그린다.
// showPage는 partialRefreshMs 뒤, fullRefresh는 검은 화면 500ms 뒤 반영한다.
class SdlDisplay : public hal::Display {
 public:
  static constexpr int kW = 1872, kH = 1404;
  SdlDisplay(Font& font, int partialRefreshMs);

  void showPage(const hal::PageView& view) override;
  void fullRefresh() override;

  // 매 프레임 부른다. 그림이 바뀌었으면 true.
  bool update(uint64_t nowMs);
  const Canvas& canvas() const { return canvas_; }

 private:
  Font& font_;
  int partialMs_;
  Canvas canvas_{kW, kH};

  Page shown_{};
  CellPos cursor_{};
  bool showCursor_ = false;

  bool pending_ = false;
  Page pendingPage_{};
  CellPos pendingCursor_{};
  bool pendingShowCursor_ = false;
  uint64_t pendingDue_ = 0;

  uint64_t blackUntil_ = 0;
  bool black_ = false;
  bool firstDraw_ = true;

  uint64_t now() const;
  void render();
};

}  // namespace eink::pc

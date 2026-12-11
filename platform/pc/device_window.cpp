#include "platform/pc/device_window.hpp"

#include <string>

namespace eink::pc {

namespace {
constexpr uint32_t kBg = 0xFFE4E1D9u;
constexpr uint32_t kInk = 0xFF1E1E1Cu;
constexpr uint32_t kDim = 0xFF8A8780u;
constexpr uint32_t kBox = 0xFFF5F3EEu;
constexpr uint32_t kRed = 0xFFB0352Bu;
constexpr int kLabel = 18, kDigit = 30;

bool same(const hal::DeviceStatus& a, const hal::DeviceStatus& b) {
  return a.mode == b.mode && a.sheetIn == b.sheetIn && a.on == b.on && a.bellCovered == b.bellCovered &&
         a.leverDown == b.leverDown && a.hangul == b.hangul && a.saveFailed == b.saveFailed;
}
}  // namespace

void DevicePanel::flash(BellTone tone, bool covered, uint64_t nowMs) {
  flashTone_ = tone;
  flashCovered_ = covered;
  flashUntil_ = nowMs + 300;
  dirty_ = true;
}

bool DevicePanel::update(const hal::DeviceStatus& s, uint64_t nowMs) {
  const bool fl = nowMs < flashUntil_;
  if (fl != flashing_) {
    flashing_ = fl;
    dirty_ = true;
  }
  if (!haveLast_ || !same(s, last_)) dirty_ = true;
  if (!dirty_) return false;
  last_ = s;
  haveLast_ = true;
  dirty_ = false;
  render(s);
  return true;
}

void DevicePanel::wheel(int x, int y, const char32_t* label, int value) {
  canvas_.text(font_, label, x, y + 30, kLabel, kInk);
  std::string digits = std::to_string(value % 100000);
  while (digits.size() < 5) digits = "0" + digits;
  for (int i = 0; i < 5; ++i) {
    const int bx = x + 64 + i * 40;
    canvas_.fill(bx, y, 36, 44, kBox);
    canvas_.frame(bx, y, 36, 44, 2, kInk);
    const std::u32string d(1, static_cast<char32_t>(digits[static_cast<size_t>(i)]));
    const int w = canvas_.measure(font_, d, kDigit);
    canvas_.text(font_, d, bx + (36 - w) / 2, y + 34, kDigit, kInk);
  }
}

void DevicePanel::render(const hal::DeviceStatus& s) {
  canvas_.clear(kBg);
  wheel(20, 16, U"TRIP", trip_);
  wheel(20, 70, U"ODO", odo_);
  canvas_.fill(20, 126, kW - 40, 1, kDim);

  int y = 156;
  auto row = [&](const char32_t* name, std::initializer_list<std::pair<const char32_t*, bool>> opts) {
    canvas_.text(font_, name, 20, y, kLabel, kDim);
    int x = 110;
    for (const auto& [label, on] : opts) {
      const std::u32string l(label);
      const int w = canvas_.measure(font_, l, kLabel);
      if (on) {
        canvas_.fill(x - 4, y - 18, w + 8, 24, kInk);
        canvas_.text(font_, l, x, y, kLabel, kBox);
      } else {
        canvas_.text(font_, l, x, y, kLabel, kDim);
      }
      x += w + 16;
    }
    y += 28;
  };
  row(U"셀렉터", {{U"초고", s.mode == Mode::Draft}, {U"퇴고", s.mode == Mode::Revise}, {U"보관", s.mode == Mode::Archive}});
  row(U"레버", {{U"올라옴", !s.leverDown}, {U"당겨짐", s.leverDown}});
  row(U"벨 덮개", {{U"열림", !s.bellCovered}, {U"닫힘", s.bellCovered}});
  row(U"화면 판", {{U"꽂힘", s.sheetIn}, {U"빠짐", !s.sheetIn}});
  row(U"입력", {{U"한", s.hangul}, {U"영", !s.hangul}});

  if (s.saveFailed) {
    canvas_.fill(20, kH - 30, kW - 40, 24, kRed);
    canvas_.text(font_, U"저장 실패 — 폴더 쓰기 권한을 확인하세요", 28, kH - 12, 15, kBox);
  }
  // 전원 등과 벨 표시
  canvas_.fill(kW - 40, 16, 16, 16, s.on ? kRed : kDim);
  if (flashing_) {
    const char32_t* t = flashCovered_ ? U"진동"
                        : flashTone_ == BellTone::Tick ? U"똑"
                        : flashTone_ == BellTone::Ding ? U"띵"
                                                       : U"띵띵";
    const std::u32string l(t);
    const int w = canvas_.measure(font_, l, 22);
    canvas_.fill(kW - 30 - w - 12, 36, w + 16, 30, kInk);
    canvas_.text(font_, l, kW - 30 - w - 4, 59, 22, kBox);
  }
}

}  // namespace eink::pc

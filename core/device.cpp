#include "core/device.hpp"

#include <cstdlib>

namespace eink {

namespace {

// {"trip":N,"odo":N} 에서 정수 하나를 읽는다. 실패하면 0.
int readInt(const std::string& json, const char* key) {
  const std::string needle = std::string("\"") + key + "\"";
  const size_t k = json.find(needle);
  if (k == std::string::npos) return 0;
  size_t i = json.find(':', k + needle.size());
  if (i == std::string::npos) return 0;
  ++i;
  while (i < json.size() && json[i] == ' ') ++i;
  if (i >= json.size() || json[i] < '0' || json[i] > '9') return 0;
  long v = std::strtol(json.c_str() + i, nullptr, 10);
  return (v < 0 || v > 99999) ? 0 : static_cast<int>(v);
}

}  // namespace

Device::Device(hal::Display& d, hal::Bell& b, hal::CounterMech& c, hal::Storage& s, hal::Clock& k,
               Config cfg)
    : display_(d), bell_(b), counter_(c), storage_(s), clock_(k), config_(cfg),
      tally_(cfg.dailyGoal, 0, 0) {}

void Device::start() {
  int trip = 0, odo = 0;
  if (auto st = storage_.loadState()) {
    trip = readInt(*st, "trip");
    odo = readInt(*st, "odo");
  }
  tally_ = Tally(config_.dailyGoal, trip, odo);

  if (auto latest = storage_.loadLatest()) {
    ms_ = Manuscript::fromFileText(*latest);
    lastSaved_ = *latest;
  }
  relayout();
  tally_.setBaseline(static_cast<int>(layout_.pages.size()), layout_.totalRows);
  counter_.show(tally_.trip(), tally_.odo());
  on_ = false;
  sheetIn_ = false;
}

void Device::relayout() {
  layout_ = layoutWongoji(ms_.paragraphsForLayout(), ms_.cursorPara(), ms_.cursorOffset());
}

void Device::draw() {
  const int page = layout_.cursor.page;
  if (shownPage_ >= 0 && page != shownPage_) display_.fullRefresh();
  shownPage_ = page;
  hal::PageView view;
  view.page = &layout_.pages[static_cast<size_t>(page)];
  view.cursor = layout_.cursor;
  view.showCursor = true;
  display_.showPage(view);
}

void Device::afterEdit() {
  autosavePending_ = true;
  lastEditMs_ = clock_.nowMs();
  relayout();
  const auto tones = tally_.update(static_cast<int>(layout_.pages.size()), layout_.totalRows);
  for (BellTone t : tones) bell_.ring(t, cover_);
  if (!tones.empty()) counter_.show(tally_.trip(), tally_.odo());
  draw();
}

void Device::saveState() {
  storage_.saveState("{\"trip\":" + std::to_string(tally_.trip()) +
                     ",\"odo\":" + std::to_string(tally_.odo()) + "}");
}

bool Device::saveText(const std::string& text) {
  if (text == lastSaved_) return true;
  if (storage_.saveVersion(clock_.today(), text) < 1) {
    saveFailed_ = true;  // lastSaved_를 바꾸지 않으므로 다음 저장 때 다시 시도한다
    return false;
  }
  lastSaved_ = text;
  saveFailed_ = false;
  return true;
}

void Device::save() {
  ms_.commitComposing();
  saveText(ms_.toFileText());
  autosavePending_ = false;
  saveState();
}

void Device::key(char ascii) {
  if (!on_) return;
  ms_.typeKey(ascii);
  afterEdit();
}

void Device::backspace() {
  if (!on_) return;
  if (ms_.backspace()) afterEdit();
}

void Device::left() {
  if (!on_) return;
  ms_.moveLeft();
  afterEdit();
}

void Device::right() {
  if (!on_) return;
  ms_.moveRight();
  afterEdit();
}

void Device::toggleLanguage() {
  if (!on_) return;
  ms_.toggleLanguage();
  afterEdit();
}

void Device::leverDown() {
  leverDown_ = true;
  if (!on_) return;
  handle(lever_.press(clock_.nowMs()));
}

void Device::leverUp() {
  leverDown_ = false;
  if (!on_) return;
  handle(lever_.release(clock_.nowMs()));
}

void Device::tick() {
  if (!on_) return;
  const uint64_t now = clock_.nowMs();
  handle(lever_.tick(now));
  if (on_ && autosavePending_ && now - lastEditMs_ >= config_.autosaveIdleMs) {
    // 조합 중인 글자는 건드리지 않고 사본에서 확정해 저장한다
    Manuscript copy = ms_;
    copy.commitComposing();
    if (saveText(copy.toFileText())) autosavePending_ = false;
    else lastEditMs_ = now;  // 실패하면 한 주기 뒤 다시
    saveState();
  }
}

void Device::handle(LeverAction a) {
  switch (a) {
    case LeverAction::None:
      return;
    case LeverAction::Paragraph:
      ms_.newParagraph();
      afterEdit();
      return;
    case LeverAction::Scene:
      ms_.convertLastBreakToScene();
      afterEdit();
      return;
    case LeverAction::Finish:
      save();
      on_ = false;
      return;
  }
}

void Device::setMode(Mode m) {
  ms_.setMode(m);
  if (!on_) return;
  if (m == Mode::Archive) save();
  afterEdit();
}

void Device::toggleSheet() {
  if (!sheetIn_) {
    sheetIn_ = true;
    on_ = true;
    relayout();
    shownPage_ = -1;  // 꽂을 때는 깜빡임 없이 마지막 장을 보여준다
    draw();
    return;
  }
  if (on_) save();
  sheetIn_ = false;
  on_ = false;
}

void Device::toggleBellCover() { cover_ = !cover_; }

void Device::resetTrip() {
  tally_.resetTrip();
  counter_.show(tally_.trip(), tally_.odo());
  saveState();
}

hal::DeviceStatus Device::status() const {
  hal::DeviceStatus s;
  s.mode = ms_.mode();
  s.sheetIn = sheetIn_;
  s.on = on_;
  s.bellCovered = cover_;
  s.leverDown = leverDown_;
  s.hangul = ms_.hangul();
  s.saveFailed = saveFailed_;
  return s;
}

}  // namespace eink

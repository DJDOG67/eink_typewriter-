#include "core/manuscript.hpp"

#include "core/utf.hpp"

namespace eink {

Manuscript::Manuscript() { paras_.push_back({}); }

void Manuscript::setMode(Mode m) {
  if (m == Mode::Archive) commitComposing();
  mode_ = m;
}

void Manuscript::insert(const std::u32string& s) {
  if (s.empty()) return;
  paras_[cp_].text.insert(static_cast<size_t>(co_), s);
  co_ += static_cast<int>(s.size());
}

void Manuscript::commitComposing() { insert(ime_.flush().committed); }

void Manuscript::typeKey(char ascii) {
  if (mode_ == Mode::Archive) return;
  if (hangul_) {
    insert(ime_.key(ascii).committed);
  } else {
    commitComposing();
    insert(std::u32string(1, static_cast<char32_t>(static_cast<unsigned char>(ascii))));
  }
}

void Manuscript::toggleLanguage() {
  commitComposing();
  hangul_ = !hangul_;
}

void Manuscript::newParagraph() {
  if (mode_ == Mode::Archive) return;
  commitComposing();
  ParagraphIn rest;
  rest.text = paras_[cp_].text.substr(static_cast<size_t>(co_));
  paras_[cp_].text.erase(static_cast<size_t>(co_));
  paras_.insert(paras_.begin() + cp_ + 1, rest);
  ++cp_;
  co_ = 0;
  lastBreakPara_ = cp_;
}

void Manuscript::convertLastBreakToScene() {
  if (lastBreakPara_ >= 0 && lastBreakPara_ < static_cast<int>(paras_.size()))
    paras_[lastBreakPara_].sceneBefore = true;
}

bool Manuscript::backspace() {
  if (mode_ != Mode::Revise) return false;
  if (ime_.composing()) {
    ime_.backspace();
    return ime_.lastBackspaceConsumed();
  }
  if (co_ > 0) {
    paras_[cp_].text.erase(static_cast<size_t>(co_ - 1), 1);
    --co_;
    return true;
  }
  if (cp_ > 0) {  // 문단 첫머리: 앞 문단과 합친다
    const int prevLen = static_cast<int>(paras_[cp_ - 1].text.size());
    paras_[cp_ - 1].text += paras_[cp_].text;
    paras_.erase(paras_.begin() + cp_);
    --cp_;
    co_ = prevLen;
    lastBreakPara_ = -1;
    return true;
  }
  return false;
}

void Manuscript::moveLeft() {
  if (mode_ != Mode::Revise) return;
  commitComposing();
  if (co_ > 0) {
    --co_;
  } else if (cp_ > 0) {
    --cp_;
    co_ = static_cast<int>(paras_[cp_].text.size());
  }
}

void Manuscript::moveRight() {
  if (mode_ != Mode::Revise) return;
  commitComposing();
  if (co_ < static_cast<int>(paras_[cp_].text.size())) {
    ++co_;
  } else if (cp_ + 1 < static_cast<int>(paras_.size())) {
    ++cp_;
    co_ = 0;
  }
}

std::vector<ParagraphIn> Manuscript::paragraphsForLayout() const {
  std::vector<ParagraphIn> out = paras_;
  if (char32_t c = ime_.composingChar())
    out[cp_].text.insert(static_cast<size_t>(co_), 1, c);
  return out;
}

int Manuscript::cursorOffset() const { return co_ + (ime_.composing() ? 1 : 0); }

std::string Manuscript::toFileText() const {
  std::u32string out;
  for (size_t i = 0; i < paras_.size(); ++i) {
    if (i > 0) {
      out += U'\n';
      if (paras_[i].sceneBefore) out += U"\n\n";
    }
    out += paras_[i].text;
  }
  return u32ToUtf8(out);
}

Manuscript Manuscript::fromFileText(const std::string& text) {
  // 줄 단위로 나눈 뒤, 내용 있는 줄 앞에 빈 줄이 2개 이상 있으면 장면 전환.
  std::vector<std::u32string> lines;
  std::u32string cur;
  for (char32_t c : utf8ToU32(text)) {
    if (c == U'\r') continue;
    if (c == U'\n') { lines.push_back(cur); cur.clear(); }
    else cur += c;
  }
  lines.push_back(cur);

  Manuscript m;
  m.paras_.clear();
  m.paras_.push_back({lines[0], false});
  size_t i = 1;
  while (i < lines.size()) {
    size_t empties = 0;
    while (i < lines.size() && lines[i].empty()) { ++empties; ++i; }
    if (i == lines.size()) {  // 끝에 남은 빈 줄은 빈 문단
      for (size_t k = 0; k < empties; ++k) m.paras_.push_back({});
      break;
    }
    bool scene = false;
    if (empties >= 2) { scene = true; empties -= 2; }
    for (size_t k = 0; k < empties; ++k) m.paras_.push_back({});
    m.paras_.push_back({lines[i], scene});
    ++i;
  }
  m.cp_ = static_cast<int>(m.paras_.size()) - 1;
  m.co_ = static_cast<int>(m.paras_.back().text.size());
  return m;
}

}  // namespace eink

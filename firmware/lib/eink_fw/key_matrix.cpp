#include "key_matrix.hpp"

#include <cstring>

namespace eink::fw {

namespace {

constexpr KeyDef C(char p, char s) { return {KeyKind::Char, p, s}; }
constexpr KeyDef K(KeyKind k) { return {k, 0, 0}; }
constexpr KeyDef N{};

const KeyDef kLayout[kMatrixRows][kMatrixCols] = {
    {C('`', '~'), C('1', '!'), C('2', '@'), C('3', '#'), C('4', '$'), C('5', '%'), C('6', '^'), C('7', '&'),
     C('8', '*'), C('9', '('), C('0', ')'), C('-', '_'), C('=', '+'), K(KeyKind::Backspace)},
    {K(KeyKind::Inert), C('q', 'Q'), C('w', 'W'), C('e', 'E'), C('r', 'R'), C('t', 'T'), C('y', 'Y'),
     C('u', 'U'), C('i', 'I'), C('o', 'O'), C('p', 'P'), C('[', '{'), C(']', '}'), C('\\', '|')},
    {K(KeyKind::Inert), C('a', 'A'), C('s', 'S'), C('d', 'D'), C('f', 'F'), C('g', 'G'), C('h', 'H'),
     C('j', 'J'), C('k', 'K'), C('l', 'L'), C(';', ':'), C('\'', '"'), K(KeyKind::Enter), N},
    {K(KeyKind::Shift), C('z', 'Z'), C('x', 'X'), C('c', 'C'), C('v', 'V'), C('b', 'B'), C('n', 'N'),
     C('m', 'M'), C(',', '<'), C('.', '>'), C('/', '?'), K(KeyKind::Shift), N, N},
    {K(KeyKind::Inert), K(KeyKind::Language), C(' ', ' '), K(KeyKind::Inert), K(KeyKind::Inert),
     K(KeyKind::Left), K(KeyKind::Right), N, N, N, N, N, N, N},
};

bool repeats(KeyKind k) { return k == KeyKind::Backspace || k == KeyKind::Left || k == KeyKind::Right; }

}  // namespace

KeyDef keyAt(int row, int col) {
  if (row < 0 || row >= kMatrixRows || col < 0 || col >= kMatrixCols) return {};
  return kLayout[row][col];
}

int keyCount() {
  int n = 0;
  for (int r = 0; r < kMatrixRows; ++r)
    for (int c = 0; c < kMatrixCols; ++c) n += kLayout[r][c].kind != KeyKind::None;
  return n;
}

bool KeyMatrix::shift() const {
  for (int r = 0; r < kMatrixRows; ++r)
    for (int c = 0; c < kMatrixCols; ++c)
      if (stable_[r][c] && kLayout[r][c].kind == KeyKind::Shift) return true;
  return false;
}

std::vector<KeyEvent> KeyMatrix::feed(const uint16_t rows[kMatrixRows], uint32_t now) {
  std::vector<KeyEvent> out;
  // 이번 스캔에서 확정된 변화를 모은다
  struct Change { int r, c; bool down; };
  std::vector<Change> changes;
  for (int r = 0; r < kMatrixRows; ++r)
    for (int c = 0; c < kMatrixCols; ++c) {
      const bool raw = (rows[r] >> c) & 1;
      if (raw == stable_[r][c]) {
        count_[r][c] = 0;
        continue;
      }
      if (++count_[r][c] >= kStableScans) {
        count_[r][c] = 0;
        stable_[r][c] = raw;
        changes.push_back({r, c, raw});
      }
    }
  // Shift는 다른 키보다 먼저 반영돼 있다(stable_ 갱신이 끝났으므로)
  const bool sh = shift();
  auto emit = [&](const KeyDef& d, bool down) {
    switch (d.kind) {
      case KeyKind::Char:
        if (down) out.push_back({KeyEvent::Char, sh ? d.shifted : d.plain, true});
        break;
      case KeyKind::Backspace:
        if (down) out.push_back({KeyEvent::Backspace, 0, true});
        break;
      case KeyKind::Left:
        if (down) out.push_back({KeyEvent::Left, 0, true});
        break;
      case KeyKind::Right:
        if (down) out.push_back({KeyEvent::Right, 0, true});
        break;
      case KeyKind::Language:
        if (down) out.push_back({KeyEvent::Language, 0, true});
        break;
      case KeyKind::Enter:
        out.push_back({KeyEvent::Enter, 0, down});
        break;
      default:
        break;
    }
  };
  for (const auto& ch : changes) {
    const KeyDef d = kLayout[ch.r][ch.c];
    emit(d, ch.down);
    if (ch.down && repeats(d.kind)) nextRepeat_[ch.r][ch.c] = now + kRepeatDelayMs;
  }
  // 누르고 있는 반복 키
  for (int r = 0; r < kMatrixRows; ++r)
    for (int c = 0; c < kMatrixCols; ++c) {
      const KeyDef d = kLayout[r][c];
      if (!stable_[r][c] || !repeats(d.kind)) continue;
      if (static_cast<int32_t>(now - nextRepeat_[r][c]) >= 0) {
        emit(d, true);
        nextRepeat_[r][c] = now + kRepeatEveryMs;
      }
    }
  return out;
}

}  // namespace eink::fw

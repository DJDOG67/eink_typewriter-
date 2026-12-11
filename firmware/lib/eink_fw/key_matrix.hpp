#pragma once
#include <cstdint>
#include <vector>

#include "mcp23017.hpp"

namespace eink::fw {

// 설계 7장 키 배치
//  1: ` 1 2 3 4 5 6 7 8 9 0 - = Backspace
//  2: Tab Q W E R T Y U I O P [ ] (백슬래시)
//  3: Caps A S D F G H J K L ; ' Enter
//  4: Shift Z X C V B N M , . / Shift
//  5: Ctrl 언어 Space 변환 AltGr ← →
enum class KeyKind : uint8_t { None, Char, Backspace, Enter, Shift, Language, Left, Right, Inert };

struct KeyDef {
  KeyKind kind = KeyKind::None;
  char plain = 0, shifted = 0;
};
KeyDef keyAt(int row, int col);
int keyCount();  // 배치된 키 수 (60)

struct KeyEvent {
  enum Kind { Char, Backspace, Left, Right, Language, Enter } kind;
  char ch = 0;
  bool down = true;
};

// 5ms마다 스캔 결과를 넣으면 확정된 키 이벤트를 낸다.
class KeyMatrix {
 public:
  static constexpr int kStableScans = 2;
  static constexpr uint32_t kRepeatDelayMs = 500, kRepeatEveryMs = 50;
  std::vector<KeyEvent> feed(const uint16_t rows[kMatrixRows], uint32_t nowMs);

 private:
  bool stable_[kMatrixRows][kMatrixCols] = {};
  uint8_t count_[kMatrixRows][kMatrixCols] = {};
  uint32_t nextRepeat_[kMatrixRows][kMatrixCols] = {};
  bool shift() const;
};

}  // namespace eink::fw

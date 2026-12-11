#pragma once
#include <string>
#include <vector>

namespace eink {

// 2벌식 한글 조합기. 입력은 QWERTY 물리 위치의 ASCII (Shift 반영).
class Dubeolsik {
 public:
  struct Output {
    std::u32string committed;  // 이번 입력으로 확정된 문자들
    char32_t composing = 0;    // 조합 중인 음절 또는 자모 (0이면 없음)
  };

  Output key(char ascii);
  Output backspace();
  Output flush();
  bool composing() const;
  char32_t composingChar() const { return current(); }  // 조합 중인 글자 (없으면 0)
  bool lastBackspaceConsumed() const { return lastBackspaceConsumed_; }

 private:
  int cho_ = -1;   // 초성 인덱스 (0~18)
  int jung_ = -1;  // 중성 인덱스 (0~20)
  int jong_ = 0;   // 종성 인덱스 (0~27, 0은 없음)
  bool lastBackspaceConsumed_ = false;

  struct State { int cho, jung, jong; };
  std::vector<State> history_;  // 자모 하나씩 되돌리기 위한 이전 상태

  char32_t current() const;
  void reset();
  void pushHistory();
};

}  // namespace eink

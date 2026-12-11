#pragma once
#include <string>
#include <vector>

#include "core/hangul.hpp"
#include "core/wongoji.hpp"

namespace eink {

enum class Mode { Draft, Revise, Archive };

// 원고: 문단, 커서, 모드 규칙, 파일 형식.
// 파일 형식: 문단은 '\n'으로 구분, 장면 전환 문단 앞에는 '\n\n'을 더 둔다 (빈 줄 두 개).
class Manuscript {
 public:
  Manuscript();

  void setMode(Mode m);
  Mode mode() const { return mode_; }

  void typeKey(char ascii);
  void toggleLanguage();
  bool hangul() const { return hangul_; }

  void newParagraph();
  void convertLastBreakToScene();

  bool backspace();
  void moveLeft();
  void moveRight();
  void commitComposing();

  std::vector<ParagraphIn> paragraphsForLayout() const;
  int cursorPara() const { return cp_; }
  int cursorOffset() const;

  std::string toFileText() const;
  static Manuscript fromFileText(const std::string& text);

 private:
  Mode mode_ = Mode::Draft;
  bool hangul_ = true;
  std::vector<ParagraphIn> paras_;
  int cp_ = 0;               // 커서 문단
  int co_ = 0;               // 커서 오프셋 (확정 문자 기준)
  int lastBreakPara_ = -1;   // 마지막 newParagraph로 생긴 문단
  Dubeolsik ime_;

  void insert(const std::u32string& s);
};

}  // namespace eink

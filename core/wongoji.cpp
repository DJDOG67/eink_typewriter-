#include "core/wongoji.hpp"

namespace eink {

namespace {

bool isPunctuation(char32_t c) {
  switch (c) {
    case U'.': case U',': case U'?': case U'!': case U':': case U';':
    case U'\'': case U'"': case 0x2026: /* … */ case 0x00B7: /* · */
    case 0x201C: case 0x201D: case 0x2018: case 0x2019:     /* “ ” ‘ ’ */
    case 0x300C: case 0x300D: case 0x300E: case 0x300F:     /* 「 」 『 』 */
    case 0x00AB: case 0x00BB:                               /* « » */
    case 0x3002: case 0x3001:                               /* 。 、 */
      return true;
    default:
      return false;
  }
}

// 한 칸에 두 자를 넣는 문자: 아라비아 숫자, 영문 소문자
bool isHalfWidth(char32_t c) { return (c >= U'0' && c <= U'9') || (c >= U'a' && c <= U'z'); }

class Writer {
 public:
  LayoutResult result;
  int rowsOnPage = 0;
  int row = 0;
  int col = 0;

  Writer() { result.pages.resize(1); }

  void newPage() {
    result.pages.emplace_back();
    rowsOnPage = 0;
  }

  void newRow() {
    if (rowsOnPage == kRows) newPage();
    row = rowsOnPage++;
    col = 0;
    ++result.totalRows;
  }

  Page& page() { return result.pages.back(); }
  int pageIndex() const { return static_cast<int>(result.pages.size()) - 1; }
};

}  // namespace

LayoutResult layoutWongoji(const std::vector<ParagraphIn>& paras, int cursorPara, int cursorOffset) {
  Writer w;
  bool cursorSet = false;

  for (int p = 0; p < static_cast<int>(paras.size()); ++p) {
    const auto& para = paras[p];
    if (para.sceneBefore && w.rowsOnPage > 0) w.newPage();
    w.newRow();
    w.col = 1;  // 문단 첫 칸은 비운다

    const std::u32string& t = para.text;
    size_t i = 0;
    while (i < t.size()) {
      if (p == cursorPara && !cursorSet && static_cast<int>(i) >= cursorOffset) {
        w.result.cursor = {w.pageIndex(), w.row, w.col};
        cursorSet = true;
      }
      const size_t start = i;
      std::u32string token(1, t[i]);
      if (isHalfWidth(t[i]) && i + 1 < t.size() && isHalfWidth(t[i + 1])) token += t[i + 1];
      i += token.size();

      if (w.col == kCols) {
        if (token.size() == 1 && isPunctuation(token[0])) {
          w.page().cells[w.row][kCols - 1].text += token;  // 줄 끝 문장부호는 마지막 칸에 함께
          continue;
        }
        w.newRow();
      }
      if (w.col == 0 && token == U" ") continue;  // 줄 첫 칸의 띄어쓰기는 생략

      Cell& cell = w.page().cells[w.row][w.col];
      cell.text = token;
      cell.sourceIndex = static_cast<int>(start);
      ++w.col;
    }
    if (p == cursorPara && !cursorSet) {
      w.result.cursor = {w.pageIndex(), w.row, w.col};
      cursorSet = true;
    }
  }
  return w.result;
}

}  // namespace eink

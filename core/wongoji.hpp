#pragma once
#include <string>
#include <vector>

namespace eink {

constexpr int kCols = 20;
constexpr int kRows = 10;

struct Cell {
  std::u32string text;   // 비어 있으면 빈 칸
  int sourceIndex = -1;  // 문단 안에서 이 칸 첫 문자의 오프셋, 빈 칸은 -1
};

struct Page {
  Cell cells[kRows][kCols];
};

struct ParagraphIn {
  std::u32string text;
  bool sceneBefore = false;  // 이 문단 앞에서 장면 전환 (새 원고지 장)
};

// col은 kCols와 같을 수 있다: "꽉 찬 줄의 끝"을 뜻한다.
struct CellPos {
  int page = 0;
  int row = 0;
  int col = 0;
};

struct LayoutResult {
  std::vector<Page> pages;  // 최소 1장
  int totalRows = 0;        // 사용된 줄 수 누계
  CellPos cursor;
};

LayoutResult layoutWongoji(const std::vector<ParagraphIn>& paras, int cursorPara, int cursorOffset);

}  // namespace eink

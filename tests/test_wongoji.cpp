#include <doctest/doctest.h>
#include "core/wongoji.hpp"
using namespace eink;

static std::u32string row(const Page& p, int r) {
  std::u32string s;
  for (int c = 0; c < kCols; ++c) {
    const auto& t = p.cells[r][c].text;
    s += (t.empty() || t == U" ") ? std::u32string(U"_") : t;  // 빈 칸과 띄어쓰기 칸은 "_"
  }
  return s;
}
TEST_CASE("paragraph_first_cell_empty") { auto L = layoutWongoji({{U"가나", false}}, 0, 0); CHECK(row(L.pages[0], 0).substr(0, 3) == U"_가나"); }
TEST_CASE("space_takes_cell")           { auto L = layoutWongoji({{U"가 나", false}}, 0, 0); CHECK(row(L.pages[0], 0).substr(0, 4) == U"_가_나"); }
TEST_CASE("space_at_line_start_dropped") {
  std::u32string t(19, U'가'); t += U" 나";
  auto L = layoutWongoji({{t, false}}, 0, 0); CHECK(L.pages[0].cells[1][0].text == U"나");
}
TEST_CASE("punctuation_after_full_line_joins_last_cell") {
  std::u32string t(19, U'가'); t += U".";
  auto L = layoutWongoji({{t, false}}, 0, 0);
  CHECK(L.pages[0].cells[0][19].text == U"가."); CHECK(L.totalRows == 1);
}
TEST_CASE("digits_and_lowercase_two_per_cell") {
  auto L = layoutWongoji({{U"2026abc", false}}, 0, 0);
  CHECK(L.pages[0].cells[0][1].text == U"20"); CHECK(L.pages[0].cells[0][2].text == U"26");
  CHECK(L.pages[0].cells[0][3].text == U"ab"); CHECK(L.pages[0].cells[0][4].text == U"c");
}
TEST_CASE("new_paragraph_new_row") {
  auto L = layoutWongoji({{U"가", false}, {U"나", false}}, 1, 1);
  CHECK(L.pages[0].cells[1][1].text == U"나"); CHECK(L.totalRows == 2);
}
TEST_CASE("eleventh_row_new_page") { std::vector<ParagraphIn> v(11, {U"가", false}); auto L = layoutWongoji(v, 10, 1); CHECK(L.pages.size() == 2); }
TEST_CASE("scene_break_new_page") {
  auto L = layoutWongoji({{U"가", false}, {U"나", true}}, 1, 1);
  CHECK(L.pages.size() == 2); CHECK(L.pages[1].cells[0][1].text == U"나");
}
TEST_CASE("punctuation_after_full_page_stays") {
  std::vector<ParagraphIn> v(9, {U"가", false});
  std::u32string last(19, U'가'); last += U".";
  v.push_back({last, false});
  auto L = layoutWongoji(v, 9, 20); CHECK(L.pages.size() == 1);
}
TEST_CASE("cursor_maps_to_cell") { auto L = layoutWongoji({{U"가나", false}}, 0, 1); CHECK(L.cursor.row == 0); CHECK(L.cursor.col == 2); }

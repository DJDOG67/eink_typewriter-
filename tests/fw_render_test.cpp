#include <doctest/doctest.h>

#include <memory>

#include "framebuffer.hpp"
#include "fw_font_fixture.hpp"
#include "refresh_policy.hpp"

using namespace eink;
using namespace eink::fw;

namespace {
struct Fb {
  std::unique_ptr<uint8_t[]> mem{new uint8_t[Framebuffer::kBytes]};
  Framebuffer fb{mem.get()};
};
Page pageWith(std::initializer_list<std::pair<int, std::u32string>> cells) {
  Page p{};
  for (const auto& [col, t] : cells) p.cells[0][col].text = t;
  return p;
}
int darkPixels(const Framebuffer& fb, Rect r, int maxGray) {
  int n = 0;
  for (int y = r.y; y < r.y + r.h; ++y)
    for (int x = r.x; x < r.x + r.w; ++x) n += fb.at(x, y) <= maxGray;
  return n;
}
}  // namespace

TEST_CASE("geometry_matches_pc") {
  CHECK(cellRect(0, 0) == Rect{136, 102, 80, 92});
  CHECK(cellRect(2, 3) == Rect{136 + 240, 102 + 240, 80, 92});
  CHECK(cellRect(0, kCols).x == 136 + 1600);
  CHECK(rowRect(1) == Rect{136, 222, 1680, 92});
  CHECK(fullRect() == Rect{0, 0, 1872, 1404});
}
TEST_CASE("blank_page_draws_grid") {
  Fb f;
  drawPage(f.fb, testFont(), Page{}, CellPos{0, 0, 0}, false);
  CHECK(f.fb.at(0, 0) == kGrayBg);
  CHECK(f.fb.at(136, 102 + 40) == kGrayGrid);   // 첫 칸 왼쪽 선
  CHECK(f.fb.at(136 + 40, 102) == kGrayGrid);   // 첫 칸 위 선
  CHECK(f.fb.at(136 + 40, 102 + 40) == kGrayBg);  // 칸 안
  CHECK(f.fb.at(136 + 40, 102 + 100) == kGrayBg);  // 줄 사이
}
TEST_CASE("glyph_drawn_in_cell") {
  Fb f;
  drawPage(f.fb, testFont(), pageWith({{1, U"가"}}), CellPos{0, 0, 2}, false);
  CHECK(darkPixels(f.fb, Rect{136 + 80 + 4, 106, 72, 72}, 3) > 100);
  CHECK(darkPixels(f.fb, Rect{136 + 4, 106, 72, 72}, 3) == 0);
}
TEST_CASE("half_width_pair_side_by_side") {
  Fb f;
  drawPage(f.fb, testFont(), pageWith({{0, U"ab"}}), CellPos{0, 0, 1}, false);
  CHECK(darkPixels(f.fb, Rect{136 + 4, 106, 36, 72}, 3) > 10);
  CHECK(darkPixels(f.fb, Rect{136 + 42, 106, 36, 72}, 3) > 10);
}
TEST_CASE("period_lower_left") {
  Fb f;
  drawPage(f.fb, testFont(), pageWith({{0, U"."}}), CellPos{0, 0, 1}, false);
  CHECK(darkPixels(f.fb, Rect{136 + 4, 102 + 50, 36, 28}, 3) > 5);
  CHECK(darkPixels(f.fb, Rect{136 + 44, 106, 32, 72}, 3) == 0);
}
TEST_CASE("cursor_line_under_cell") {
  Fb f;
  drawPage(f.fb, testFont(), Page{}, CellPos{0, 0, 3}, true);
  CHECK(f.fb.at(136 + 3 * 80 + 40, 102 + 86) == kGrayInk);
  CHECK(f.fb.at(136 + 2 * 80 + 40, 102 + 86) == kGrayBg);
}
TEST_CASE("draw_cell_matches_full_draw") {
  Fb a, b;
  const Page p = pageWith({{0, U"가"}, {1, U"나"}});
  drawPage(a.fb, testFont(), p, CellPos{0, 0, 2}, true);
  drawPage(b.fb, testFont(), pageWith({{0, U"가"}}), CellPos{0, 0, 1}, true);
  drawCell(b.fb, testFont(), p, 0, 1, CellPos{0, 0, 2}, true);
  drawCell(b.fb, testFont(), p, 0, 2, CellPos{0, 0, 2}, true);
  int diff = 0;
  for (int y = 0; y < kScreenH; y += 2)
    for (int x = 0; x < kScreenW; x += 2) diff += a.fb.at(x, y) != b.fb.at(x, y);
  CHECK(diff == 0);
}

TEST_CASE("typing_updates_one_cell_du") {
  RefreshPolicy pol(2000);
  auto ops = pol.onShow(pageWith({{0, U"가"}}), pageWith({{0, U"가"}, {1, U"나"}}), CellPos{0, 0, 1},
                        CellPos{0, 0, 1}, false, 1000);
  REQUIRE(ops.size() == 1);
  CHECK(ops[0].wave == Wave::DU);
  CHECK_FALSE(ops[0].full);
  CHECK(ops[0].area == cellRect(0, 1));
}
TEST_CASE("cursor_move_marks_two_cells") {
  RefreshPolicy pol(2000);
  auto ops = pol.onShow(pageWith({{0, U"가"}}), pageWith({{0, U"가"}, {1, U"나"}}), CellPos{0, 0, 1},
                        CellPos{0, 0, 2}, false, 1000);
  REQUIRE(ops.size() == 1);  // 붙은 두 칸은 하나로
  CHECK(ops[0].area == Rect{136 + 80, 102, 160, 92});
}
TEST_CASE("row_change_adds_gc16_of_old_row") {
  RefreshPolicy pol(2000);
  Page a{}, b{};
  b.cells[1][0].text = U" ";
  auto ops = pol.onShow(a, b, CellPos{0, 0, 20}, CellPos{0, 1, 1}, false, 1000);
  bool gcOld = false;
  for (auto& o : ops) gcOld |= o.wave == Wave::GC16 && o.area == rowRect(0);
  CHECK(gcOld);
}
TEST_CASE("idle_restores_gray_once") {
  RefreshPolicy pol(2000);
  pol.onShow(Page{}, pageWith({{0, U"가"}}), CellPos{0, 0, 0}, CellPos{0, 0, 1}, false, 1000);
  CHECK(pol.onTick(2999).empty());
  auto ops = pol.onTick(3000);
  REQUIRE(ops.size() == 1);
  CHECK(ops[0].wave == Wave::GC16);
  CHECK(ops[0].area == rowRect(0));
  CHECK(pol.onTick(9000).empty());
}
TEST_CASE("page_change_full_gc16") {
  RefreshPolicy pol(2000);
  auto ops = pol.onShow(pageWith({{0, U"가"}}), Page{}, CellPos{0, 9, 20}, CellPos{1, 0, 1}, true, 1000);
  REQUIRE(ops.size() == 1);
  CHECK(ops[0].full);
  CHECK(ops[0].wave == Wave::GC16);
  CHECK(pol.onTick(9000).empty());
}
TEST_CASE("no_change_no_ops") {
  RefreshPolicy pol(2000);
  CHECK(pol.onShow(Page{}, Page{}, CellPos{0, 0, 0}, CellPos{0, 0, 0}, false, 1000).empty());
}

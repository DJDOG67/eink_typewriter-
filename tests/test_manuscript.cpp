#include <doctest/doctest.h>
#include "core/manuscript.hpp"
using namespace eink;

static void typeStr(Manuscript& m, const char* k) { for (; *k; ++k) m.typeKey(*k); }

TEST_CASE("draft_backspace_locked") { Manuscript m; typeStr(m, "rk"); m.commitComposing(); CHECK_FALSE(m.backspace()); CHECK(m.toFileText() == "가"); }
TEST_CASE("revise_backspace_jamo_then_char") {
  Manuscript m; typeStr(m, "rkskr"); m.setMode(Mode::Revise);
  CHECK(m.backspace()); m.commitComposing(); CHECK(m.toFileText() == "가나");
  CHECK(m.backspace()); CHECK(m.toFileText() == "가");
}
TEST_CASE("archive_ignores_typing") { Manuscript m; m.setMode(Mode::Archive); typeStr(m, "rk"); m.commitComposing(); CHECK(m.toFileText() == ""); }
TEST_CASE("file_format_roundtrip") {
  Manuscript m; typeStr(m, "rk"); m.newParagraph(); typeStr(m, "sk"); m.newParagraph(); m.convertLastBreakToScene(); typeStr(m, "ek"); m.commitComposing();
  CHECK(m.toFileText() == "가\n나\n\n\n다");
  CHECK(Manuscript::fromFileText(m.toFileText()).toFileText() == m.toFileText());
}
TEST_CASE("english_toggle") { Manuscript m; m.toggleLanguage(); typeStr(m, "ab"); m.commitComposing(); CHECK(m.toFileText() == "ab"); }
TEST_CASE("revise_insert_at_cursor") {
  Manuscript m; typeStr(m, "rkek"); m.commitComposing(); m.setMode(Mode::Revise); m.moveLeft();
  typeStr(m, "sk"); m.commitComposing(); CHECK(m.toFileText() == "가나다");
}
TEST_CASE("layout_includes_composing") {
  Manuscript m; typeStr(m, "rk");
  auto ps = m.paragraphsForLayout(); CHECK(ps[0].text == U"가"); CHECK(m.cursorOffset() == 1);
}

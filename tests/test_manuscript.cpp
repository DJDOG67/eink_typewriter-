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
  CHECK(m.toFileText() == "가\n나\n* * *\n다");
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

TEST_CASE("two_empty_paragraphs_roundtrip") {
  Manuscript m; typeStr(m, "rk"); m.newParagraph(); m.newParagraph(); m.newParagraph(); typeStr(m, "sk"); m.commitComposing();
  const auto t = m.toFileText();
  CHECK(t == "가\n\n\n나");
  auto r = Manuscript::fromFileText(t);
  CHECK(r.toFileText() == t);
  CHECK(r.paragraphsForLayout().size() == 4);
  CHECK_FALSE(r.paragraphsForLayout()[3].sceneBefore);
}
TEST_CASE("trailing_scene_roundtrip") {
  Manuscript m; typeStr(m, "rk"); m.newParagraph(); m.convertLastBreakToScene();
  const auto t = m.toFileText();
  auto r = Manuscript::fromFileText(t);
  REQUIRE(r.paragraphsForLayout().size() == 2);
  CHECK(r.paragraphsForLayout()[1].sceneBefore);
  CHECK(r.paragraphsForLayout()[1].text.empty());
}
TEST_CASE("scene_then_empty_paragraph_roundtrip") {
  Manuscript m; typeStr(m, "rk"); m.newParagraph(); m.convertLastBreakToScene(); m.newParagraph(); typeStr(m, "sk"); m.commitComposing();
  auto r = Manuscript::fromFileText(m.toFileText());
  auto p = r.paragraphsForLayout();
  REQUIRE(p.size() == 3);
  CHECK(p[1].sceneBefore); CHECK_FALSE(p[2].sceneBefore);
}
TEST_CASE("archive_ignores_scene") {
  Manuscript m; typeStr(m, "rk"); m.newParagraph(); typeStr(m, "sk"); m.setMode(Mode::Archive);
  m.newParagraph(); m.convertLastBreakToScene();
  CHECK(m.toFileText() == "가\n나");
}

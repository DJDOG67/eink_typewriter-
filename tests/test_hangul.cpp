#include <doctest/doctest.h>
#include "core/hangul.hpp"
using namespace eink;

static std::u32string type(Dubeolsik& d, const char* keys) {
  std::u32string out;
  for (const char* p = keys; *p; ++p) out += d.key(*p).committed;
  out += d.flush().committed;
  return out;
}
TEST_CASE("basic_syllable")       { Dubeolsik d; CHECK(type(d, "rk") == U"가"); }
TEST_CASE("final_consonant")      { Dubeolsik d; CHECK(type(d, "rkr") == U"각"); }
TEST_CASE("final_moves_to_next")  { Dubeolsik d; CHECK(type(d, "rkrk") == U"가가"); }
TEST_CASE("double_final")         { Dubeolsik d; CHECK(type(d, "rkfr") == U"갉"); }
TEST_CASE("double_final_split")   { Dubeolsik d; CHECK(type(d, "rkfrk") == U"갈가"); }
TEST_CASE("compound_vowel")       { Dubeolsik d; CHECK(type(d, "dhk") == U"와"); }
TEST_CASE("shift_tense")          { Dubeolsik d; CHECK(type(d, "Rk") == U"까"); CHECK(type(d, "dO") == U"얘"); }
TEST_CASE("lone_jamo")            { Dubeolsik d; CHECK(type(d, "r") == U"ㄱ"); CHECK(type(d, "k") == U"ㅏ"); }
TEST_CASE("composing_commits_before_non_jamo") {
  Dubeolsik d; d.key('r'); auto o = d.key('k'); CHECK(o.composing == U'가');
  o = d.key('1'); CHECK(o.committed == U"가1"); CHECK(o.composing == 0);
}
TEST_CASE("backspace_removes_jamo") {
  Dubeolsik d; d.key('r'); d.key('k'); auto o = d.key('r'); CHECK(o.composing == U'각');
  o = d.backspace(); CHECK(o.composing == U'가'); CHECK(d.lastBackspaceConsumed());
  d.flush(); d.backspace(); CHECK_FALSE(d.lastBackspaceConsumed());
}

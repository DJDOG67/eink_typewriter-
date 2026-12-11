#include <doctest/doctest.h>

#include <algorithm>
#include <fstream>
#include <iterator>

#include "glyph_font.hpp"
#include "tools/fontgen/font_builder.hpp"

using namespace eink::fw;
using eink::fontgen::buildFont;

namespace {
const std::vector<uint8_t>& otf() {
  static std::vector<uint8_t> data = [] {
    std::ifstream f(EINK_FONT_PATH, std::ios::binary);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
  }();
  return data;
}
}  // namespace

TEST_CASE("font_roundtrip") {
  REQUIRE(otf().size() > 1000000);
  auto bin = buildFont(otf(), {U'가', U'A', U'.'}, 4);
  MemorySource src(bin.data(), bin.size());
  GlyphFont f;
  REQUIRE(f.open(src));
  CHECK(f.pixelSize(kSizeFull) == 64);
  CHECK(f.pixelSize(kSizeHalf) == 44);
  CHECK(f.ascent(kSizeFull) > 40);
  GlyphView g;
  REQUIRE(f.glyph(U'가', kSizeFull, &g));
  CHECK(g.w > 20);
  CHECK(g.h > 20);
  CHECK(g.yoff < 0);
  int inked = 0, full = 0;
  for (int y = 0; y < g.h; ++y)
    for (int x = 0; x < g.w; ++x) {
      inked += g.ink(x, y) > 0;
      full += g.ink(x, y) == 15;
    }
  CHECK(inked > 50);
  CHECK(full > 10);
  GlyphView half;
  REQUIRE(f.glyph(U'A', kSizeHalf, &half));
  CHECK(half.h < g.h);
}
TEST_CASE("missing_glyph_false") {
  auto bin = buildFont(otf(), {U'가'}, 4);
  MemorySource src(bin.data(), bin.size());
  GlyphFont f;
  REQUIRE(f.open(src));
  GlyphView g;
  CHECK_FALSE(f.glyph(0x4E00, kSizeFull, &g));
  CHECK_FALSE(f.glyph(U'나', kSizeFull, &g));
}
TEST_CASE("bpp1_packs_bits") {
  auto bin4 = buildFont(otf(), {U'가'}, 4);
  auto bin1 = buildFont(otf(), {U'가'}, 1);
  CHECK(bin1.size() < bin4.size());
  MemorySource src(bin1.data(), bin1.size());
  GlyphFont f;
  REQUIRE(f.open(src));
  CHECK(f.bpp() == 1);
  GlyphView g;
  REQUIRE(f.glyph(U'가', kSizeFull, &g));
  int inked = 0;
  for (int y = 0; y < g.h; ++y)
    for (int x = 0; x < g.w; ++x) {
      const int v = g.ink(x, y);
      CHECK((v == 0 || v == 15));
      inked += v > 0;
    }
  CHECK(inked > 50);
}
TEST_CASE("rejects_bad_magic") {
  std::vector<uint8_t> junk(64, 0x41);
  MemorySource src(junk.data(), junk.size());
  GlyphFont f;
  CHECK_FALSE(f.open(src));
  CHECK_FALSE(f.isOpen());
}
TEST_CASE("char_sets") {
  CHECK(eink::fontgen::ks2350Hangul().size() == 2350);
  CHECK(eink::fontgen::allHangul().size() == 11172);
  auto b = eink::fontgen::basicChars();
  CHECK(std::find(b.begin(), b.end(), U'~') != b.end());
  CHECK(std::find(b.begin(), b.end(), char32_t(0x201C)) != b.end());
}

#include <doctest/doctest.h>
#include "core/utf.hpp"
using namespace eink;

TEST_CASE("utf_roundtrip") { CHECK(u32ToUtf8(utf8ToU32("원고지 abc 2026")) == "원고지 abc 2026"); }

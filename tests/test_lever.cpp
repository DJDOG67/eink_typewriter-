#include <doctest/doctest.h>
#include "core/lever.hpp"
using namespace eink;

TEST_CASE("lever_single") { LeverDetector l; l.press(0); CHECK(l.release(100) == LeverAction::Paragraph); }
TEST_CASE("lever_double") { LeverDetector l; l.press(0); l.release(100); l.press(600); CHECK(l.release(700) == LeverAction::Scene); }
TEST_CASE("lever_double_too_slow") { LeverDetector l; l.press(0); l.release(100); l.press(1700); CHECK(l.release(1800) == LeverAction::Paragraph); }
TEST_CASE("lever_hold") {
  LeverDetector l; l.press(0);
  CHECK(l.tick(1999) == LeverAction::None); CHECK(l.tick(2000) == LeverAction::Finish);
  CHECK(l.tick(2500) == LeverAction::None); CHECK(l.release(3000) == LeverAction::None);
}
TEST_CASE("lever_triple_is_scene_then_paragraph") {
  LeverDetector l; l.press(0); l.release(50); l.press(100);
  CHECK(l.release(150) == LeverAction::Scene); l.press(200); CHECK(l.release(250) == LeverAction::Paragraph);
}

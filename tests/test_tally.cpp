#include <doctest/doctest.h>
#include "core/tally.hpp"
using namespace eink;
using V = std::vector<BellTone>;

TEST_CASE("tick_on_new_row")  { Tally t(10, 0, 0); t.setBaseline(1, 1); CHECK(t.update(1, 2) == V{BellTone::Tick}); }
TEST_CASE("ding_on_new_page") { Tally t(10, 0, 0); t.setBaseline(1, 10); CHECK(t.update(2, 11) == V{BellTone::Ding}); CHECK(t.trip() == 1); CHECK(t.odo() == 1); }
TEST_CASE("dingding_on_goal") { Tally t(2, 1, 5); t.setBaseline(2, 20); CHECK(t.update(3, 21) == V{BellTone::DingDing}); CHECK(t.trip() == 2); CHECK(t.odo() == 6); }
TEST_CASE("no_decrease")      { Tally t(10, 0, 0); t.setBaseline(1, 5); t.update(1, 3); CHECK(t.update(1, 5).empty()); }
TEST_CASE("reset_trip_keeps_odo") { Tally t(10, 3, 7); t.resetTrip(); CHECK(t.trip() == 0); CHECK(t.odo() == 7); }
TEST_CASE("no_page_event_for_trailing_punctuation") { Tally t(10, 0, 0); t.setBaseline(1, 10); CHECK(t.update(1, 10).empty()); }

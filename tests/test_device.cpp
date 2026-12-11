#include <doctest/doctest.h>
#include "fake_hal.hpp"
using namespace eink;
using namespace eink::test;

TEST_CASE("first_run_starts_empty") { Rig r; r.storage.state = "{broken"; r.dev.start(); CHECK(r.dev.trip() == 0); CHECK(r.dev.odo() == 0); CHECK_FALSE(r.dev.status().on); }
TEST_CASE("keys_ignored_when_off") { Rig r; r.dev.start(); r.dev.key('r'); r.dev.toggleSheet(); r.dev.toggleSheet(); CHECK(r.storage.saves == 0); }
TEST_CASE("insert_turns_on_and_draws") { Rig r; r.dev.start(); r.dev.toggleSheet(); CHECK(r.dev.status().on); CHECK(r.display.shows >= 1); }
TEST_CASE("remove_sheet_commits_and_saves") {
  Rig r; r.dev.start(); r.dev.toggleSheet(); r.dev.key('r'); r.dev.key('k'); r.dev.toggleSheet();
  CHECK(r.storage.lastText == "가"); CHECK_FALSE(r.dev.status().on);
}
TEST_CASE("no_save_when_unchanged") { Rig r; r.dev.start(); r.dev.toggleSheet(); r.dev.toggleSheet(); r.dev.toggleSheet(); r.dev.toggleSheet(); CHECK(r.storage.saves == 0); }
TEST_CASE("page_fill_rings_ding_and_refreshes") {
  Rig r; r.dev.start(); r.dev.toggleSheet();
  for (int i = 0; i < 10; ++i) {
    r.dev.key('r'); r.dev.key('k'); r.clock.ms += 100;
    r.dev.leverDown(); r.clock.ms += 50; r.dev.leverUp(); r.clock.ms += 2000;
  }
  CHECK(r.bell.count(BellTone::Ding) == 1); CHECK(r.dev.trip() == 1); CHECK(r.display.fullRefreshes == 1);
}
TEST_CASE("lever_hold_finishes") {
  Rig r; r.dev.start(); r.dev.toggleSheet(); r.dev.key('r'); r.dev.key('k');
  r.dev.leverDown(); r.clock.ms += 2000; r.dev.tick();
  CHECK_FALSE(r.dev.status().on); CHECK(r.storage.saves == 1);
}
TEST_CASE("bell_cover_passes_flag") {
  Rig r; r.dev.start(); r.dev.toggleSheet(); r.dev.toggleBellCover(); r.dev.key('r'); r.dev.key('k');
  r.dev.leverDown(); r.dev.leverUp(); CHECK(r.bell.lastCovered);
}
TEST_CASE("state_persists_trip_odo") { Rig r; r.storage.state = R"({"trip":2,"odo":40})"; r.dev.start(); CHECK(r.dev.trip() == 2); CHECK(r.dev.odo() == 40); }
TEST_CASE("resume_loads_latest_manuscript_without_ringing") {
  Rig r; r.storage.latest = "가\n나"; r.dev.start(); r.dev.toggleSheet();
  CHECK(r.bell.tones.empty()); r.dev.toggleSheet(); CHECK(r.storage.saves == 0);
}

TEST_CASE("failed_save_is_retried_and_reported") {
  Rig r; r.dev.start(); r.dev.toggleSheet(); r.dev.key('r'); r.dev.key('k');
  r.storage.failNext = 1; r.dev.toggleSheet();
  CHECK(r.storage.saves == 0); CHECK(r.dev.status().saveFailed);
  r.dev.toggleSheet(); r.dev.toggleSheet();
  CHECK(r.storage.saves == 1); CHECK(r.storage.lastText == "가"); CHECK_FALSE(r.dev.status().saveFailed);
}
TEST_CASE("archive_double_lever_changes_nothing") {
  Rig r; r.dev.start(); r.dev.toggleSheet(); r.dev.key('r'); r.dev.key('k');
  r.dev.leverDown(); r.dev.leverUp(); r.clock.ms += 3000; r.dev.key('s'); r.dev.key('k');
  r.dev.setMode(Mode::Archive); const int saved = r.storage.saves;
  r.dev.leverDown(); r.dev.leverUp(); r.clock.ms += 100; r.dev.leverDown(); r.dev.leverUp();
  r.dev.toggleSheet();
  CHECK(r.storage.saves == saved); CHECK(r.storage.lastText == "가\n나");
}
TEST_CASE("autosave_after_idle") {
  Rig r; r.dev.start(); r.dev.toggleSheet(); r.dev.key('r'); r.dev.key('k');
  r.clock.ms += 59000; r.dev.tick(); CHECK(r.storage.saves == 0);
  r.clock.ms += 2000; r.dev.tick(); CHECK(r.storage.saves == 1); CHECK(r.storage.lastText == "가");
  CHECK(r.dev.status().on);
  r.clock.ms += 120000; r.dev.tick(); CHECK(r.storage.saves == 1);
}

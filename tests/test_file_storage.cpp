#include <doctest/doctest.h>

#include <filesystem>

#include "platform/pc/config.hpp"
#include "platform/pc/file_storage.hpp"

namespace fs = std::filesystem;
using namespace eink::pc;

namespace {
std::string freshRoot(const char* name) {
  const fs::path p = fs::temp_directory_path() / name;
  fs::remove_all(p);
  fs::create_directories(p);
  return p.string();
}
}  // namespace

TEST_CASE("storage_numbers_versions_without_overwrite") {
  FileStorage s(freshRoot("eink_fs_a"));
  CHECK(s.saveVersion("2026-12-11", "a") == 1);
  CHECK(s.saveVersion("2026-12-11", "b") == 2);
  CHECK(*s.loadLatest() == "b");
}
TEST_CASE("storage_falls_back_when_latest_unreadable") {
  const std::string root = freshRoot("eink_fs_b");
  FileStorage s(root);
  s.saveVersion("2026-12-11", "good");
  // 읽을 수 없는 "최신" 원고 (같은 이름의 폴더)
  fs::create_directories(fs::u8path(root + "/manuscripts/2026-12-11/\xEC\xB4\x88\xEA\xB3\xA0-02.txt"));
  auto latest = s.loadLatest();
  REQUIRE(latest.has_value());
  CHECK(*latest == "good");
}

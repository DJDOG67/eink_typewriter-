#include <doctest/doctest.h>

#include "storage_names.hpp"

using namespace eink::fw;

TEST_CASE("version_file_names") {
  CHECK(versionFileName(1) == "draft-01.txt");
  CHECK(versionFileName(123) == "draft-123.txt");
  CHECK(parseVersionFile("draft-07.txt") == 7);
  CHECK(parseVersionFile("DRAFT-07.TXT") == 7);  // FAT은 대문자로 돌려줄 수 있다
  CHECK(parseVersionFile("draft-.txt") == -1);
  CHECK(parseVersionFile("draft-07.txt.tmp") == -1);
  CHECK(parseVersionFile("notes.txt") == -1);
  CHECK(isDateDir("2026-12-11"));
  CHECK_FALSE(isDateDir("2026-12-1x"));
}
TEST_CASE("newest_first_and_next") {
  std::vector<VersionRef> v{{"2026-12-10", 3}, {"2026-12-11", 1}, {"2026-12-11", 2}};
  sortNewestFirst(v);
  CHECK(v[0].date == "2026-12-11");
  CHECK(v[0].n == 2);
  CHECK(v[2].date == "2026-12-10");
  CHECK(nextVersion({}) == 1);
  CHECK(nextVersion({1, 2, 5}) == 6);
}

TEST_CASE("storage_date_never_empty") {
  CHECK(storageDate("2026-12-11", "2026-12-10") == "2026-12-11");
  CHECK(storageDate("", "2026-12-10") == "2026-12-10");          // 시계를 잃으면 마지막으로 안 날짜
  CHECK(storageDate("", "") == "0000-00-00");                    // 한 번도 몰랐으면 고정 폴더
  CHECK(storageDate("garbage", "") == "0000-00-00");
  CHECK(isDateDir(storageDate("", "")));
}

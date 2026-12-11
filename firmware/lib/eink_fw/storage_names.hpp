#pragma once
#include <string>
#include <vector>

namespace eink::fw {

// SD 카드 파일 이름. ESP32의 FAT은 한글 파일 이름을 안전하게 못 쓰므로 ASCII로 쓴다.
//   /manuscripts/YYYY-MM-DD/draft-NN.txt   (PC 시뮬레이터의 초고-NN.txt 와 같은 내용)
std::string versionFileName(int n);         // 1 → "draft-01.txt"
int parseVersionFile(const std::string& name);  // "draft-07.txt" → 7, 아니면 -1
bool isDateDir(const std::string& name);    // "2026-12-11"

struct VersionRef {
  std::string date;
  int n;
};
// 최신부터 (날짜 내림차순, 같은 날은 번호 내림차순)
void sortNewestFirst(std::vector<VersionRef>& v);
// 이미 있는 번호들 다음 번호 (빈 번호를 다시 쓰지 않는다)
int nextVersion(const std::vector<int>& existing);
// 원고를 넣을 날짜 폴더. 시계가 날짜를 모르면 마지막으로 안 날짜, 그것도 없으면 "0000-00-00".
std::string storageDate(const std::string& today, const std::string& lastKnown);

}  // namespace eink::fw

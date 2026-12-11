#include "storage_names.hpp"

#include <algorithm>
#include <cctype>

namespace eink::fw {

std::string versionFileName(int n) {
  std::string nn = std::to_string(n);
  if (nn.size() < 2) nn = "0" + nn;
  return "draft-" + nn + ".txt";
}

int parseVersionFile(const std::string& raw) {
  std::string name = raw;
  for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  const std::string pre = "draft-", suf = ".txt";
  if (name.size() <= pre.size() + suf.size() || name.compare(0, pre.size(), pre) != 0 ||
      name.compare(name.size() - suf.size(), suf.size(), suf) != 0)
    return -1;
  const std::string num = name.substr(pre.size(), name.size() - pre.size() - suf.size());
  if (num.empty() || num.size() > 4) return -1;
  for (char c : num)
    if (c < '0' || c > '9') return -1;
  return std::stoi(num);
}

bool isDateDir(const std::string& d) {
  if (d.size() != 10 || d[4] != '-' || d[7] != '-') return false;
  for (size_t i : {0u, 1u, 2u, 3u, 5u, 6u, 8u, 9u})
    if (d[i] < '0' || d[i] > '9') return false;
  return true;
}

void sortNewestFirst(std::vector<VersionRef>& v) {
  std::sort(v.begin(), v.end(), [](const VersionRef& a, const VersionRef& b) {
    return a.date != b.date ? a.date > b.date : a.n > b.n;
  });
}

int nextVersion(const std::vector<int>& existing) {
  int m = 0;
  for (int n : existing) m = std::max(m, n);
  return m + 1;
}

std::string storageDate(const std::string& today, const std::string& lastKnown) {
  if (isDateDir(today) && today != "0000-00-00") return today;
  if (isDateDir(lastKnown)) return lastKnown;
  return "0000-00-00";
}

}  // namespace eink::fw

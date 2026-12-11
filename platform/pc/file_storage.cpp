#include "platform/pc/file_storage.hpp"

#include <algorithm>
#include <filesystem>
#include <tuple>
#include <vector>

#include "platform/pc/config.hpp"

namespace fs = std::filesystem;

namespace eink::pc {

namespace {

const char* kPrefix = "\xEC\xB4\x88\xEA\xB3\xA0-";  // "초고-"

std::string versionName(int n) {
  std::string nn = std::to_string(n);
  if (nn.size() < 2) nn = "0" + nn;
  return kPrefix + nn + ".txt";
}

// "초고-NN.txt" 이면 NN, 아니면 -1
int versionOf(const std::string& name) {
  const std::string pre = kPrefix;
  if (name.size() <= pre.size() + 4 || name.compare(0, pre.size(), pre) != 0) return -1;
  if (name.compare(name.size() - 4, 4, ".txt") != 0) return -1;
  const std::string num = name.substr(pre.size(), name.size() - pre.size() - 4);
  if (num.empty() || num.size() > 4) return -1;
  for (char c : num)
    if (c < '0' || c > '9') return -1;
  return std::stoi(num);
}

std::string u8(const fs::path& p) {
  const auto s = p.u8string();
  return std::string(s.begin(), s.end());
}

}  // namespace

int FileStorage::saveVersion(const std::string& date, const std::string& text) {
  const std::string dir = root_ + "/manuscripts/" + date;
  std::error_code ec;
  fs::create_directories(fs::u8path(dir), ec);
  for (int n = 1; n < 10000; ++n) {
    const std::string path = dir + "/" + versionName(n);
    if (fs::exists(fs::u8path(path), ec)) continue;
    return writeFile(path, text) ? n : -1;
  }
  return -1;
}

std::optional<std::string> FileStorage::loadLatest() {
  std::error_code ec;
  const fs::path base = fs::u8path(root_ + "/manuscripts");
  if (!fs::is_directory(base, ec)) return std::nullopt;
  // (날짜, 번호, 경로)를 모아 최신부터 읽을 수 있는 것을 고른다
  std::vector<std::tuple<std::string, int, fs::path>> all;
  for (const auto& e : fs::directory_iterator(base, ec)) {
    if (!e.is_directory(ec)) continue;
    const std::string name = u8(e.path().filename());
    if (name.size() != 10 || name[4] != '-' || name[7] != '-') continue;
    for (const auto& f : fs::directory_iterator(e.path(), ec)) {
      const int n = versionOf(u8(f.path().filename()));
      if (n >= 0) all.emplace_back(name, n, f.path());
    }
  }
  std::sort(all.begin(), all.end(), [](const auto& x, const auto& y) {
    return std::tie(std::get<0>(x), std::get<1>(x)) > std::tie(std::get<0>(y), std::get<1>(y));
  });
  for (const auto& [date, n, path] : all) {
    if (!fs::is_regular_file(path, ec)) continue;
    bool ok = false;
    std::string text = readFile(u8(path), &ok);
    if (ok) return text;
  }
  return std::nullopt;
}

std::optional<std::string> FileStorage::loadState() {
  bool ok = false;
  std::string s = readFile(root_ + "/state.json", &ok);
  if (!ok) return std::nullopt;
  return s;
}

void FileStorage::saveState(const std::string& json) { writeFile(root_ + "/state.json", json); }

}  // namespace eink::pc

#include "sd_storage.hpp"

#include <vector>

#include "storage_names.hpp"

using namespace eink::fw;

bool sdReadAll(fs::FS& fs, const char* path, std::string* out) {
  fs::File f = fs.open(path, FILE_READ);
  if (!f || f.isDirectory()) return false;
  out->clear();
  out->reserve(f.size());
  uint8_t buf[512];
  while (f.available()) {
    const size_t n = f.read(buf, sizeof buf);
    if (n == 0) break;
    out->append(reinterpret_cast<const char*>(buf), n);
  }
  f.close();
  return true;
}

bool sdWriteAtomic(fs::FS& fs, const std::string& path, const std::string& data) {
  const std::string tmp = path + ".tmp";
  {
    fs::File f = fs.open(tmp.c_str(), FILE_WRITE);
    if (!f) return false;
    const size_t n = f.write(reinterpret_cast<const uint8_t*>(data.data()), data.size());
    f.flush();
    f.close();
    if (n != data.size()) {
      fs.remove(tmp.c_str());
      return false;
    }
  }
  // FAT은 있는 파일 위로 이름을 바꿀 수 없어서, 옛 파일을 지운 뒤 바꾼다.
  // 그 사이에 전원이 끊기면 .tmp 가 남고, 읽을 때 .tmp 를 쓴다.
  if (fs.exists(path.c_str())) fs.remove(path.c_str());
  return fs.rename(tmp.c_str(), path.c_str());
}

namespace {

bool readWithTmp(fs::FS& fs, const std::string& path, std::string* out) {
  if (sdReadAll(fs, path.c_str(), out)) return true;
  return sdReadAll(fs, (path + ".tmp").c_str(), out);
}

std::string baseName(const char* p) {
  std::string s = p ? p : "";
  const size_t slash = s.find_last_of('/');
  return slash == std::string::npos ? s : s.substr(slash + 1);
}

}  // namespace

int SdStorage::saveVersion(const std::string& date, const std::string& text) {
  if (!fs_.exists("/manuscripts")) fs_.mkdir("/manuscripts");
  const std::string dir = "/manuscripts/" + date;
  if (!fs_.exists(dir.c_str())) fs_.mkdir(dir.c_str());
  std::vector<int> nums;
  fs::File d = fs_.open(dir.c_str());
  if (!d || !d.isDirectory()) return -1;
  for (fs::File f = d.openNextFile(); f; f = d.openNextFile()) {
    const int n = parseVersionFile(baseName(f.name()));
    if (n >= 0) nums.push_back(n);
  }
  const int n = nextVersion(nums);
  return sdWriteAtomic(fs_, dir + "/" + versionFileName(n), text) ? n : -1;
}

std::optional<std::string> SdStorage::loadLatest() {
  fs::File root = fs_.open("/manuscripts");
  if (!root || !root.isDirectory()) return std::nullopt;
  std::vector<VersionRef> all;
  for (fs::File d = root.openNextFile(); d; d = root.openNextFile()) {
    if (!d.isDirectory()) continue;
    const std::string date = baseName(d.name());
    if (!isDateDir(date)) continue;
    for (fs::File f = d.openNextFile(); f; f = d.openNextFile()) {
      const int n = parseVersionFile(baseName(f.name()));
      if (n >= 0) all.push_back({date, n});
    }
  }
  sortNewestFirst(all);
  std::string text;
  for (const auto& v : all) {
    const std::string path = "/manuscripts/" + v.date + "/" + versionFileName(v.n);
    if (sdReadAll(fs_, path.c_str(), &text)) return text;
  }
  return std::nullopt;
}

std::optional<std::string> SdStorage::loadState() {
  std::string s;
  if (!readWithTmp(fs_, "/state.json", &s)) return std::nullopt;
  return s;
}

void SdStorage::saveState(const std::string& json) { sdWriteAtomic(fs_, "/state.json", json); }

bool SdFileSource::open(fs::FS& fs, const char* path) {
  f_ = fs.open(path, FILE_READ);
  if (!f_ || f_.isDirectory()) return false;
  size_ = static_cast<uint32_t>(f_.size());
  return true;
}

bool SdFileSource::readAt(uint32_t off, uint8_t* dst, size_t n) {
  if (!f_ || !f_.seek(off)) return false;
  return f_.read(dst, n) == n;
}

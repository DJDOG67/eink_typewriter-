#include "platform/pc/config.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>

namespace fs = std::filesystem;

namespace eink::pc {

namespace {

std::map<std::string, std::string> parseKv(const std::string& text) {
  std::map<std::string, std::string> kv;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const size_t eq = line.find('=');
    if (line.empty() || line[0] == '#' || line[0] == ';' || eq == std::string::npos) continue;
    auto trim = [](std::string s) {
      const size_t a = s.find_first_not_of(" \t");
      const size_t b = s.find_last_not_of(" \t");
      return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
    };
    kv[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
  }
  return kv;
}

bool toInt(const std::string& s, int lo, int hi, int* out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (*end != '\0' || v < lo || v > hi) return false;
  *out = static_cast<int>(v);
  return true;
}

}  // namespace

std::string readFile(const std::string& utf8Path, bool* ok) {
  std::ifstream f(fs::u8path(utf8Path), std::ios::binary);
  if (ok) *ok = static_cast<bool>(f);
  if (!f) return {};
  return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

bool writeFile(const std::string& utf8Path, const std::string& data) {
  const fs::path p = fs::u8path(utf8Path);
  std::error_code ec;
  if (p.has_parent_path()) fs::create_directories(p.parent_path(), ec);
  // 임시 파일에 다 쓴 뒤 바꿔 넣어, 쓰다 끊겨도 원래 파일이 남게 한다
  fs::path tmp = p;
  tmp += ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << data;
    f.flush();
    if (!f) {
      f.close();
      fs::remove(tmp, ec);
      return false;
    }
  }
  fs::rename(tmp, p, ec);
  if (ec) {
    fs::remove(tmp, ec);
    return false;
  }
  return true;
}

PcConfig parseConfig(const std::string& text) {
  PcConfig c;
  const auto kv = parseKv(text);
  int v = 0;
  if (auto it = kv.find("dailyGoal"); it != kv.end() && toInt(it->second, 1, 999, &v)) c.dailyGoal = v;
  if (auto it = kv.find("partialRefreshMs"); it != kv.end() && toInt(it->second, 0, 5000, &v))
    c.partialRefreshMs = v;
  if (auto it = kv.find("scale"); it != kv.end()) {
    char* end = nullptr;
    const float s = std::strtof(it->second.c_str(), &end);
    if (!it->second.empty() && *end == '\0' && s >= 0.2f && s <= 2.0f) c.scale = s;
  }
  if (auto it = kv.find("deviceWindowDocked"); it != kv.end()) {
    if (it->second == "true" || it->second == "1") c.deviceWindowDocked = true;
    if (it->second == "false" || it->second == "0") c.deviceWindowDocked = false;
  }
  return c;
}

PcConfig loadConfig(const std::string& path) {
  bool ok = false;
  const std::string text = readFile(path, &ok);
  return ok ? parseConfig(text) : PcConfig{};
}

WindowPos loadWindowPos(const std::string& path) {
  WindowPos p;
  bool ok = false;
  const auto kv = parseKv(readFile(path, &ok));
  if (!ok) return p;
  int a = 0, b = 0;
  auto get = [&](const char* k, int* out) {
    auto it = kv.find(k);
    return it != kv.end() && toInt(it->second, -100000, 100000, out);
  };
  if (get("manuscriptX", &a) && get("manuscriptY", &b)) { p.hasManuscript = true; p.mx = a; p.my = b; }
  if (get("deviceX", &a) && get("deviceY", &b)) { p.hasDevice = true; p.dx = a; p.dy = b; }
  return p;
}

void saveWindowPos(const std::string& path, const WindowPos& p) {
  std::ostringstream o;
  if (p.hasManuscript) o << "manuscriptX=" << p.mx << "\nmanuscriptY=" << p.my << "\n";
  if (p.hasDevice) o << "deviceX=" << p.dx << "\ndeviceY=" << p.dy << "\n";
  writeFile(path, o.str());
}

}  // namespace eink::pc

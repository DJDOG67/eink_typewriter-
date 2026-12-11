#include "fw_config.hpp"

#include <cstdlib>
#include <map>
#include <sstream>

namespace eink::fw {

namespace {

std::string trim(const std::string& s) {
  const size_t a = s.find_first_not_of(" \t\r");
  const size_t b = s.find_last_not_of(" \t\r");
  return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

bool toInt(const std::string& s, long lo, long hi, int* out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (*end != '\0' || v < lo || v > hi) return false;
  *out = static_cast<int>(v);
  return true;
}

// {"key":value,...} 에서 한 값의 원문을 꺼낸다 (숫자 또는 "문자열").
bool jsonRaw(const std::string& j, const char* key, std::string* out) {
  const std::string needle = std::string("\"") + key + "\"";
  size_t k = j.find(needle);
  if (k == std::string::npos) return false;
  size_t i = j.find(':', k + needle.size());
  if (i == std::string::npos) return false;
  ++i;
  while (i < j.size() && j[i] == ' ') ++i;
  if (i >= j.size()) return false;
  if (j[i] == '"') {
    const size_t e = j.find('"', i + 1);
    if (e == std::string::npos) return false;
    *out = j.substr(i + 1, e - i - 1);
    return true;
  }
  size_t e = i;
  while (e < j.size() && (j[e] == '-' || (j[e] >= '0' && j[e] <= '9'))) ++e;
  if (e == i) return false;
  *out = j.substr(i, e - i);
  return true;
}

bool digits(const std::string& s, size_t pos, size_t n, int* out) {
  if (pos + n > s.size()) return false;
  int v = 0;
  for (size_t i = pos; i < pos + n; ++i) {
    if (s[i] < '0' || s[i] > '9') return false;
    v = v * 10 + (s[i] - '0');
  }
  *out = v;
  return true;
}

int daysIn(int y, int m) {
  static const int d[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) return 29;
  return d[m - 1];
}

}  // namespace

FwConfig parseFwConfig(const std::string& text) {
  FwConfig c;
  std::istringstream in(text);
  std::string line;
  std::map<std::string, std::string> kv;
  while (std::getline(in, line)) {
    line = trim(line);
    const size_t eq = line.find('=');
    if (line.empty() || line[0] == '#' || line[0] == ';' || eq == std::string::npos) continue;
    kv[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
  }
  auto get = [&](const char* k, long lo, long hi, int* field) {
    auto it = kv.find(k);
    if (it != kv.end()) toInt(it->second, lo, hi, field);
  };
  get("dailyGoal", 1, 999, &c.dailyGoal);
  get("vcom", -5000, -200, &c.vcom);
  get("tickMs", 0, 100, &c.tickMs);
  get("dingMs", 1, 200, &c.dingMs);
  get("dingGapMs", 0, 2000, &c.dingGapMs);
  get("counterPulseMs", 1, 200, &c.counterPulseMs);
  get("counterRestMs", 0, 1000, &c.counterRestMs);
  get("solenoidGapMs", 0, 1000, &c.solenoidGapMs);
  get("grayRedrawIdleMs", 0, 60000, &c.grayRedrawIdleMs);
  get("reversePixels", 0, 1, &c.reversePixels);
  return c;
}

HwState parseHwState(const std::string& json) {
  HwState s;
  std::string v;
  int n = 0;
  if (jsonRaw(json, "sentTrip", &v) && toInt(v, 0, 99999, &n)) s.sentTrip = n;
  if (jsonRaw(json, "sentOdo", &v) && toInt(v, 0, 99999, &n)) s.sentOdo = n;
  if (jsonRaw(json, "lastDate", &v) && v.size() == 10) s.lastDate = v;
  return s;
}

std::string toJson(const HwState& s) {
  return "{\"sentTrip\":" + std::to_string(s.sentTrip) + ",\"sentOdo\":" + std::to_string(s.sentOdo) +
         ",\"lastDate\":\"" + s.lastDate + "\"}";
}

bool parseDateCommand(const std::string& raw, DateTime* out) {
  const std::string line = trim(raw);
  // "date YYYY-MM-DD HH:MM"
  if (line.size() != 21 || line.compare(0, 5, "date ") != 0) return false;
  DateTime d;
  if (!digits(line, 5, 4, &d.y) || line[9] != '-' || !digits(line, 10, 2, &d.mo) || line[12] != '-' ||
      !digits(line, 13, 2, &d.d) || line[15] != ' ' || !digits(line, 16, 2, &d.h) || line[18] != ':' ||
      !digits(line, 19, 2, &d.mi))
    return false;
  if (d.y < 2024 || d.y > 2099 || d.mo < 1 || d.mo > 12 || d.d < 1 || d.d > daysIn(d.y, d.mo) || d.h > 23 ||
      d.mi > 59)
    return false;
  *out = d;
  return true;
}

}  // namespace eink::fw

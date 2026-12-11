// 전자잉크 타자기 펌웨어 — ESP32-S3-DevKitC-1 N16R8
// 연결: docs/hardware/pinout.md
#include <Arduino.h>
#include <SD.h>
#include <SPI.h>
#include <Wire.h>

#include <atomic>
#include <memory>
#include <string>

#include "arduino_buses.hpp"
#include "core/device.hpp"
#include "counter_sync.hpp"
#include "day_rollover.hpp"
#include "eink_display.hpp"
#include "framebuffer.hpp"
#include "fw_config.hpp"
#include "glyph_font.hpp"
#include "it8951.hpp"
#include "key_matrix.hpp"
#include "mcp23017.hpp"
#include "panel_inputs.hpp"
#include "pins.hpp"
#include "refresh_policy.hpp"
#include "rtc_ds3231.hpp"
#include "sd_storage.hpp"
#include "storage_names.hpp"
#include "solenoid_queue.hpp"

using namespace eink;
using namespace eink::fw;

#ifdef EINK_WOKWI
// platformio.ini의 board_build.embed_files = data/sim_font.bin
extern const uint8_t sim_font_start[] asm("_binary_data_sim_font_bin_start");
extern const uint8_t sim_font_end[] asm("_binary_data_sim_font_bin_end");
#endif

namespace {

constexpr uint32_t kScanEveryMs = 5;
constexpr uint32_t kDayCheckEveryMs = 1000;
constexpr uint32_t kHwStateSaveEveryMs = 5000;
constexpr uint32_t kReinitEveryMs = 1000;

SPIClass spi(FSPI);
ArduinoSpiBus epdBus(spi, pins::kEpdCs, pins::kEpdHrdy, pins::kEpdRst);
ArduinoI2cBus i2c(Wire);
It8951 epd(epdBus);
Mcp23017Matrix matrixChips(i2c);
KeyMatrix keys;
PanelInputs panel;
DayRollover rollover;

FwConfig cfg;
HwState hw;
bool sdOk = false;
bool keyboardOk = false;
bool hwDirty = false;

// DS3231 날짜. 모르면 "" (날짜 리셋 판단용)
std::string rtcToday() {
  DateTime t;
  return rtcRead(i2c, &t) ? dateString(t) : std::string();
}

// core가 쓰는 시계. today()는 원고 폴더 이름에 쓰이므로 절대 비지 않는다:
// 시계가 날짜를 모르면 마지막으로 안 날짜, 그것도 없으면 0000-00-00.
class RtcClock : public hal::Clock {
 public:
  uint64_t nowMs() override { return millis(); }
  std::string today() override { return storageDate(rtcToday(), hw.lastDate); }
};

// SD가 없을 때 쓰는 저장소: 아무것도 남기지 않는다 (글쓰기는 계속된다)
class NullStorage : public hal::Storage {
 public:
  int saveVersion(const std::string&, const std::string&) override { return -1; }
  std::optional<std::string> loadLatest() override { return std::nullopt; }
  std::optional<std::string> loadState() override { return std::nullopt; }
  void saveState(const std::string&) override {}
};

std::unique_ptr<SolenoidQueue> solenoids;
std::unique_ptr<MechOutputs> mech;
std::unique_ptr<Framebuffer> fb;
std::unique_ptr<RefreshPolicy> policy;
std::unique_ptr<EinkDisplay> display;
std::unique_ptr<hal::Storage> storage;
std::unique_ptr<Device> dev;
RtcClock rtcClock;
GlyphFont font;
std::unique_ptr<ByteSource> fontSource;
DevInfo devInfo;

uint32_t lastDayCheck = 0, lastHwSave = 0, lastReinit = 0;
std::string serialLine;

void saveHwState() {
  if (sdOk) sdWriteAtomic(SD, "/hw_state.json", toJson(hw));
  hwDirty = false;
}

bool initPanel() {
  if (!epd.init(cfg.vcom, &devInfo)) return false;
  epd.setReversePacking(cfg.reversePixels != 0);
  display->setDevInfo(devInfo);
  epd.clearAll();
  display->setOnline(true);
  Serial.printf("[epd] %dx%d buf=0x%08lx vcom=%d\n", devInfo.width, devInfo.height,
                static_cast<unsigned long>(devInfo.imgBufAddr), cfg.vcom);
  return true;
}

void onSheet(bool in, uint32_t now) {
  if (in) {
    const bool ok = initPanel();
    lastReinit = now;
    Serial.printf("[sheet] inserted, panel %s\n", ok ? "ok" : "init failed");
    if (!dev->status().sheetIn) dev->toggleSheet();
  } else {
    display->setOnline(false);
    Serial.println("[sheet] removed");
    if (dev->status().sheetIn) dev->toggleSheet();
  }
}

void handleCommand(const std::string& line) {
  DateTime t;
  if (parseDateCommand(line, &t)) {
    if (rtcWrite(i2c, t)) Serial.printf("[rtc] set %s\n", dateString(t).c_str());
    else Serial.println("[rtc] write failed");
    return;
  }
  Serial.println("[cmd] unknown. use: #date YYYY-MM-DD HH:MM");
}

// 시리얼 입력. '#'으로 시작하는 줄은 명령(#date ...).
// Wokwi에서는 그 밖의 글자가 키 입력이 된다: Enter=레버, Backspace, `=한/영
void pollSerial() {
  while (Serial.available()) {
    const int c = Serial.read();
    if (c < 0) break;
    if (!serialLine.empty() || c == '#') {
      if (c == '\r' || c == '\n') {
        handleCommand(serialLine.substr(1));
        serialLine.clear();
      } else if (serialLine.size() < 64) {
        serialLine.push_back(static_cast<char>(c));
      }
      continue;
    }
#ifdef EINK_WOKWI
    if (c == '\r' || c == '\n') {
      dev->leverDown();
      dev->leverUp();
    } else if (c == 0x08 || c == 0x7F) {
      dev->backspace();
    } else if (c == '`') {
      dev->toggleLanguage();
    } else if (c >= 0x20 && c < 0x7F) {
      dev->key(static_cast<char>(c));
    }
#endif
  }
}

// ---------------------------------------------------------------- 입력·코일 작업 (코어 0)
// 화면 전송(전체 갱신은 1~2초)이 주 루프를 붙잡아도 키를 놓치지 않고,
// 솔레노이드가 정해진 시간보다 오래 켜져 있지 않도록 따로 돈다.

struct InputEvent {
  enum Type : uint8_t { Key, Lever, Cover, ModeChange, Sheet } type;
  KeyEvent key{KeyEvent::Char, 0, true};
  bool on = false;
  Mode mode = Mode::Draft;
};

QueueHandle_t inputQueue = nullptr;
std::atomic<bool> probeRequested{false};
std::atomic<int> probeAnswer{-1};  // -1 없음, 0 실패, 1 성공

void post(const InputEvent& e) { xQueueSend(inputQueue, &e, 0); }

void writeCoils(uint8_t m) {
  // 끄는 것을 먼저 해서 두 코일이 겹치는 순간이 없게
  if (!(m & 1)) digitalWrite(pins::kBell, LOW);
  if (!(m & 2)) digitalWrite(pins::kTrip, LOW);
  if (!(m & 4)) digitalWrite(pins::kOdo, LOW);
  if (m & 1) digitalWrite(pins::kBell, HIGH);
  if (m & 2) digitalWrite(pins::kTrip, HIGH);
  if (m & 4) digitalWrite(pins::kOdo, HIGH);
}

void inputTask(void*) {
  uint32_t lastScan = 0;
  for (;;) {
    const uint32_t now = millis();
    writeCoils(solenoids->tick(now));

    if (now - lastScan >= kScanEveryMs) {
      lastScan = now;
      if (keyboardOk) {
        uint16_t rows[kMatrixRows];
        if (matrixChips.scan(rows))
          for (const KeyEvent& k : keys.feed(rows, now)) {
            InputEvent e{InputEvent::Key};
            e.key = k;
            post(e);
          }
      }
      const int answer = probeAnswer.exchange(-1);
      if (answer >= 0) panel.probeResult(answer == 1, now);

      RawInputs raw;
      raw.leverLow = digitalRead(pins::kLever) == LOW;
      raw.selA_low = digitalRead(pins::kSelA) == LOW;
      raw.selB_low = digitalRead(pins::kSelB) == LOW;
      raw.coverLow = digitalRead(pins::kCover) == LOW;
      raw.hrdy = digitalRead(pins::kEpdHrdy) == HIGH;
      const PanelInputs::Changes c = panel.feed(raw, now);
      if (c.probeNeeded) probeRequested = true;
      if (c.mode) {
        InputEvent e{InputEvent::ModeChange};
        e.mode = *c.mode;
        post(e);
      }
      if (c.cover) {
        InputEvent e{InputEvent::Cover};
        e.on = *c.cover;
        post(e);
      }
      if (c.lever) {
        InputEvent e{InputEvent::Lever};
        e.on = *c.lever;
        post(e);
      }
      if (c.sheet) {
        InputEvent e{InputEvent::Sheet};
        e.on = *c.sheet;
        post(e);
      }
    }
    vTaskDelay(1);
  }
}

// ---------------------------------------------------------------- 주 루프에서 처리

void applyEvent(const InputEvent& e, uint32_t now) {
  switch (e.type) {
    case InputEvent::Key:
      switch (e.key.kind) {
        case KeyEvent::Char: dev->key(e.key.ch); break;
        case KeyEvent::Backspace: dev->backspace(); break;
        case KeyEvent::Left: dev->left(); break;
        case KeyEvent::Right: dev->right(); break;
        case KeyEvent::Language: dev->toggleLanguage(); break;
        case KeyEvent::Enter: e.key.down ? dev->leverDown() : dev->leverUp(); break;
      }
      break;
    case InputEvent::Lever: e.on ? dev->leverDown() : dev->leverUp(); break;
    case InputEvent::Cover:
      if (dev->status().bellCovered != e.on) dev->toggleBellCover();
      break;
    case InputEvent::ModeChange: dev->setMode(e.mode); break;
    case InputEvent::Sheet: onSheet(e.on, now); break;
  }
}

void pollInputs(uint32_t now) {
  InputEvent e;
  while (xQueueReceive(inputQueue, &e, 0) == pdTRUE) applyEvent(e, now);
  // 입력 작업이 꽂힘 확인을 부탁했으면 (SPI는 주 루프만 쓴다)
  if (probeRequested.exchange(false)) {
    DevInfo info;
    const bool ok = epd.probe(&info) && info.width == kScreenW && info.height == kScreenH;
    probeAnswer = ok ? 1 : 0;
  }
  // 꽂혀 있는데 화면 초기화가 실패했으면 1초마다 다시
  if (dev->status().sheetIn && !display->online() && now - lastReinit >= kReinitEveryMs) {
    lastReinit = now;
    if (initPanel()) display->redrawAll();
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(50);
  Serial.println("\n[boot] e-ink typewriter");

  for (int p : {pins::kBell, pins::kTrip, pins::kOdo}) {
    pinMode(p, OUTPUT);
    digitalWrite(p, LOW);
  }
  for (int p : {pins::kLever, pins::kSelA, pins::kSelB, pins::kCover}) pinMode(p, INPUT_PULLUP);
  pinMode(pins::kEpdHrdy, INPUT);  // 바깥 10kΩ 풀다운
  pinMode(pins::kEpdCs, OUTPUT);
  digitalWrite(pins::kEpdCs, HIGH);
  pinMode(pins::kEpdRst, OUTPUT);
  digitalWrite(pins::kEpdRst, HIGH);
  pinMode(pins::kSdCs, OUTPUT);
  digitalWrite(pins::kSdCs, HIGH);

  spi.begin(pins::kSck, pins::kMiso, pins::kMosi);
  Wire.begin(pins::kSda, pins::kScl, 400000);

  sdOk = SD.begin(pins::kSdCs, spi, 20000000);
  Serial.printf("[sd] %s\n", sdOk ? "ok" : "not found");
  std::string text;
  if (sdOk && sdReadAll(SD, "/config.ini", &text)) cfg = parseFwConfig(text);
  if (sdOk && (sdReadAll(SD, "/hw_state.json", &text) || sdReadAll(SD, "/hw_state.json.tmp", &text)))
    hw = parseHwState(text);

  // 글꼴
#ifdef EINK_WOKWI
  fontSource.reset(new MemorySource(sim_font_start, static_cast<size_t>(sim_font_end - sim_font_start)));
#else
  if (sdOk) {
    auto* src = new SdFileSource();
    if (src->open(SD, "/font.bin")) fontSource.reset(src);
    else delete src;
  }
#endif
  if (!fontSource || !font.open(*fontSource)) Serial.println("[font] font.bin missing — text will not show");

  // 프레임 버퍼 (PSRAM)
  uint8_t* mem = static_cast<uint8_t*>(ps_malloc(Framebuffer::kBytes));
  if (!mem) mem = static_cast<uint8_t*>(malloc(Framebuffer::kBytes));
  if (!mem) {
    Serial.println("[boot] no memory for framebuffer");
    for (;;) delay(1000);
  }
  fb.reset(new Framebuffer(mem));
  fb->clear(kGrayBg);

  keyboardOk = matrixChips.begin();
  Serial.printf("[keys] %s\n", keyboardOk ? "ok" : "MCP23017 not found");

  solenoids.reset(new SolenoidQueue(cfg.solenoidGapMs));
  mech.reset(new MechOutputs(*solenoids, cfg, hw));
  policy.reset(new RefreshPolicy(cfg.grayRedrawIdleMs));
  display.reset(new EinkDisplay(epd, *fb, font, *policy));
  display->setStorageWarning(!sdOk);
  if (sdOk) storage.reset(new SdStorage(SD));
  else storage.reset(new NullStorage());

  Config dc;
  dc.dailyGoal = cfg.dailyGoal;
  dev.reset(new Device(*display, *mech, *mech, *storage, rtcClock, dc));
  dev->start();

  const std::string today = rtcToday();
  Serial.printf("[rtc] today=%s\n", today.empty() ? "(unknown — send #date YYYY-MM-DD HH:MM)" : today.c_str());
  if (rollover.check(today, hw)) dev->resetTrip();
  hwDirty = true;
  Serial.printf("[boot] trip=%d odo=%d\n", dev->trip(), dev->odo());

  inputQueue = xQueueCreate(64, sizeof(InputEvent));
  xTaskCreatePinnedToCore(inputTask, "inputs", 6144, nullptr, 3, nullptr, 0);
}

void loop() {
  const uint32_t now = millis();
  pollSerial();
  pollInputs(now);
  dev->tick();
  display->tick(now);

  if (now - lastDayCheck >= kDayCheckEveryMs) {
    lastDayCheck = now;
    const std::string before = hw.lastDate;
    if (rollover.check(rtcToday(), hw)) dev->resetTrip();
    if (hw.lastDate != before) hwDirty = true;
  }

  if (mech->stateDirty()) hwDirty = true;
  if (hwDirty && now - lastHwSave >= kHwStateSaveEveryMs) {
    lastHwSave = now;
    saveHwState();
  }
  delay(2);
}

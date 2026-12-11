# 전자잉크 타자기 ESP32-S3 펌웨어 (v1) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 부품이 오기 전에 ESP32-S3 시제품 펌웨어, 배선 문서, Wokwi 시뮬레이션을 완성한다. `core/`는 그대로 쓴다.

**Architecture:** 펌웨어 로직은 Arduino를 모르는 순수 C++ 라이브러리 `firmware/lib/eink_fw/`에 둔다(키 매트릭스, 입력 판정, 솔레노이드 큐, 카운터 동기화, 렌더러, IT8951 프로토콜, 글자 그림 형식, 설정). 이 라이브러리는 PC에서 CMake로 테스트한다(`eink_fw_tests`, 가짜 SPI·I2C 버스). Arduino에 붙는 얇은 연결부만 `firmware/src/`에 두고, ESP32용 빌드는 GitHub Actions가 확인한다. Wokwi 가짜 칩(MCP23017, IT8951)은 여기서 clang으로 wasm을 만들어 저장소에 넣는다.

**Tech Stack:** C++17, PlatformIO + Arduino-ESP32 (espressif32 플랫폼), CMake + doctest(호스트 테스트), stb_truetype(fontgen), Wokwi 커스텀 칩 API(C → wasm32, clang 18 + lld + wasi-libc), GitHub Actions

**Spec:** `docs/superpowers/specs/2026-12-11-esp32-firmware-design.md`

## Global Constraints

- `core/`와 `hal/`은 수정하지 않는다. 고쳐야 하면 ledger에 Ruling을 남기고 PC 테스트까지 함께 고친다.
- `firmware/lib/eink_fw/`는 표준 C++17만 쓴다(Arduino.h, SPI.h, Wire.h, SD.h 금지). 하드웨어는 이 계획의 버스 인터페이스로만 만진다.
- 보드: ESP32-S3-DevKitC-1 N16R8 — `board = esp32-s3-devkitc-1`, `board_build.arduino.memory_type = qio_opi`, `board_upload.flash_size = 16MB`, `-DBOARD_HAS_PSRAM`, `-std=gnu++17`.
- 핀 (설계 6장 그대로): SCK 12, MOSI 11, MISO 13, 화면 CS 10, HRDY 9(풀다운), RST 8, SD CS 14, SDA 4, SCL 5, 레버 7, 셀렉터 A 1 / B 2, 벨 덮개 18, 솔레노이드 벨 15 / TRIP 16 / ODO 17. I2C 주소 MCP 열 0x20, 행 0x21, RTC 0x68.
- 원고지 기하(PC와 같음): 1872×1404, 칸 80px, 줄 간격 120px, 왼쪽 136px, 위 102px, 20×10. 글자 64px, 반 칸 글자 44px. 마침표·쉼표는 칸 왼쪽 아래.
- 회색(4비트, 0=검정 15=흰색): 배경 13, 격자 11, 글자 1.
- 설정 기본값: `dailyGoal=10`, `vcom=-1500`, `tickMs=6`, `dingMs=25`, `dingGapMs=180`, `counterPulseMs=30`, `counterRestMs=70`, `solenoidGapMs=40`, `grayRedrawIdleMs=2000`.
- 키 스캔 5ms, 2회 연속 같으면 확정. 반복은 Backspace·←·→만, 500ms 뒤 50ms 간격.
- 꽂힘 확인 200ms마다, 빠짐 판정 HRDY LOW 1초.
- SD 파일: `/manuscripts/YYYY-MM-DD/초고-NN.txt`, `/state.json`(core가 씀), `/hw_state.json`(펌웨어: 기계 카운터에 보낸 칸 수, 마지막 날짜), `/config.ini`, `/font.bin`.

## Review Focus

1. 솔레노이드 두 개가 동시에 켜지는 순간이 있으면 안 된다(전류 1.1A씩) → Task 6 `never_two_solenoids_at_once`
2. 기계 카운터가 이미 보낸 칸 수보다 값이 작아지면(손 리셋·날짜 리셋) 펄스를 보내지 않고 기준만 맞춘다. 켤 때 ODO 차이가 커도 한 번에 20칸 넘게 누르지 않는다 → Task 6 `trip_decrease_sends_no_pulse`, `boot_catchup_capped`
3. 화면 판을 빼는 중 SPI 응답이 끊기면 드라이버가 멈추지 않고(HRDY 대기에 시간 제한) 빠짐으로 판정한다 → Task 4 `hrdy_timeout_returns_false`, Task 5 `sheet_removed_after_hrdy_low_1s`
4. 날짜가 바뀌면 TRIP이 0이 되고 ODO는 그대로다. 시계가 없거나 날짜가 이상하면(2000년 등) 리셋하지 않는다 → Task 7 `date_change_resets_trip_once`, `invalid_date_never_resets`
5. 한 글자 칠 때는 그 칸만 DU로 갱신하고 화면 전체를 다시 보내지 않는다 → Task 3 `typing_updates_one_cell_du`

---

## File Structure

```
.github/workflows/firmware.yml        push마다: 호스트 테스트 + pio run -e esp32s3 -e wokwi + fontgen 빌드
CMakeLists.txt                        (수정) eink_fw 라이브러리, eink_fw_tests, fontgen 추가
firmware/platformio.ini               env esp32s3, env wokwi(-DEINK_WOKWI)
firmware/lib/eink_fw/                 순수 C++ (호스트 테스트 대상)
  buses.hpp                           SpiBus, I2cBus, Gpio 인터페이스
  fw_config.hpp/.cpp                  config.ini, hw_state.json, 시리얼 date 명령
  glyph_font.hpp/.cpp                 font.bin 형식 (쓰기·읽기), GlyphSource
  framebuffer.hpp/.cpp                4비트 프레임 버퍼, 원고지 그리기
  refresh_policy.hpp/.cpp             바뀐 칸 → DU / 줄 GC16 / 전체 GC16 결정
  it8951.hpp/.cpp                     IT8951 명령 (SpiBus 위)
  key_matrix.hpp/.cpp                 5×14 스캔 결과 → 디바운스 → 키 이벤트, 키맵
  mcp23017.hpp/.cpp                   MCP23017 레지스터 설정·읽기 (I2cBus 위)
  panel_inputs.hpp/.cpp               레버·셀렉터·벨 덮개 디바운스, 꽂힘 상태 기계
  solenoid_queue.hpp/.cpp             펄스 큐 (한 번에 하나)
  counter_sync.hpp/.cpp               hal::CounterMech, hal::Bell 구현 (큐에 펄스 넣기)
  day_rollover.hpp/.cpp               날짜 바뀜 → resetTrip
  eink_display.hpp/.cpp               hal::Display 구현 (framebuffer + policy + it8951)
firmware/src/                         Arduino 연결부 (CI에서만 빌드)
  main.cpp, arduino_buses.*, sd_storage.*, rtc_clock.*, serial_keys.* (wokwi 전용)
firmware/data/sim_font.bin            Wokwi용 작은 글꼴 (KS X 1001 2350자 + ASCII, 1비트)
firmware/wokwi/                       diagram.json, wokwi.toml, chips/*.chip.c|json|wasm, Makefile
firmware/test/                        (없음 — 호스트 테스트는 tests/fw_*.cpp)
tests/fw_*.cpp, tests/fake_buses.hpp  호스트 테스트
tools/fontgen/fontgen.cpp, tools/fontgen/ks2350.txt
docs/hardware/pinout.md, docs/hardware/wiring.svg
README.md                             (수정) 펌웨어 빌드·업로드·SD 준비·Wokwi 실행
```

---

### Task 1: 뼈대 — 버스 인터페이스, 설정, CI

**Files:** Create `firmware/platformio.ini`, `firmware/src/main.cpp`(빈 setup/loop + core 링크 확인), `firmware/lib/eink_fw/buses.hpp`, `fw_config.*`, `tests/fw_config_test.cpp`, `.github/workflows/firmware.yml`. Modify `CMakeLists.txt`.

**Interfaces — Produces:**
- `struct eink::fw::SpiBus { virtual void select(bool)=0; virtual uint16_t transfer16(uint16_t)=0; virtual bool waitReady(uint32_t timeoutMs)=0; virtual bool ready()=0; virtual void reset()=0; }` (ready = HRDY HIGH)
- `struct I2cBus { virtual bool write(uint8_t addr, const uint8_t* d, size_t n)=0; virtual bool read(uint8_t addr, uint8_t reg, uint8_t* out, size_t n)=0; }`
- `struct FwConfig { int dailyGoal=10, vcom=-1500, tickMs=6, dingMs=25, dingGapMs=180, counterPulseMs=30, counterRestMs=70, solenoidGapMs=40, grayRedrawIdleMs=2000; }`, `FwConfig parseFwConfig(const std::string&)` — 범위 밖·깨진 값은 그 항목만 기본값.
- `struct HwState { int sentTrip=0, sentOdo=0; std::string lastDate; }`, `HwState parseHwState(const std::string&)`, `std::string toJson(const HwState&)`
- `bool parseDateCommand(const std::string& line, DateTime* out)` — `date 2026-12-11 17:30` 형식, `struct DateTime{int y,mo,d,h,mi;}`; 유효 범위(2024~2099, 실제 날짜) 밖은 false.

- [ ] Step 1 테스트: `config_defaults_on_garbage` (`"vcom=abc\ntickMs=999999"` → 기본값), `config_reads_values` (`"dailyGoal=12\nvcom=-1530"`), `hwstate_roundtrip`, `hwstate_broken_is_zero`, `date_command_ok` (`date 2026-12-11 17:30` → 2026,12,11,17,30), `date_command_rejects` (`date 2026-02-30 10:00`, `date 2019-01-01 00:00`, `dat 2026...`)
- [ ] Step 2 실패 확인 — `cmake --build build && ./build/eink_fw_tests` Expected: FAIL
- [ ] Step 3 구현. CMake: `firmware/lib/eink_fw/*.cpp` → 정적 라이브러리 `eink_fw`(eink_core 링크), `tests/fw_*.cpp` → `eink_fw_tests`(+ doctest main은 `tests/fw_main.cpp`). 기존 `eink_tests` glob은 `tests/test_*.cpp`로 좁힌다.
- [ ] Step 4 platformio.ini: 두 env, `src_dir = src`, `lib_dir = lib`, `build_flags = -I.. -std=gnu++17 ...`, `build_unflags = -std=gnu++11`, `build_src_filter = +<*> +<../../core/*.cpp>`. CI: ubuntu, `pip install platformio`, `cmake` 호스트 테스트 실행, `pio run -d firmware -e esp32s3 -e wokwi`.
- [ ] Step 5 통과 확인 — 호스트 테스트 PASS. 푸시 후 `gh api repos/DJDOG67/eink_typewriter-/actions/runs?per_page=1` 의 conclusion이 `success`. 실패 시 `.../check-runs/{id}/annotations`로 오류를 읽는다.
- [ ] Step 6 Commit `feat(fw): skeleton, buses, config, CI`

### Task 2: 글자 그림 형식 + fontgen + Wokwi용 작은 글꼴

**Files:** Create `glyph_font.*`, `tools/fontgen/fontgen.cpp`, `tools/fontgen/ks2350.txt`(python으로 EUC-KR 인코딩 가능한 한글 음절 2350자 생성), `firmware/data/sim_font.bin`, `tests/fw_glyph_test.cpp`.

**Interfaces — Produces:**
- 파일 형식 `font.bin`: 머리 `"EKF1"`, u8 bpp(1|4), u16 크기 수(2: 64, 44), u32 글자 수; 그다음 코드포인트 오름차순 색인 `{u32 cp; u32 offset[2]}`; 그다음 글리프 `{i8 xoff, i8 yoff(기준선 기준), u8 w, u8 h, u8 advance, 픽셀(행 단위, bpp로 묶음)}`. 모두 little-endian.
- `struct GlyphView { int xoff, yoff, w, h, advance, bpp; const uint8_t* px; }`
- `struct ByteSource { virtual bool readAt(uint32_t off, uint8_t* dst, size_t n)=0; virtual uint32_t size()=0; }`
- `class GlyphFont { bool open(ByteSource&); bool glyph(char32_t cp, int sizeIndex, GlyphView* out); }` — 이분 탐색, 최근 200개 LRU 캐시(PSRAM은 연결부가 할당자로 넘김; 테스트에선 일반 메모리), 없는 글자는 false.
- `std::vector<uint8_t> buildFont(fontData, cps, bpp)` — fontgen과 테스트가 함께 씀(stb_truetype은 fontgen과 테스트에서만 include, eink_fw에는 넣지 않는다 → `tools/fontgen/font_builder.*`에 둔다).
- fontgen CLI: `fontgen <otf> <out.bin> [--bpp 1|4] [--set full|ks2350]`. full = 한글 11172 + U+0020~007E + 원고지 문장부호 목록(core/wongoji.cpp의 집합).

- [ ] Step 1 테스트: `font_roundtrip` (가·A·. 세 글자로 빌드 → open → 가의 w,h>0, 4bpp 픽셀에 0이 아닌 값), `missing_glyph_false` (U+4E00), `bpp1_packs_bits`, `rejects_bad_magic`
- [ ] Step 2 실패 확인 → Step 3 구현 → Step 4 통과 확인 (`./build/eink_fw_tests`)
- [ ] Step 5 `./build/fontgen fonts/SourceHanSerifKR-Regular.otf firmware/data/sim_font.bin --bpp 1 --set ks2350` → 크기 2MB 이하 확인. 4bpp full을 한 번 만들어 크기(약 25MB 이하)만 확인하고 커밋하지 않는다.
- [ ] Step 6 Commit `feat(fw): glyph font format and fontgen`

### Task 3: 프레임 버퍼 + 원고지 그리기 + 갱신 정책

**Files:** Create `framebuffer.*`, `refresh_policy.*`, `tests/fw_render_test.cpp`.

**Interfaces — Produces:**
- `class Framebuffer { Framebuffer(uint8_t* mem /*1872*1404/2*/); void clear(uint8_t gray); void fillRect(x,y,w,h,gray); void blit(const GlyphView&, int penX, int baseline, uint8_t ink); uint8_t at(int x,int y) const; const uint8_t* rowPtr(int y) const; }` — 4bpp, 한 바이트에 왼쪽 픽셀이 아래 4비트(IT8951 4bpp 순서).
- `struct Rect { int x,y,w,h; }`, `Rect cellRect(int row,int col)`(칸 + 커서 줄 포함 높이 92), `Rect rowRect(int row)`
- `void drawPage(Framebuffer&, GlyphFont&, const Page&, CellPos cursor, bool showCursor)` / `void drawCell(Framebuffer&, GlyphFont&, const Page&, int row, int col, CellPos cursor, bool showCursor)` — PC `sdl_display.cpp`와 같은 배치 규칙.
- `enum class Wave { DU, GC16 };` `struct RefreshOp { Rect area; Wave wave; bool full; }`
- `class RefreshPolicy { std::vector<RefreshOp> onShow(const Page& prev, const Page& next, CellPos prevCur, CellPos cur, bool pageChanged, uint32_t nowMs); std::vector<RefreshOp> onTick(uint32_t nowMs); }` — 페이지가 바뀌면 `{전체, GC16, full=true}` 하나. 아니면 내용이나 커서가 바뀐 칸마다 `{cellRect, DU}`(같은 줄의 인접 칸은 하나로 합침). 커서 줄이 바뀌면 이전 줄 `{rowRect, GC16}` 추가. 마지막 DU 뒤 `grayRedrawIdleMs` 동안 입력이 없으면 onTick이 DU가 있었던 줄마다 `{rowRect, GC16}`을 한 번 낸다.

- [ ] Step 1 테스트: `blank_page_draws_grid` (격자 픽셀 gray 11, 첫 칸 안쪽 13), `glyph_drawn_in_cell` (가가 있는 칸 안에 gray ≤3 픽셀 존재), `period_lower_left`, `typing_updates_one_cell_du` (한 칸 바뀜 → op 1개, DU, area == cellRect(0,1)), `cursor_move_marks_two_cells`, `row_change_adds_gc16_of_old_row`, `idle_restores_gray_once` (onTick 2000ms 전 빈 목록, 뒤 GC16 1개, 다시 부르면 빈 목록), `page_change_full_gc16`
- [ ] Step 2 실패 확인 → Step 3 구현 → Step 4 통과 확인
- [ ] Step 5 Commit `feat(fw): framebuffer, manuscript rendering, refresh policy`

### Task 4: IT8951 드라이버

**Files:** Create `it8951.*`, `tests/fake_buses.hpp`(가짜 IT8951 모델 포함), `tests/fw_it8951_test.cpp`.

**Interfaces — Produces:**
- `struct DevInfo { int width=0, height=0; uint32_t imgBufAddr=0; }`
- `class It8951 { explicit It8951(SpiBus&); bool init(int vcomMv, DevInfo* out); bool probe(DevInfo* out); bool loadArea(uint32_t imgBufAddr, const Framebuffer&, Rect); bool display(Rect, Wave); bool sleep(); }`
- 프로토콜(IT8951 I80/SPI 가이드, Waveshare 예제와 같음): 명령 프리앰블 0x6000, 쓰기 0x0000, 읽기 0x1000(더미 1워드 후 데이터). 명령: SYS_RUN 0x0001, SLEEP 0x0003, REG_WR 0x0011, GET_DEV_INFO 0x0302, LD_IMG_AREA 0x0021, LD_IMG_END 0x0022, DPY_AREA 0x0034, VCOM 0x0039. 레지스터 LISAR 0x0208(+2), I80CPCR 0x0004=1(팩 모드). 모드 번호: GC16=2, DU=1 (INIT=0 은 init 때 한 번 전체 지우기). 4bpp 픽셀 형식 값 2.
- 모든 워드 전송 앞에서 `waitReady(1000)`; false면 즉시 false 반환(멈추지 않음).
- x와 너비는 4픽셀 단위로 맞춘다(왼쪽은 내림, 오른쪽은 올림).

- [ ] Step 1 테스트(가짜 모델은 받은 워드열을 해석해 명령 기록·VCOM·영역·픽셀을 저장): `init_reads_devinfo_and_sets_vcom` (1872×1404, VCOM 1500 기록), `load_area_aligns_to_4px` (x=137,w=80 → x=136,w=84), `display_sends_mode` (DU→1, GC16→2), `hrdy_timeout_returns_false` (모델이 준비 안 됨 → init false, 호출이 끝남), `pixels_arrive_in_order` (작은 영역 픽셀 값이 프레임 버퍼와 같음)
- [ ] Step 2 실패 확인 → Step 3 구현 → Step 4 통과 확인
- [ ] Step 5 Commit `feat(fw): IT8951 SPI driver`

### Task 5: 키보드 + 패널 입력

**Files:** Create `mcp23017.*`, `key_matrix.*`, `panel_inputs.*`, `tests/fw_input_test.cpp`.

**Interfaces — Produces:**
- `class Mcp23017Matrix { Mcp23017Matrix(I2cBus&, uint8_t colAddr=0x20, uint8_t rowAddr=0x21); bool begin(); bool scan(uint16_t rowsOut[5]); }` — 열 칩: 14핀 입력+풀업(GPPU), 행 칩: 5핀 출력. 행 하나씩 LOW, 열 GPIO 읽기, 눌림 = 0 비트(반전해 1로 돌려줌).
- `enum class KeyId : uint8_t {...}` 60개, 설계 7장 표 순서. `KeyId keyAt(int row,int col)`(빈 자리 None).
- `struct KeyEvent { enum Kind { Char, Backspace, Left, Right, Language, Enter } kind; char ch; bool down; }`
- `class KeyMatrix { std::vector<KeyEvent> feed(const uint16_t rows[5], uint32_t nowMs); }` — 2회 연속 확정, Shift 반영해 PC `asciiFor`와 같은 ASCII, Enter는 down/up 둘 다(레버와 같게), 반복 규칙.
- `enum class Sel { Draft, Revise, Archive };` `struct RawInputs { bool leverLow, selA_low, selB_low, coverLow, hrdy; }`
- `class PanelInputs { struct Changes { std::optional<bool> lever, cover, sheet; std::optional<Mode> mode; bool probeNeeded; }; Changes feed(const RawInputs&, uint32_t nowMs); void probeResult(bool ok, uint32_t nowMs); bool sheetIn() const; }` — 레버·셀렉터·덮개 10ms 디바운스. 꽂힘: 빠진 상태에서 HRDY HIGH이고 마지막 확인 뒤 200ms 지났으면 probeNeeded; probeResult(true)면 sheet=true. 꽂힌 상태에서 HRDY LOW가 1000ms 이어지면 sheet=false. 처음 feed는 현재 상태를 모두 Changes로 낸다.

- [ ] Step 1 테스트: `mcp_begin_writes_iodir_and_pullups`, `scan_reports_pressed`, `debounce_needs_two_scans`, `shift_r_is_R`, `backspace_repeats_after_500ms`, `letter_does_not_repeat`, `enter_down_up`, `selector_decodes_three_modes`, `lever_debounced_10ms`, `sheet_inserted_after_probe`, `sheet_removed_after_hrdy_low_1s`, `short_hrdy_glitch_keeps_sheet`
- [ ] Step 2 실패 확인 → Step 3 구현 → Step 4 통과 확인
- [ ] Step 5 Commit `feat(fw): key matrix, MCP23017, panel inputs`

### Task 6: 솔레노이드 큐, 벨, 기계 카운터

**Files:** Create `solenoid_queue.*`, `counter_sync.*`, `tests/fw_solenoid_test.cpp`.

**Interfaces — Produces:**
- `enum class Coil : uint8_t { Bell, Trip, Odo };`
- `class SolenoidQueue { explicit SolenoidQueue(int gapMs); void push(Coil, int onMs, int restAfterMs); uint8_t tick(uint32_t nowMs); bool idle() const; }` — tick은 켤 코일 비트마스크(한 비트 이하)를 돌려준다.
- `class MechOutputs : public hal::Bell, public hal::CounterMech { MechOutputs(SolenoidQueue&, const FwConfig&, HwState&); void ring(BellTone, bool covered) override; void show(int trip, int odo) override; bool stateDirty(); }` — Tick: 덮개 닫힘이면 생략, 아니면 tickMs. Ding: dingMs. DingDing: dingMs, 쉼 dingGapMs, dingMs. show: trip > sentTrip이면 차이만큼 Trip 펄스(counterPulseMs, counterRestMs), trip < sentTrip이면 펄스 없이 sentTrip=trip. ODO도 같음. 한 번 show에서 코일당 최대 20 펄스, 넘는 것은 펄스 없이 기준만 맞춤. 바뀌면 stateDirty.

- [ ] Step 1 테스트: `never_two_solenoids_at_once` (Ding + show(1,1) 넣고 0~2000ms를 1ms씩 tick → 비트가 두 개인 순간 없음, 코일 사이 간격 ≥ gap), `ding_length`, `dingding_gap`, `tick_skipped_when_covered`, `trip_pulses_difference`, `trip_decrease_sends_no_pulse`, `boot_catchup_capped` (sentOdo 0, show(0,100) → Odo 펄스 20, sentOdo 100)
- [ ] Step 2 실패 확인 → Step 3 구현 → Step 4 통과 확인
- [ ] Step 5 Commit `feat(fw): solenoid queue, bell and mechanical counters`

### Task 7: 화면 HAL 구현 + 날짜 리셋

**Files:** Create `eink_display.*`, `day_rollover.*`, `tests/fw_display_test.cpp`, `tests/fw_day_test.cpp`.

**Interfaces — Consumes:** Task 2~4. **Produces:**
- `class EinkDisplay : public hal::Display { EinkDisplay(It8951&, Framebuffer&, GlyphFont&, RefreshPolicy&); void setDevInfo(const DevInfo&); void showPage(const hal::PageView&) override; void fullRefresh() override; void tick(uint32_t nowMs); bool online() const; void setOnline(bool); }` — showPage: 이전 페이지와 비교해 바뀐 칸만 drawCell 후 정책의 op마다 loadArea+display. fullRefresh가 불린 다음 showPage는 pageChanged. offline이면 프레임 버퍼만 갱신하고 SPI를 쓰지 않는다. SPI 호출이 false면 offline으로 바꾼다(빠짐은 PanelInputs가 판정).
- `class DayRollover { bool check(const std::string& today, HwState&); }` — today가 `YYYY-MM-DD` 형식이고 2024년 이상일 때만 판단. lastDate가 비었으면 기록만 하고 false. 다르면 lastDate 갱신 후 true(호출 측이 `Device::resetTrip`).

- [ ] Step 1 테스트: `show_sends_du_for_typed_cell` (가짜 모델에 DU 영역 1개), `full_refresh_then_show_is_gc16_full`, `offline_writes_no_spi`, `spi_failure_goes_offline`, `date_change_resets_trip_once`, `first_date_only_records`, `invalid_date_never_resets` (`"2000-01-01"`, `""`, `"garbage"`)
- [ ] Step 2 실패 확인 → Step 3 구현 → Step 4 통과 확인
- [ ] Step 5 Commit `feat(fw): e-ink display HAL and daily trip reset`

### Task 8: Arduino 연결부 + ESP32 빌드

**Files:** Create `firmware/src/main.cpp`, `arduino_buses.*`(SPIClass FSPI 20MHz 쓰기/10MHz 읽기, HRDY digitalRead, Wire 400kHz), `sd_storage.*`(hal::Storage, PC FileStorage와 같은 이름 규칙, `.tmp`→rename, 최신 읽기 실패 시 이전 버전), `rtc_clock.*`(hal::Clock, DS3231 레지스터 직접 읽기/쓰기, 실패 시 `today()`는 ""), `serial_keys.*`(EINK_WOKWI일 때만: 시리얼 바이트 → Device::key, `\b`=backspace, `\r`=레버 down+up, `` ` ``=한/영; 줄이 `date `로 시작하면 날짜 설정 — 날짜 명령은 실물에서도 켬).

- main 루프(5ms): 키 스캔 → KeyMatrix 이벤트 → Device; PanelInputs feed(probe면 It8951::probe → probeResult) → 변화가 있으면 Device(setMode, toggleSheet/toggleBellCover는 상태가 다를 때만, leverDown/Up); 꽂힐 때 It8951::init(vcom) + EinkDisplay online; Device::tick; EinkDisplay::tick; DayRollover(1초마다); SolenoidQueue::tick → GPIO 15/16/17; hw_state 저장(dirty일 때, 최대 5초에 한 번).
- 글꼴: 실물은 SD `/font.bin`(ByteSource = File), wokwi env는 `board_build.embed_files = data/sim_font.bin` 메모리 ByteSource. 둘 다 없으면 화면 구석 ✕만(설계 11장).
- 프레임 버퍼는 `ps_malloc`. SD 실패 시 오른쪽 아래 여백(1820,1360)에 작은 ✕.

- [ ] Step 1 호스트 테스트 전체 PASS 유지(이 Task는 Arduino 코드라 새 호스트 테스트 없음 — Ruling으로 기록)
- [ ] Step 2 푸시 → CI `pio run -e esp32s3 -e wokwi` success. 실패하면 annotations를 읽고 고친다.
- [ ] Step 3 Commit `feat(fw): Arduino glue for ESP32-S3`

### Task 9: Wokwi 가짜 칩 + 가상 회로

**Files:** Create `firmware/wokwi/chips/mcp23017.chip.c/.json`, `it8951.chip.c/.json`, `Makefile`(clang --target=wasm32-unknown-wasi, wasi-libc sysroot, `-nostartfiles -Wl,--no-entry -Wl,--export-dynamic`), 빌드된 `*.chip.wasm`, `diagram.json`, `wokwi.toml`.

- MCP23017 칩: I2C 장치, 레지스터 IODIRA/B 0x00/01, GPPUA/B 0x0C/0D, GPIOA/B 0x12/13, OLATA/B 0x14/15(BANK=0, 순차 주소 증가). 출력 핀은 pin_mode OUTPUT으로 값 쓰기, 입력 핀은 INPUT_PULLUP으로 읽기. 주소는 칩 속성 `address`(0x20/0x21).
- IT8951 칩: SPI 슬레이브 + HRDY/RST 핀, 제어 `inserted`(스위치, 0이면 HRDY LOW·SPI 무시). Task 4 가짜 모델과 같은 해석. 4bpp 영역을 내부 버퍼에 쓰고, DPY_AREA를 받으면 936×702 framebuffer에 0.5배 축소해 회색으로 그림(DU는 흑백 임계값 8).
- diagram: board-esp32-s3-devkitc-1(psram 8MB), wokwi-microsd(CS 14), wokwi-ds1307(SDA 4, SCL 5 — DS3231과 시간 레지스터 호환), 칩 0x20·0x21, 버튼 6개(r, k, s, Space, Backspace, 언어를 해당 행·열 사이에), 레버 버튼(7→GND), 슬라이드 스위치 2개(1, 2), 벨 덮개 슬라이드 스위치(18), LED 3개(15·16·17, 이름 벨/TRIP/ODO), 로직 분석기(15·16·17·9).
- wokwi.toml: `firmware = '../.pio/build/wokwi/firmware.bin'`, `elf = '../.pio/build/wokwi/firmware.elf'`, `[[chip]]` 두 개.

- [ ] Step 1 `make -C firmware/wokwi` → 두 wasm 생성, `wasm-objdump`나 `llvm-objdump`로 `chip_init` export 확인
- [ ] Step 2 diagram.json을 python으로 읽어 핀 이름이 설계 6장 표와 일치하는지 검사하는 스크립트 `firmware/wokwi/check_diagram.py`를 CI에서 실행
- [ ] Step 3 Commit `feat(fw): Wokwi custom chips and virtual circuit`

### Task 10: 하드웨어 문서 + README

**Files:** Create `docs/hardware/pinout.md`(설계 6장 표, 포고핀 1~8 순서, 키 매트릭스 행·열 ↔ MCP 핀, 솔레노이드 회로: 게이트 저항 100Ω + 풀다운 10kΩ + 플라이백 다이오드 방향, 5V 레일 1000µF), `docs/hardware/wiring.svg`(블록 배선도). Modify `README.md`: 펌웨어 빌드·업로드(VS Code + PlatformIO, `esp32s3` 환경), SD 준비(FAT32, `fontgen`으로 font.bin 만들기, config.ini 예시), 처음 날짜 맞추기, Wokwi 실행(확장 설치·라이선스·`wokwi` 환경 빌드·F1 Start Simulator·시리얼로 타자), 실물에서 맞출 값 목록.

- [ ] Step 1 `check_diagram.py`가 pinout.md 표와도 같은 핀을 쓰는지 확인(표를 읽어 비교)
- [ ] Step 2 wiring.svg를 PNG로 렌더해 눈으로 확인
- [ ] Step 3 Commit `docs: pinout, wiring and firmware README`

---

## 수동 확인 목록 (사용자, Wokwi)

- Wokwi 시작 → 가상 화면에 빈 원고지, 시리얼에 부팅 로그
- IT8951 칩 `inserted` 켜기 → 꽂힘, 시리얼로 `rkskek` → "가나다"
- 레버 버튼 한 번/빠르게 두 번/2초 → 새 문단/새 장(전체 갱신 + 벨 LED + TRIP·ODO LED 깜빡)/저장 후 꺼짐
- 셀렉터 스위치로 퇴고 → 시리얼 `\b`로 지워짐
- 벨 덮개 스위치 닫고 줄 바꿈 → 벨 LED가 Tick에 켜지지 않음
- SD에 `/manuscripts/날짜/초고-01.txt` 생김 (Wokwi SD 파일 보기)

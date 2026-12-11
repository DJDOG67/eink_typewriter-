# 전자잉크 타자기 PC 시뮬레이터 (v1) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Windows에서 원고지 화면, 2벌식 한글 입력, 매수·벨·카운터, 레버·셀렉터·화면 판을 흉내 내는 시뮬레이터를 만든다. 핵심 로직은 ESP32로 그대로 옮길 수 있게 한다.

**Architecture:** `core/`는 하드웨어를 모르는 순수 C++17 라이브러리이고 `hal/` 인터페이스만 호출한다. `platform/pc/`가 SDL2로 `hal/`을 구현한다(원고지 창 + 장치 창, 키보드, 소리, 파일). 테스트는 `core/`만 대상으로 하며 가짜 HAL을 쓴다.

**Tech Stack:** C++17, CMake 3.20+, SDL2 (FetchContent), stb_truetype (단일 헤더), doctest (FetchContent), 본명조 Source Han Serif KR (SIL OFL 1.1)

**Spec:** `docs/superpowers/specs/2026-12-11-pc-simulator-design.md`

## Global Constraints

- 언어 C++17. `core/`와 `hal/`은 표준 라이브러리 외 의존성 없음(SDL, 파일시스템 API, 스레드 금지). `core/`는 `<filesystem>`도 쓰지 않는다.
- 화면 1872×1404, 원고지 20칸 × 10줄 = 200자 1매
- 하루 목표 매수 기본값 10매, 부분 새로고침 지연 기본 120ms, 전체 새로고침 약 0.5초, 창 배율 기본 50%
- 레버: 두 번 판정 1.5초(1500ms), 길게 판정 2초(2000ms)
- 원고지 창 안에는 글과 연한 격자만. 장치 상태는 별도 장치 창에만.
- Alt 조합 키는 쓰지 않는다. F1~F7과 Ctrl+1~7 둘 다 지원.
- 저장: `manuscripts/YYYY-MM-DD/초고-NN.txt`, UTF-8, 덮어쓰기 금지. 문단은 줄바꿈, 장면 전환은 빈 줄 두 개. 상태는 `state.json`.
- 글꼴 파일과 OFL 라이선스 파일을 함께 배포한다.
- 색(설계 컬러 팔레트): 화면 배경 `#D6D6D2`, 격자선 `#BDBDB7`, 글자 `#1E1E1C`

## Review Focus

1. 조합 중인 글자가 있을 때 숫자·영문·문장부호를 치면 조합 중인 음절이 먼저 확정되고 그 뒤에 새 문자가 와야 한다 → Task 1 테스트 `composing_commits_before_non_jamo`
2. 퇴고 모드 백스페이스: 조합 중이면 자모 하나만, 아니면 확정된 글자 하나를 지운다 → Task 5 테스트 `revise_backspace_jamo_then_char`
3. 정확히 200칸을 채운 직후 문장부호가 오면 새 장이 생기지 않고 매수도 늘지 않는다 → Task 2 `punctuation_after_full_page_stays`, Task 3 `no_page_event_for_trailing_punctuation`
4. 조합 중에 화면 판을 빼면 조합 중인 음절이 확정되어 저장된다 → Task 6 `remove_sheet_commits_and_saves`
5. 첫 실행(state.json 없음, manuscripts 폴더 없음, 또는 state.json 깨짐)은 TRIP/ODO 0, 빈 원고로 시작한다 → Task 6 `first_run_starts_empty`, Task 7 수동 확인

---

## File Structure

```
CMakeLists.txt                 루트: core 라이브러리, tests, pc 실행 파일(옵션 EINK_BUILD_PC, 기본 ON)
core/utf.hpp/.cpp              UTF-8 ↔ UTF-32 변환
core/hangul.hpp/.cpp           2벌식 조합 오토마타
core/wongoji.hpp/.cpp          원고지 배치 규칙
core/tally.hpp/.cpp            매수·벨 위계·TRIP/ODO
core/lever.hpp/.cpp            레버 판별
core/manuscript.hpp/.cpp       원고(문단, 커서, 모드 규칙, 파일 형식)
core/device.hpp/.cpp           상태 기계, HAL 호출
hal/hal.hpp                    인터페이스 (Display, Bell, CounterMech, Storage, Clock)
platform/pc/main.cpp           SDL 루프, 키 매핑
platform/pc/sdl_display.*      원고지 창 렌더링, 새로고침 흉내
platform/pc/device_window.*    장치 창 렌더링
platform/pc/sdl_bell.*         톤 생성
platform/pc/file_storage.*     manuscripts/, state.json
platform/pc/config.*           config.ini 읽기
platform/pc/font.*             stb_truetype 래퍼, 글리프 캐시
third_party/stb_truetype.h
fonts/                          (빌드 시 내려받음) SourceHanSerifKR-Regular.otf, LICENSE.txt
tests/test_*.cpp               core 단위 테스트
README.md                      빌드·실행·키 배정
```

---

### Task 1: 빌드 뼈대 + UTF 변환 + 2벌식 조합

**Files:**
- Create: `CMakeLists.txt`, `core/utf.hpp`, `core/utf.cpp`, `core/hangul.hpp`, `core/hangul.cpp`, `tests/test_main.cpp`, `tests/test_utf.cpp`, `tests/test_hangul.cpp`, `.gitignore` (`build/`, `manuscripts/`, `state.json`, `fonts/*.otf`)

**Interfaces:**
- Produces:
  - `std::u32string eink::utf8ToU32(const std::string&)`, `std::string eink::u32ToUtf8(const std::u32string&)`
  - `class eink::Dubeolsik` with
    - `struct Output { std::u32string committed; char32_t composing; }` (`composing == 0` 이면 조합 중 없음)
    - `Output key(char ascii)` — QWERTY 물리 위치의 ASCII(Shift 반영: 'R','E','Q','T','W','O','P'는 쌍자음/ㅒ/ㅖ). 자모가 아닌 문자는 조합 중 음절을 확정한 뒤 그 문자를 `committed`에 붙인다.
    - `Output backspace()` — 조합 중이면 마지막 자모 하나 제거. 조합 중이 아니면 `committed`가 비고 `composing==0`인 Output을 돌려주고 `bool consumed()`가 false.
    - `bool lastBackspaceConsumed() const`
    - `Output flush()` — 조합 중 음절 확정
    - `bool composing() const`

- [ ] **Step 1: CMake 뼈대**
  루트 `CMakeLists.txt`: `project(eink_typewriter CXX)`, C++17, `add_library(eink_core core/*.cpp)`, doctest를 FetchContent(`https://github.com/doctest/doctest`, 태그 `v2.4.11`), `add_executable(eink_tests tests/*.cpp)` + `enable_testing()` + `add_test`. `option(EINK_BUILD_PC "Build SDL2 simulator" ON)` 자리만 만들고 이번 Task에서는 OFF로 빌드한다.

- [ ] **Step 2: 실패하는 테스트 작성** (`tests/test_utf.cpp`, `tests/test_hangul.cpp`)

```cpp
TEST_CASE("utf_roundtrip") { CHECK(u32ToUtf8(utf8ToU32("원고지 abc 2026")) == "원고지 abc 2026"); }

static std::u32string type(Dubeolsik& d, const char* keys) {
  std::u32string out; for (const char* p = keys; *p; ++p) out += d.key(*p).committed;
  out += d.flush().committed; return out;
}
TEST_CASE("basic_syllable")      { Dubeolsik d; CHECK(type(d, "rk") == U"가"); }
TEST_CASE("final_consonant")     { Dubeolsik d; CHECK(type(d, "rkr") == U"각"); }
TEST_CASE("final_moves_to_next"){ Dubeolsik d; CHECK(type(d, "rkrk") == U"가가"); }
TEST_CASE("double_final")        { Dubeolsik d; CHECK(type(d, "rkfr") == U"갉"); }
TEST_CASE("double_final_split")  { Dubeolsik d; CHECK(type(d, "rkfrk") == U"갈가"); }
TEST_CASE("compound_vowel")      { Dubeolsik d; CHECK(type(d, "dhk") == U"와"); }
TEST_CASE("shift_tense")         { Dubeolsik d; CHECK(type(d, "Rk") == U"까"); CHECK(type(d, "dO") == U"얘"); }
TEST_CASE("lone_jamo")           { Dubeolsik d; CHECK(type(d, "r") == U"ㄱ"); CHECK(type(d, "k") == U"ㅏ"); }
TEST_CASE("composing_commits_before_non_jamo") {
  Dubeolsik d; d.key('r'); auto o = d.key('k'); CHECK(o.composing == U'가');
  o = d.key('1'); CHECK(o.committed == U"가1"); CHECK(o.composing == 0);
}
TEST_CASE("backspace_removes_jamo") {
  Dubeolsik d; d.key('r'); d.key('k'); auto o = d.key('r'); CHECK(o.composing == U'각');
  o = d.backspace(); CHECK(o.composing == U'가'); CHECK(d.lastBackspaceConsumed());
  d.flush(); d.backspace(); CHECK_FALSE(d.lastBackspaceConsumed());
}
```

- [ ] **Step 3: 실패 확인**
  Run: `cmake -S . -B build -DEINK_BUILD_PC=OFF && cmake --build build && ctest --test-dir build --output-on-failure`
  Expected: 컴파일 실패 또는 테스트 FAIL

- [ ] **Step 4: 구현**
  `utf.cpp`는 표준 UTF-8 인코딩/디코딩. `hangul.cpp`는 초성(19)·중성(21)·종성(28) 인덱스와 겹받침(ㄳㄵㄶㄺㄻㄼㄽㄾㄿㅀㅄ)·겹모음(ㅘㅙㅚㅝㅞㅟㅢ) 결합표로 상태(빈/초성/초성+중성/초성+중성+종성) 오토마타를 구현한다. 음절 = `0xAC00 + (cho*21 + jung)*28 + jong`. 단독 자모는 호환 자모(U+3131~)로 낸다. 자판: `r ㄱ s ㄴ e ㄷ f ㄹ a ㅁ q ㅂ t ㅅ d ㅇ w ㅈ c ㅊ z ㅋ x ㅌ v ㅍ g ㅎ / k ㅏ o ㅐ i ㅑ j ㅓ p ㅔ u ㅕ h ㅗ y ㅛ n ㅜ b ㅠ m ㅡ l ㅣ / R ㄲ E ㄸ Q ㅃ T ㅆ W ㅉ O ㅒ P ㅖ`. 나머지 대문자는 소문자와 같은 자모.

- [ ] **Step 5: 통과 확인** — 같은 명령, Expected: 모든 테스트 PASS

- [ ] **Step 6: Commit** — `git add -A && git commit -m "feat(core): build skeleton, UTF conversion, Dubeolsik composer"`

---

### Task 2: 원고지 배치

**Files:**
- Create: `core/wongoji.hpp`, `core/wongoji.cpp`, `tests/test_wongoji.cpp`

**Interfaces:**
- Consumes: 없음 (Task 5의 `Manuscript::Paragraph`와 같은 모양의 입력을 받는다)
- Produces:
  - `constexpr int eink::kCols = 20, eink::kRows = 10;`
  - `struct eink::Cell { std::u32string text; int sourceIndex; }` — `sourceIndex`는 문단 내 첫 문자 오프셋, 빈 칸은 -1
  - `struct eink::Page { Cell cells[kRows][kCols]; }`
  - `struct eink::ParagraphIn { std::u32string text; bool sceneBefore; }`
  - `struct eink::CellPos { int page, row, col; }`
  - `struct eink::LayoutResult { std::vector<Page> pages; int totalRows; CellPos cursor; }`
  - `LayoutResult eink::layoutWongoji(const std::vector<ParagraphIn>& paras, int cursorPara, int cursorOffset)` — 커서는 (문단, 오프셋)을 칸 위치로 바꾼 값. `totalRows`는 사용된 줄 수 누계(페이지 넘김 포함, 빈 줄 포함).

- [ ] **Step 1: 실패하는 테스트**

```cpp
static std::u32string row(const Page& p, int r) { std::u32string s; for (int c=0;c<kCols;++c) s += p.cells[r][c].text.empty()? U"_" : p.cells[r][c].text; return s; }
TEST_CASE("paragraph_first_cell_empty") { auto L = layoutWongoji({{U"가나", false}},0,0); CHECK(row(L.pages[0],0).substr(0,3) == U"_가나"); }
TEST_CASE("space_takes_cell")          { auto L = layoutWongoji({{U"가 나", false}},0,0); CHECK(row(L.pages[0],0).substr(0,4) == U"_가_나"); }
TEST_CASE("space_at_line_start_dropped") {
  std::u32string t(19, U'가'); t += U" 나";              // 첫 칸 비움 + 19자 = 20칸 꽉 참, 다음 줄 첫 칸은 공백 → 생략
  auto L = layoutWongoji({{t,false}},0,0); CHECK(L.pages[0].cells[1][0].text == U"나");
}
TEST_CASE("punctuation_after_full_line_joins_last_cell") {
  std::u32string t(19, U'가'); t += U"."; auto L = layoutWongoji({{t,false}},0,0);
  CHECK(L.pages[0].cells[0][19].text == U"가."); CHECK(L.totalRows == 1);
}
TEST_CASE("digits_and_lowercase_two_per_cell") {
  auto L = layoutWongoji({{U"2026abc", false}},0,0);
  CHECK(L.pages[0].cells[0][1].text == U"20"); CHECK(L.pages[0].cells[0][2].text == U"26");
  CHECK(L.pages[0].cells[0][3].text == U"ab"); CHECK(L.pages[0].cells[0][4].text == U"c");
}
TEST_CASE("new_paragraph_new_row") { auto L = layoutWongoji({{U"가",false},{U"나",false}},1,1); CHECK(L.pages[0].cells[1][1].text == U"나"); CHECK(L.totalRows == 2); }
TEST_CASE("eleventh_row_new_page") { std::vector<ParagraphIn> v(11, {U"가", false}); auto L = layoutWongoji(v,10,1); CHECK(L.pages.size() == 2); }
TEST_CASE("scene_break_new_page")  { auto L = layoutWongoji({{U"가",false},{U"나",true}},1,1); CHECK(L.pages.size() == 2); CHECK(L.pages[1].cells[0][1].text == U"나"); }
TEST_CASE("punctuation_after_full_page_stays") {
  std::vector<ParagraphIn> v(9, {U"가", false}); std::u32string last(19, U'가'); last += U"."; v.push_back({last,false});
  auto L = layoutWongoji(v,9,20); CHECK(L.pages.size() == 1);
}
TEST_CASE("cursor_maps_to_cell") { auto L = layoutWongoji({{U"가나",false}},0,1); CHECK(L.cursor.row == 0); CHECK(L.cursor.col == 2); }
```

- [ ] **Step 2: 실패 확인** — `cmake --build build && ctest --test-dir build --output-on-failure`, Expected: FAIL
- [ ] **Step 3: 구현** `layoutWongoji`: 문단마다 새 줄, 첫 칸 비움. `sceneBefore`면 현재 페이지에 내용이 있을 때 새 페이지에서 시작. 문장부호 집합 `. , ? ! … · : ; ' " “ ” ‘ ’ 「 」`는 한 칸, 단 줄이 꽉 찬 상태에서 오면 마지막 칸에 붙인다. `[0-9a-z]`는 연속된 두 자를 한 칸에. 줄 첫 칸 공백 생략. 줄이 10을 넘으면 새 페이지.
- [ ] **Step 4: 통과 확인** — Expected: PASS
- [ ] **Step 5: Commit** — `git commit -am "feat(core): wongoji layout rules"`  (새 파일은 `git add` 먼저)

---

### Task 3: 매수·벨·TRIP/ODO

**Files:**
- Create: `core/tally.hpp`, `core/tally.cpp`, `tests/test_tally.cpp`

**Interfaces:**
- Produces:
  - `enum class eink::BellTone { Tick, Ding, DingDing };`
  - `class eink::Tally { public: Tally(int dailyGoal, int trip, int odo); std::vector<BellTone> update(int pageCount, int totalRows); int trip() const; int odo() const; void resetTrip(); void setBaseline(int pageCount, int totalRows); }`
  - 규칙: 최고 기록(high-water)보다 `totalRows`가 늘면 늘어난 줄마다 `Tick`. `pageCount`가 최고 기록보다 늘면 늘어난 장마다 trip++, odo++ 후 `trip == dailyGoal`이면 `DingDing`, 아니면 `Ding` (이때 같은 줄 증가에 대한 Tick은 내지 않는다). 줄·장이 줄어들어도(퇴고) 숫자는 내려가지 않는다. `setBaseline`은 기존 원고를 불러왔을 때 high-water를 맞춘다(소리 없음).

- [ ] **Step 1: 실패하는 테스트**

```cpp
TEST_CASE("tick_on_new_row")   { Tally t(10,0,0); t.setBaseline(1,1); auto e = t.update(1,2); CHECK(e == std::vector{BellTone::Tick}); }
TEST_CASE("ding_on_new_page")  { Tally t(10,0,0); t.setBaseline(1,10); auto e = t.update(2,11); CHECK(e == std::vector{BellTone::Ding}); CHECK(t.trip()==1); CHECK(t.odo()==1); }
TEST_CASE("dingding_on_goal")  { Tally t(2,1,5); t.setBaseline(2,20); auto e = t.update(3,21); CHECK(e == std::vector{BellTone::DingDing}); CHECK(t.trip()==2); CHECK(t.odo()==6); }
TEST_CASE("no_decrease")       { Tally t(10,0,0); t.setBaseline(1,5); t.update(1,3); CHECK(t.update(1,5).empty()); }
TEST_CASE("reset_trip_keeps_odo") { Tally t(10,3,7); t.resetTrip(); CHECK(t.trip()==0); CHECK(t.odo()==7); }
TEST_CASE("no_page_event_for_trailing_punctuation") { Tally t(10,0,0); t.setBaseline(1,10); CHECK(t.update(1,10).empty()); }
```

- [ ] **Step 2: 실패 확인** — Expected: FAIL
- [ ] **Step 3: 구현**
- [ ] **Step 4: 통과 확인** — Expected: PASS
- [ ] **Step 5: Commit** — `git commit -m "feat(core): page tally, bell tones, trip/odo"`

---

### Task 4: 레버 판별

**Files:**
- Create: `core/lever.hpp`, `core/lever.cpp`, `tests/test_lever.cpp`

**Interfaces:**
- Produces:
  - `enum class eink::LeverAction { None, Paragraph, Scene, Finish };`
  - `class eink::LeverDetector { public: LeverAction press(uint64_t ms); LeverAction release(uint64_t ms); LeverAction tick(uint64_t ms); }`
  - 규칙: 놓을 때(누른 시간 < 2000ms) 즉시 `Paragraph`. 직전 `Paragraph`를 낸 놓기로부터 1500ms 안에 다시 놓으면 `Scene`(장치는 방금 만든 문단 나눔을 장면 전환으로 바꾼다). 누른 채 2000ms가 되면 `tick`이 `Finish`를 한 번 내고, 그 뒤 놓기는 `None`.

- [ ] **Step 1: 실패하는 테스트**

```cpp
TEST_CASE("single")  { LeverDetector l; l.press(0); CHECK(l.release(100) == LeverAction::Paragraph); }
TEST_CASE("double")  { LeverDetector l; l.press(0); l.release(100); l.press(600); CHECK(l.release(700) == LeverAction::Scene); }
TEST_CASE("double_too_slow") { LeverDetector l; l.press(0); l.release(100); l.press(1700); CHECK(l.release(1800) == LeverAction::Paragraph); }
TEST_CASE("hold")    { LeverDetector l; l.press(0); CHECK(l.tick(1999) == LeverAction::None); CHECK(l.tick(2000) == LeverAction::Finish); CHECK(l.tick(2500) == LeverAction::None); CHECK(l.release(3000) == LeverAction::None); }
TEST_CASE("triple_is_scene_then_paragraph") { LeverDetector l; l.press(0); l.release(50); l.press(100); CHECK(l.release(150)==LeverAction::Scene); l.press(200); CHECK(l.release(250)==LeverAction::Paragraph); }
```

- [ ] **Step 2: 실패 확인** — Expected: FAIL
- [ ] **Step 3: 구현**
- [ ] **Step 4: 통과 확인** — Expected: PASS
- [ ] **Step 5: Commit** — `git commit -m "feat(core): carriage lever detector"`

---

### Task 5: 원고와 모드 규칙

**Files:**
- Create: `core/manuscript.hpp`, `core/manuscript.cpp`, `tests/test_manuscript.cpp`

**Interfaces:**
- Consumes: `Dubeolsik` (Task 1), `ParagraphIn` (Task 2), `utf8ToU32/u32ToUtf8` (Task 1)
- Produces:
  - `enum class eink::Mode { Draft, Revise, Archive };`
  - `class eink::Manuscript`:
    - `void setMode(Mode)`, `Mode mode() const`
    - `void typeKey(char ascii)` — 한글 모드면 `Dubeolsik`, 영문 모드면 그대로 삽입. 커서 위치에 삽입. Archive 모드면 무시.
    - `void toggleLanguage()`, `bool hangul() const` (기본 true)
    - `void newParagraph()`, `void convertLastBreakToScene()` (방금 만든 문단을 `sceneBefore=true`로)
    - `bool backspace()` — Draft/Archive에서는 false(아무것도 안 함). Revise에서는 조합 중이면 자모 하나, 아니면 커서 앞 문자 하나(문단 첫머리면 앞 문단과 합침).
    - `void moveLeft()`, `void moveRight()` — Revise에서만. 조합 중이면 먼저 확정.
    - `void commitComposing()`
    - `std::vector<ParagraphIn> paragraphsForLayout() const` — 조합 중 음절을 커서 위치에 포함한 모습
    - `int cursorPara() const`, `int cursorOffset() const`
    - `std::string toFileText() const`, `static Manuscript fromFileText(const std::string&)`
    - 파일 형식: 문단은 `\n`으로 구분, `sceneBefore` 문단 앞에는 `\n\n`을 더 둔다(빈 줄 두 개).
  - 커서 이동은 v1에서 좌우만(설계 6.4 "커서 이동 허용"의 최소 구현). 상하 이동은 v2.

- [ ] **Step 1: 실패하는 테스트**

```cpp
static void typeStr(Manuscript& m, const char* k){ for(;*k;++k) m.typeKey(*k); }
TEST_CASE("draft_backspace_locked") { Manuscript m; typeStr(m,"rk"); m.commitComposing(); CHECK_FALSE(m.backspace()); CHECK(m.toFileText()=="가"); }
TEST_CASE("revise_backspace_jamo_then_char") {
  Manuscript m; typeStr(m,"rkskr"); m.setMode(Mode::Revise);
  CHECK(m.backspace()); m.commitComposing(); CHECK(m.toFileText()=="가나");
  CHECK(m.backspace()); CHECK(m.toFileText()=="가");
}
TEST_CASE("archive_ignores_typing") { Manuscript m; m.setMode(Mode::Archive); typeStr(m,"rk"); m.commitComposing(); CHECK(m.toFileText()==""); }
TEST_CASE("file_format_roundtrip") {
  Manuscript m; typeStr(m,"rk"); m.newParagraph(); typeStr(m,"sk"); m.newParagraph(); m.convertLastBreakToScene(); typeStr(m,"ek"); m.commitComposing();
  CHECK(m.toFileText() == "가\n나\n\n\n다");
  CHECK(Manuscript::fromFileText(m.toFileText()).toFileText() == m.toFileText());
}
TEST_CASE("english_toggle") { Manuscript m; m.toggleLanguage(); typeStr(m,"ab"); m.commitComposing(); CHECK(m.toFileText()=="ab"); }
TEST_CASE("revise_insert_at_cursor") { Manuscript m; typeStr(m,"rkek"); m.commitComposing(); m.setMode(Mode::Revise); m.moveLeft(); typeStr(m,"sk"); m.commitComposing(); CHECK(m.toFileText()=="가나다"); }
```

- [ ] **Step 2: 실패 확인** — Expected: FAIL
- [ ] **Step 3: 구현** — 내부는 `std::vector<ParagraphIn>` + 커서(문단, 오프셋) + `Dubeolsik`.
- [ ] **Step 4: 통과 확인** — Expected: PASS
- [ ] **Step 5: Commit** — `git commit -m "feat(core): manuscript, modes, file format"`

---

### Task 6: HAL 인터페이스와 장치 상태 기계

**Files:**
- Create: `hal/hal.hpp`, `core/device.hpp`, `core/device.cpp`, `tests/fake_hal.hpp`, `tests/test_device.cpp`

**Interfaces:**
- Consumes: Task 1~5 전부
- Produces (`hal/hal.hpp`):

```cpp
namespace eink::hal {
struct PageView { const Page* page; CellPos cursor; bool showCursor; };
struct Display { virtual ~Display() = default; virtual void showPage(const PageView&) = 0; virtual void fullRefresh() = 0; };
struct Bell { virtual ~Bell() = default; virtual void ring(BellTone tone, bool covered) = 0; };
struct CounterMech { virtual ~CounterMech() = default; virtual void show(int trip, int odo) = 0; };
struct Storage { virtual ~Storage() = default;
  virtual int saveVersion(const std::string& date, const std::string& text) = 0;   // 새 번호 반환, 덮어쓰기 금지
  virtual std::optional<std::string> loadLatest() = 0;                              // 가장 최근 파일 내용
  virtual std::optional<std::string> loadState() = 0;
  virtual void saveState(const std::string& json) = 0; };
struct Clock { virtual ~Clock() = default; virtual uint64_t nowMs() = 0; virtual std::string today() = 0; }; // "YYYY-MM-DD"
struct DeviceStatus { Mode mode; bool sheetIn; bool on; bool bellCovered; bool leverDown; bool hangul; };
}
```

- Produces (`core/device.hpp`):
  - `struct eink::Config { int dailyGoal = 10; };`
  - `class eink::Device { public: Device(hal::Display&, hal::Bell&, hal::CounterMech&, hal::Storage&, hal::Clock&, Config);`
    `void start();` (state.json·최근 원고 읽기, 깨졌거나 없으면 0과 빈 원고; 꺼진 상태로 시작, 화면 판은 빠져 있음)
    `void key(char ascii); void backspace(); void left(); void right(); void toggleLanguage();`
    `void leverDown(); void leverUp(); void tick();`
    `void setMode(Mode); void toggleSheet(); void toggleBellCover(); void resetTrip();`
    `hal::DeviceStatus status() const; int trip() const; int odo() const; }`
  - 동작: 꺼져 있으면 key/backspace/left/right/lever 무시. `toggleSheet`로 꽂으면 켜지고 현재 페이지 표시. 빼면 `commitComposing` 후 원고가 마지막 저장과 다르면 `saveVersion`, `saveState`, 꺼짐(화면은 다시 그리지 않음). `setMode(Archive)` 진입 시 같은 저장. `Finish` 레버는 저장 후 꺼짐(화면 판은 꽂힌 채, 다시 켜려면 빼고 꽂기). 매 입력 후 레이아웃 → `Tally::update` → 벨/카운터 → `showPage`. 페이지가 바뀌면 `fullRefresh` 먼저. `saveState` JSON: `{"trip":N,"odo":N}`.

- [ ] **Step 1: 가짜 HAL** (`tests/fake_hal.hpp`): 호출을 기록하는 `FakeDisplay`(마지막 PageView, fullRefresh 횟수), `FakeBell`(울린 톤 목록), `FakeCounter`, `FakeStorage`(메모리 맵, 저장 횟수, 초기 state/원고 주입), `FakeClock`(조작 가능한 ms, 고정 날짜).

- [ ] **Step 2: 실패하는 테스트**

```cpp
TEST_CASE("first_run_starts_empty") { Rig r; r.storage.state = "{broken"; r.dev.start(); CHECK(r.dev.trip()==0); CHECK(r.dev.odo()==0); CHECK_FALSE(r.dev.status().on); }
TEST_CASE("keys_ignored_when_off")  { Rig r; r.dev.start(); r.dev.key('r'); r.dev.toggleSheet(); r.dev.toggleSheet(); CHECK(r.storage.saves == 0); }
TEST_CASE("insert_turns_on_and_draws") { Rig r; r.dev.start(); r.dev.toggleSheet(); CHECK(r.dev.status().on); CHECK(r.display.shows >= 1); }
TEST_CASE("remove_sheet_commits_and_saves") { Rig r; r.dev.start(); r.dev.toggleSheet(); r.dev.key('r'); r.dev.key('k'); r.dev.toggleSheet(); CHECK(r.storage.lastText == "가"); CHECK_FALSE(r.dev.status().on); }
TEST_CASE("no_save_when_unchanged") { Rig r; r.dev.start(); r.dev.toggleSheet(); r.dev.toggleSheet(); r.dev.toggleSheet(); r.dev.toggleSheet(); CHECK(r.storage.saves == 0); }
TEST_CASE("page_fill_rings_ding_and_refreshes") {
  Rig r; r.dev.start(); r.dev.toggleSheet();
  for (int i=0;i<10;++i){ r.dev.key('r'); r.dev.key('k'); r.clock.ms += 100; r.dev.leverDown(); r.clock.ms += 50; r.dev.leverUp(); r.clock.ms += 2000; }
  CHECK(r.bell.count(BellTone::Ding) == 1); CHECK(r.dev.trip() == 1); CHECK(r.display.fullRefreshes == 1);
}
TEST_CASE("lever_hold_finishes") { Rig r; r.dev.start(); r.dev.toggleSheet(); r.dev.key('r'); r.dev.key('k'); r.dev.leverDown(); r.clock.ms += 2000; r.dev.tick(); CHECK_FALSE(r.dev.status().on); CHECK(r.storage.saves == 1); }
TEST_CASE("bell_cover_passes_flag") { Rig r; r.dev.start(); r.dev.toggleSheet(); r.dev.toggleBellCover(); r.dev.key('r'); r.dev.key('k'); r.dev.leverDown(); r.dev.leverUp(); CHECK(r.bell.lastCovered); }
TEST_CASE("state_persists_trip_odo") { Rig r; r.storage.state = R"({"trip":2,"odo":40})"; r.dev.start(); CHECK(r.dev.trip()==2); CHECK(r.dev.odo()==40); }
```
(`Rig`는 가짜 HAL들과 `Device`를 묶는 테스트용 구조체)

- [ ] **Step 3: 실패 확인** — Expected: FAIL
- [ ] **Step 4: 구현** — JSON은 두 정수만 읽고 쓰는 최소 파서(실패 시 0). 불러온 원고는 `Tally::setBaseline`으로 기준을 맞춘다.
- [ ] **Step 5: 통과 확인** — Expected: 전체 테스트 PASS
- [ ] **Step 6: Commit** — `git commit -m "feat(core): HAL interfaces and device state machine"`

---

### Task 7: PC 플랫폼 (SDL2 두 창) + README

**Files:**
- Create: `platform/pc/*` (File Structure 참고), `third_party/stb_truetype.h`, `README.md`
- Modify: `CMakeLists.txt` (EINK_BUILD_PC: SDL2 FetchContent 태그 `release-2.30.9`, `SDL2main`, 글꼴 내려받기)

**Interfaces:**
- Consumes: `hal/hal.hpp`의 인터페이스, `eink::Device` (Task 6)

- [ ] **Step 1: 글꼴 내려받기** — CMake `file(DOWNLOAD)`로 `https://github.com/adobe-fonts/source-han-serif/raw/release/SubsetOTF/KR/SourceHanSerifKR-Regular.otf`와 같은 저장소의 `LICENSE.txt`를 `fonts/`에 받는다. 받기 전에 두 URL이 실제로 200을 주는지 확인하고, 다르면 저장소 release 브랜치에서 KR Regular 서브셋 OTF 경로를 찾아 바꾼다. 실행 파일 옆으로 복사.
- [ ] **Step 2: 원고지 창** (`sdl_display`): 논리 해상도 1872×1404를 배율(기본 0.5)로 그린다. 배경 `#D6D6D2`. 칸 80px 정사각, 줄 간격 120px(칸 아래 40px 여백), 좌우 여백 136px, 상하 여백 102px. 격자선 `#BDBDB7`, 글자 `#1E1E1C` 약 60px, 두 글자 칸은 칸 안에 나란히. 커서는 칸 아래 2px 선. `showPage`는 `partialRefreshMs`(기본 120) 뒤에 반영, `fullRefresh`는 검은 화면 500ms 후 반영.
- [ ] **Step 3: 장치 창** (`device_window`): 360×300 별도 창. 위쪽에 TRIP/ODO 각 5자리 숫자 바퀴(칸 상자 안 숫자), 아래쪽에 셀렉터(초고/퇴고/보관), 레버(올라옴/당겨짐), 벨 덮개(열림/닫힘), 화면 판(꽂힘/빠짐), 한/영, 벨이 울릴 때 0.3초 표시(덮개 닫힘이면 "진동" 표시). `config.ini`의 `deviceWindowDocked=true`면 원고지 창 오른쪽에 붙여 그린다. 창 위치는 `state.json`과 별도인 `window.ini`에 저장·복원.
- [ ] **Step 4: 벨 소리** (`sdl_bell`): SDL 오디오에 사인파 큐. Tick 2000Hz 15ms 작게, Ding 1800Hz 300ms 감쇠, DingDing은 Ding 두 번 180ms 간격. `covered`면 소리 없이 장치 창 표시만.
- [ ] **Step 5: 키 매핑** (`main.cpp`): SDL 텍스트 입력을 끄고 scancode를 QWERTY ASCII로 바꿔 `Device::key`에 넘긴다(OS 한글 IME와 무관하게 동작). Shift 반영. Backspace → `backspace`, ←/→ → `left/right`. Enter와 F1·Ctrl+1 → 레버(down/up). F2/F3/F4·Ctrl+2/3/4 → 모드, F5·Ctrl+5 → 화면 판, F6·Ctrl+6 → 벨 덮개, F7·Ctrl+7 → TRIP 리셋. 한/영: `SDL_SCANCODE_LANG1`, `SDL_SCANCODE_RALT`, Shift+Space. 두 창 중 어느 창이 포커스여도 같은 처리. 매 프레임 `Device::tick`.
- [ ] **Step 6: 저장소·설정** (`file_storage`, `config`): `manuscripts/YYYY-MM-DD/초고-NN.txt`(NN 두 자리, 이미 있으면 다음 번호), `state.json`, `config.ini`(`dailyGoal=10`, `partialRefreshMs=120`, `scale=0.5`, `deviceWindowDocked=false`). 파일·폴더가 없거나 값이 깨졌으면 기본값.
- [ ] **Step 7: README** — Windows 준비물(Visual Studio 2022 Build Tools, CMake), 빌드 두 줄 `cmake -S . -B build` / `cmake --build build --config Release`, 실행 파일 위치, 키 배정 표(설계 7장), 노트북 Fn 키 안내, 글꼴 라이선스 고지.
- [ ] **Step 8: 빌드 확인** — Run: `cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure`, Expected: 실행 파일 생성, 모든 core 테스트 PASS
- [ ] **Step 9: 수동 확인 목록** (실행해서 직접 확인)
  - 첫 실행: 두 창이 뜨고 TRIP/ODO 00000, 원고지 비어 있음(꺼진 상태)
  - F5 → 켜짐, "rkskek" → "가나다", 첫 칸 비어 있음
  - 초고에서 Backspace 무반응, F3(퇴고) 후 지워짐
  - F1 한 번 → 새 문단 / 빠르게 두 번 → 새 장 + 검은 깜빡임 + 띵 + TRIP 1
  - F1 2초 → 저장 후 꺼짐, `manuscripts/오늘/초고-01.txt` 생성
  - F6 후 벨 → 소리 없이 장치 창에 진동 표시
  - 프로그램을 끄고 다시 켜서 F5 → 원고와 TRIP/ODO가 그대로
- [ ] **Step 10: Commit** — `git add -A && git commit -m "feat(pc): SDL2 simulator with manuscript and device windows"`

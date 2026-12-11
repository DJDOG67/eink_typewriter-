# e-ink 타자기

- **PC 시뮬레이터** (Windows) — 아래 "PC 시뮬레이터"
- **ESP32-S3 펌웨어 + Wokwi 시뮬레이션** — 아래 "실물 펌웨어"
- 배선: [docs/hardware/pinout.md](docs/hardware/pinout.md), [배선도](docs/hardware/wiring.svg)

# PC 시뮬레이터

전자잉크 타자기의 펌웨어 핵심(2벌식 한글, 원고지 배치, 벨·TRIP/ODO, 캐리지 레버, 원고 저장)을
Windows PC에서 먼저 돌려 보는 프로그램입니다. 키보드가 실제 장치의 레버·셀렉터·화면 판·벨 덮개를 대신합니다.

- `core/` — 장치와 PC가 함께 쓰는 순수 C++ (SDL·파일 없음). 나중에 ESP32-S3로 그대로 옮깁니다.
- `hal/` — 화면·벨·카운터·저장소·시계 인터페이스
- `platform/pc/` — SDL2로 만든 PC 구현
- `tests/` — core 단위 테스트 (doctest)

## 준비물 (Windows)

1. **Visual Studio 2022 Build Tools** — 설치할 때 "C++를 사용한 데스크톱 개발"을 고릅니다.
2. **CMake** 3.20 이상 (설치할 때 "Add CMake to the PATH" 선택)
3. 인터넷 연결 — 처음 빌드할 때 SDL2, doctest, 글꼴을 자동으로 받습니다.

## 빌드

저장소 폴더에서 "Developer PowerShell for VS 2022"(또는 일반 터미널)를 열고:

```
cmake -S . -B build
cmake --build build --config Release
```

실행 파일: `build\Release\eink_sim.exe` 또는 `build\eink_sim.exe` (빌드 방식에 따라 다름. 옆에 `fonts\` 폴더가 함께 복사됩니다)

테스트만 돌리려면: `ctest --test-dir build -C Release --output-on-failure`

## 처음 켜면

창이 두 개 뜹니다.

- **원고지 창** — 전자잉크 화면(1872×1404)을 0.5배로 보여 줍니다. 글자와 격자만 있습니다.
- **장치 창** — 위쪽에 TRIP/ODO 숫자 바퀴, 아래쪽에 셀렉터·레버·벨 덮개·화면 판·한/영 상태.

처음에는 화면 판이 빠진 상태(꺼짐)입니다. **F5**로 꽂으면 켜집니다.

## 키 배정

| 실제 장치 | 키 | 대체 키 (노트북용) |
|---|---|---|
| 캐리지 레버 (한 번 = 새 문단 / 1.5초 안에 두 번 = 새 장면 / 2초 당김 = 마치기) | F1 또는 Enter | Ctrl+1 |
| 리본 셀렉터 초고 / 퇴고 / 보관 | F2 / F3 / F4 | Ctrl+2 / 3 / 4 |
| 화면 판 꽂기·빼기 | F5 | Ctrl+5 |
| 벨 덮개 열기·닫기 | F6 | Ctrl+6 |
| TRIP 손 리셋 | F7 | Ctrl+7 |
| 한/영 전환 | 한/영 키, 오른쪽 Alt, Shift+Space | |
| 지우기 (퇴고에서만) | Backspace | |
| 커서 이동 (퇴고에서만) | ← → | |

- 글자는 키보드의 **물리 자리**로 받습니다. Windows 한글 입력기를 켜 둘 필요가 없고, 켜 두어도 상관없습니다.
- 노트북에서 F1~F7이 밝기·음량으로 동작하면 **Fn**을 함께 누르거나, 대체 키(Ctrl+숫자)를 쓰세요.
- 초고 모드에서는 지우기와 커서 이동이 되지 않습니다(실제 타자기처럼 앞으로만).
- 창을 닫으면 쓰던 글은 화면 판을 뺀 것처럼 저장됩니다.

## 저장되는 파일 (실행 파일과 같은 폴더)

| 파일 | 내용 |
|---|---|
| `manuscripts\YYYY-MM-DD\초고-NN.txt` | 화면 판을 빼거나, 레버를 2초 당기거나, 보관으로 돌릴 때마다 새 번호로 저장 (덮어쓰지 않음). 바뀐 내용이 없으면 저장하지 않습니다. |
| `state.json` | TRIP/ODO |
| `window.ini` | 두 창의 위치 |
| `config.ini` | 설정 (직접 만들어 쓰면 됩니다, 아래) |

원고 파일은 문단 하나가 한 줄입니다(빈 문단은 빈 줄). 장면 전환(레버 두 번)은 그 앞에 `* * *` 한 줄로 적힙니다.
글을 쓰다 1분 동안 입력이 없으면 자동으로 새 번호 파일에 저장합니다. 저장에 실패하면 장치 창 아래에 빨간 줄로 알려 줍니다.

`config.ini` 예시 (없거나 값이 이상하면 기본값):

```
dailyGoal=10
partialRefreshMs=120
scale=0.5
deviceWindowDocked=false
```

`deviceWindowDocked=true`면 장치 창을 원고지 창 오른쪽에 붙여 한 창으로 보여 줍니다.

## 글꼴 라이선스

원고지 글꼴은 Adobe의 **본명조(Source Han Serif KR)** 이며 SIL Open Font License 1.1을 따릅니다.
빌드할 때 `fonts/`에 내려받고 저장소에는 넣지 않습니다. 라이선스 전문은 `fonts/LICENSE.txt`에 함께 받아집니다.
상업적 사용과 재배포가 가능하며, 글꼴 파일만 따로 판매하는 것은 금지됩니다.

글자 래스터화에는 public domain인 `third_party/stb_truetype.h`를 씁니다.

# 실물 펌웨어 (ESP32-S3)

`firmware/` 폴더가 PlatformIO 프로젝트입니다. `core/`(한글 조합·원고지·벨·레버·저장 규칙)는 PC 시뮬레이터와 같은 코드를 그대로 씁니다.

## 준비

1. **VS Code** 설치 → 확장에서 **PlatformIO IDE** 설치
2. VS Code에서 **`firmware` 폴더**를 엽니다 (저장소 전체가 아니라 `firmware` 폴더)
3. 아래 파란 막대의 환경 선택에서 `env:esp32s3`(실물) 또는 `env:wokwi`(시뮬레이션)를 고릅니다

## 보드에 올리기

1. ESP32-S3 보드의 **UART** 쪽 USB 포트(“COM”이라 적힌 쪽)를 PC에 꽂습니다
2. `env:esp32s3`를 고르고 → 아래 막대의 **→ (Upload)**
3. **🔌 (Serial Monitor)** 를 열면 부팅 기록이 보입니다 (115200)

## SD 카드 준비 (FAT32)

| 파일 | 만드는 법 |
|---|---|
| `font.bin` | PC 시뮬레이터를 빌드한 폴더에서 `.\build\fontgen.exe fonts\SourceHanSerifKR-Regular.otf font.bin` (약 14MB, 한글 11,172자) → SD 맨 위에 복사 |
| `config.ini` | 아래 예시. 없으면 기본값 |

`config.ini` 예시 — 실물에서 맞추는 값은 모두 여기 있습니다:

```
dailyGoal=10          # 하루 목표 매수 (띵띵)
vcom=-1530            # 패널 케이블 스티커의 VCOM 값 (mV). 꼭 바꾸세요
tickMs=6              # 줄 바뀜 "딸깍" (벨에 닿지 않을 만큼)
dingMs=25             # 한 장 "띵"
dingGapMs=180         # 띵띵 사이
counterPulseMs=30     # 카운터 한 칸 누르는 시간
counterRestMs=70      # 카운터 누른 뒤 쉬는 시간
solenoidGapMs=40      # 솔레노이드 사이 최소 간격
grayRedrawIdleMs=2000 # 쉬면 회색 글자 테두리 복원
reversePixels=0       # 화면 글자가 4픽셀 단위로 뒤죽박죽이면 1
```

원고는 `/manuscripts/YYYY-MM-DD/draft-01.txt` 처럼 저장됩니다 (내용 형식은 PC의 `초고-01.txt`와 같음. ESP32의 SD는 한글 파일 이름이 불안정해서 영문 이름을 씁니다).
`/state.json`(TRIP/ODO), `/hw_state.json`(기계 카운터에 보낸 칸 수, 마지막 날짜)도 생깁니다.

## 처음 한 번: 날짜 맞추기

시리얼 모니터에 입력하고 Enter:

```
#date 2026-12-11 17:30
```

DS3231의 코인 전지가 시간을 기억합니다. 날짜가 바뀌면 펌웨어의 TRIP이 0이 됩니다. 기계 TRIP 숫자는 손잡이로 0에 맞추세요.

## 실물에서 확인·조정할 것

- [ ] 화면: 켜면 흰 화면 → 원고지. 글자가 뒤죽박죽이면 `reversePixels=1`
- [ ] 화면이 흐리거나 얼룩지면 `vcom` 값을 패널 스티커와 다시 비교
- [ ] 키 60개가 모두 맞는 글자를 내는지 (안 되는 키는 다이오드 방향 확인)
- [ ] 레버 한 번/두 번/2초가 잘 구분되는지 (홀 센서와 자석 거리)
- [ ] 벨: `tickMs`는 벨에 닿지 않게, `dingMs`는 맑게 울리게
- [ ] 카운터가 정확히 한 칸씩만 넘어가는지 (`counterPulseMs`)
- [ ] 화면 판을 뺐다 꽂았을 때 1초 안에 꺼지고, 다시 꽂으면 켜지는지

# Wokwi 시뮬레이션

부품 없이 같은 펌웨어를 가상 회로에서 돌립니다.

1. VS Code 확장에서 **Wokwi Simulator** 설치 → F1 → **Wokwi: Request a New License** (개인 사용 무료, 인터넷 필요)
2. `firmware` 폴더를 연 상태에서 `env:wokwi`를 고르고 **✓ (Build)**
3. `diagram.json`을 열거나 F1 → **Wokwi: Start Simulator**

가상 회로:

| 부품 | 역할 |
|---|---|
| IT8951 칩 (가상 화면) | 원고지가 0.5배로 보임. 칩을 눌러 **"화면 판 꽂힘"을 1로** 하면 켜짐 |
| 버튼 r, k, s, Space, Backspace, Lang | 키 매트릭스 일부 (MCP23017 두 개를 거쳐 읽힘) |
| 레버 버튼 | 한 번 / 빠르게 두 번 / 2초 누르기 |
| 셀렉터 스위치 2개 | 초고 / 보관 (둘 다 끄면 퇴고) |
| 벨 덮개 스위치 | 닫으면 "딸깍"이 안 남 |
| LED 3개 | 벨, TRIP, ODO 솔레노이드 |
| 로직 분석기 | 솔레노이드 펄스 길이 측정 |
| SD 카드, DS1307 시계 | 저장, 날짜 |

**시리얼 창으로 타자하기**: 시뮬레이션에서는 시리얼 창에 친 글자가 키 입력이 됩니다. `rkskek` → 가나다, Enter = 레버, Backspace = 지우기(퇴고에서), `` ` `` = 한/영. 날짜는 `#date 2026-12-11 17:30`.

시뮬레이션용 글꼴(`firmware/data/sim_font.bin`)은 자주 쓰는 한글 2,350자만 흑백으로 담았습니다. 실물은 SD의 `font.bin`(11,172자, 16단계 회색)을 씁니다.

가상 IT8951은 데이터시트대로 만든 모델이라, 실제 패널의 동작은 실물에서 확인해야 합니다.

## 개발자용

- 펌웨어 로직 테스트(PC): `cmake -S . -B build -DEINK_BUILD_PC=OFF && cmake --build build && ./build/eink_fw_tests`
- Wokwi 가짜 칩 다시 빌드: `make -B -C firmware/wokwi` (clang + wasi-libc)
- GitHub Actions가 푸시마다 PC 테스트, ESP32 빌드(esp32s3, wokwi), 가짜 칩 빌드, 회로 핀 확인을 합니다

# e-ink 타자기 — PC 시뮬레이터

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

실행 파일: `build\Release\eink_sim.exe` (옆에 `fonts\` 폴더가 함께 복사됩니다)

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

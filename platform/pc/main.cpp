// e-ink 타자기 PC 시뮬레이터. 키보드가 물리 장치를 대신한다.
#include <SDL.h>

#include <algorithm>

#include <cstdio>
#include <ctime>
#include <string>

#include "core/device.hpp"
#include "platform/pc/config.hpp"
#include "platform/pc/device_window.hpp"
#include "platform/pc/file_storage.hpp"
#include "platform/pc/font.hpp"
#include "platform/pc/sdl_bell.hpp"
#include "platform/pc/sdl_display.hpp"

using namespace eink;
using namespace eink::pc;

namespace {

struct SdlClock : hal::Clock {
  uint64_t nowMs() override { return SDL_GetTicks64(); }
  std::string today() override {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[16];
    std::strftime(buf, sizeof buf, "%Y-%m-%d", &tm);
    return buf;
  }
};

// 물리 QWERTY 자리 → ASCII. OS 입력기와 상관없이 같은 글쇠가 같은 글자를 낸다.
char asciiFor(SDL_Scancode sc, bool shift) {
  if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) {
    const char c = static_cast<char>('a' + (sc - SDL_SCANCODE_A));
    return shift ? static_cast<char>(c - 'a' + 'A') : c;
  }
  if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_0) {
    static const char plain[] = "1234567890";
    static const char up[] = "!@#$%^&*()";
    const int i = sc - SDL_SCANCODE_1;
    return shift ? up[i] : plain[i];
  }
  switch (sc) {
    case SDL_SCANCODE_MINUS: return shift ? '_' : '-';
    case SDL_SCANCODE_EQUALS: return shift ? '+' : '=';
    case SDL_SCANCODE_LEFTBRACKET: return shift ? '{' : '[';
    case SDL_SCANCODE_RIGHTBRACKET: return shift ? '}' : ']';
    case SDL_SCANCODE_BACKSLASH: return shift ? '|' : '\\';
    case SDL_SCANCODE_SEMICOLON: return shift ? ':' : ';';
    case SDL_SCANCODE_APOSTROPHE: return shift ? '"' : '\'';
    case SDL_SCANCODE_GRAVE: return shift ? '~' : '`';
    case SDL_SCANCODE_COMMA: return shift ? '<' : ',';
    case SDL_SCANCODE_PERIOD: return shift ? '>' : '.';
    case SDL_SCANCODE_SLASH: return shift ? '?' : '/';
    case SDL_SCANCODE_SPACE: return ' ';
    default: return 0;
  }
}

std::string basePath() {
  char* p = SDL_GetBasePath();
  std::string s = p ? p : "./";
  SDL_free(p);
  while (!s.empty() && (s.back() == '/' || s.back() == '\\')) s.pop_back();
  return s.empty() ? "." : s;
}

bool onSomeDisplay(int x, int y) {
  const int n = SDL_GetNumVideoDisplays();
  for (int i = 0; i < n; ++i) {
    SDL_Rect r;
    if (SDL_GetDisplayBounds(i, &r) == 0 && x >= r.x && y >= r.y && x < r.x + r.w - 40 && y < r.y + r.h - 40)
      return true;
  }
  return false;
}

struct View {
  SDL_Window* win = nullptr;
  SDL_Renderer* ren = nullptr;
  SDL_Texture* tex = nullptr;
};

View makeView(const char* title, int x, int y, int w, int h, int texW, int texH) {
  View v;
  v.win = SDL_CreateWindow(title, x, y, w, h, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
  if (!v.win) return v;
  v.ren = SDL_CreateRenderer(v.win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  if (!v.ren) v.ren = SDL_CreateRenderer(v.win, -1, SDL_RENDERER_SOFTWARE);
  if (v.ren) {
    SDL_RenderSetLogicalSize(v.ren, w, h);
    v.tex = SDL_CreateTexture(v.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, texW, texH);
  }
  return v;
}

void destroy(View& v) {
  if (v.tex) SDL_DestroyTexture(v.tex);
  if (v.ren) SDL_DestroyRenderer(v.ren);
  if (v.win) SDL_DestroyWindow(v.win);
  v = {};
}

void upload(SDL_Texture* tex, const Canvas& c) {
  SDL_UpdateTexture(tex, nullptr, c.pixels(), c.width() * 4);
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
  SDL_SetHint(SDL_HINT_IME_SHOW_UI, "0");
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS) != 0) {
    // 오디오가 없어도 화면은 띄운다
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
      std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
      return 1;
    }
  }

  const std::string root = basePath();
  const PcConfig cfg = loadConfig(root + "/config.ini");

  Font font;
  const std::string fontPath = root + "/fonts/SourceHanSerifKR-Regular.otf";
  if (!font.load(fontPath)) {
    const std::string msg = "Font not found:\n" + fontPath + "\n\nRe-run cmake so it downloads the font.";
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "eink_sim", msg.c_str(), nullptr);
    SDL_Quit();
    return 1;
  }

  const int pageW = static_cast<int>(SdlDisplay::kW * cfg.scale);
  const int pageH = static_cast<int>(SdlDisplay::kH * cfg.scale);
  const std::string winIni = root + "/window.ini";
  const WindowPos pos = loadWindowPos(winIni);

  const bool mOk = pos.hasManuscript && onSomeDisplay(pos.mx, pos.my);
  View page;
  View panelView;
  if (cfg.deviceWindowDocked) {
    // 원고지 오른쪽에 장치 패널을 붙인 한 창
    page = makeView("e-ink typewriter", mOk ? pos.mx : SDL_WINDOWPOS_CENTERED, mOk ? pos.my : SDL_WINDOWPOS_CENTERED,
                    pageW + DevicePanel::kW, std::max(pageH, DevicePanel::kH), SdlDisplay::kW, SdlDisplay::kH);
    if (page.ren)
      panelView.tex = SDL_CreateTexture(page.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                        DevicePanel::kW, DevicePanel::kH);
  } else {
    page = makeView("e-ink typewriter - manuscript", mOk ? pos.mx : SDL_WINDOWPOS_CENTERED,
                    mOk ? pos.my : SDL_WINDOWPOS_CENTERED, pageW, pageH, SdlDisplay::kW, SdlDisplay::kH);
    int px = 100, py = 100;
    if (page.win) SDL_GetWindowPosition(page.win, &px, &py);
    const bool dOk = pos.hasDevice && onSomeDisplay(pos.dx, pos.dy);
    panelView = makeView("e-ink typewriter - device", dOk ? pos.dx : px + pageW + 16, dOk ? pos.dy : py,
                         DevicePanel::kW, DevicePanel::kH, DevicePanel::kW, DevicePanel::kH);
  }
  if (!page.win || !page.ren || !page.tex || !panelView.tex) {
    std::fprintf(stderr, "window creation failed: %s\n", SDL_GetError());
    destroy(panelView);
    destroy(page);
    SDL_Quit();
    return 1;
  }

  SDL_StopTextInput();  // OS 한글 입력기를 거치지 않는다

  SdlDisplay display(font, cfg.partialRefreshMs);
  DevicePanel panel(font);
  SdlBell bell(panel);
  FileStorage storage(root);
  SdlClock clock;
  Device dev(display, bell, panel, storage, clock, Config{cfg.dailyGoal});
  dev.start();

  SDL_Scancode leverKey = SDL_SCANCODE_UNKNOWN;
  bool running = true;
  bool pageDirty = true, panelDirty = true;

  while (running) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_QUIT) running = false;
      if (e.type == SDL_WINDOWEVENT) {
        if (e.window.event == SDL_WINDOWEVENT_CLOSE) running = false;
        if (e.window.event == SDL_WINDOWEVENT_EXPOSED || e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
          pageDirty = panelDirty = true;
      }
      if (e.type == SDL_KEYUP) {
        if (leverKey != SDL_SCANCODE_UNKNOWN && e.key.keysym.scancode == leverKey) {
          leverKey = SDL_SCANCODE_UNKNOWN;
          dev.leverUp();
        }
        continue;
      }
      if (e.type != SDL_KEYDOWN) continue;

      const SDL_Scancode sc = e.key.keysym.scancode;
      const Uint16 mod = e.key.keysym.mod;
      const bool ctrl = (mod & KMOD_CTRL) != 0;
      const bool shift = (mod & KMOD_SHIFT) != 0;
      const bool repeat = e.key.repeat != 0;

      // 레버: Enter, F1, Ctrl+1 — 누르는 동안 당겨진 상태
      if (sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER || sc == SDL_SCANCODE_F1 ||
          (ctrl && sc == SDL_SCANCODE_1)) {
        if (!repeat && leverKey == SDL_SCANCODE_UNKNOWN) {
          leverKey = sc;
          dev.leverDown();
        }
        continue;
      }
      if (repeat && (sc >= SDL_SCANCODE_F2 && sc <= SDL_SCANCODE_F7)) continue;
      if (sc == SDL_SCANCODE_F2 || (ctrl && sc == SDL_SCANCODE_2)) { if (!repeat) dev.setMode(Mode::Draft); continue; }
      if (sc == SDL_SCANCODE_F3 || (ctrl && sc == SDL_SCANCODE_3)) { if (!repeat) dev.setMode(Mode::Revise); continue; }
      if (sc == SDL_SCANCODE_F4 || (ctrl && sc == SDL_SCANCODE_4)) { if (!repeat) dev.setMode(Mode::Archive); continue; }
      if (sc == SDL_SCANCODE_F5 || (ctrl && sc == SDL_SCANCODE_5)) { if (!repeat) dev.toggleSheet(); continue; }
      if (sc == SDL_SCANCODE_F6 || (ctrl && sc == SDL_SCANCODE_6)) { if (!repeat) dev.toggleBellCover(); continue; }
      if (sc == SDL_SCANCODE_F7 || (ctrl && sc == SDL_SCANCODE_7)) { if (!repeat) dev.resetTrip(); continue; }
      if (ctrl) continue;  // 그 밖의 Ctrl 조합은 무시

      if (sc == SDL_SCANCODE_LANG1 || sc == SDL_SCANCODE_RALT || (shift && sc == SDL_SCANCODE_SPACE)) {
        if (!repeat) dev.toggleLanguage();
        continue;
      }
      if (sc == SDL_SCANCODE_BACKSPACE) { dev.backspace(); continue; }
      if (sc == SDL_SCANCODE_LEFT) { dev.left(); continue; }
      if (sc == SDL_SCANCODE_RIGHT) { dev.right(); continue; }
      if (mod & KMOD_ALT) continue;  // Alt 조합은 쓰지 않는다
      if (const char c = asciiFor(sc, shift)) dev.key(c);
    }

    dev.tick();
    const uint64_t now = SDL_GetTicks64();
    if (display.update(now)) pageDirty = true;
    if (panel.update(dev.status(), now)) panelDirty = true;

    if (cfg.deviceWindowDocked) {
      if (pageDirty || panelDirty) {
        if (pageDirty) upload(page.tex, display.canvas());
        if (panelDirty) upload(panelView.tex, panel.canvas());
        SDL_SetRenderDrawColor(page.ren, 0xE4, 0xE1, 0xD9, 0xFF);
        SDL_RenderClear(page.ren);
        SDL_Rect pr{0, 0, pageW, pageH};
        SDL_Rect dr{pageW, 0, DevicePanel::kW, DevicePanel::kH};
        SDL_RenderCopy(page.ren, page.tex, nullptr, &pr);
        SDL_RenderCopy(page.ren, panelView.tex, nullptr, &dr);
        SDL_RenderPresent(page.ren);
      }
    } else {
      if (pageDirty) {
        upload(page.tex, display.canvas());
        SDL_RenderClear(page.ren);
        SDL_RenderCopy(page.ren, page.tex, nullptr, nullptr);
        SDL_RenderPresent(page.ren);
      }
      if (panelDirty) {
        upload(panelView.tex, panel.canvas());
        SDL_RenderClear(panelView.ren);
        SDL_RenderCopy(panelView.ren, panelView.tex, nullptr, nullptr);
        SDL_RenderPresent(panelView.ren);
      }
    }
    pageDirty = panelDirty = false;
    SDL_Delay(8);
  }

  // 닫을 때 쓰던 글을 잃지 않도록 화면 판을 뺀 것처럼 저장한다
  if (dev.status().sheetIn) dev.toggleSheet();

  WindowPos out;
  SDL_GetWindowPosition(page.win, &out.mx, &out.my);
  out.hasManuscript = true;
  if (panelView.win) {
    SDL_GetWindowPosition(panelView.win, &out.dx, &out.dy);
    out.hasDevice = true;
  } else if (pos.hasDevice) {
    out.hasDevice = true;
    out.dx = pos.dx;
    out.dy = pos.dy;
  }
  saveWindowPos(winIni, out);

  if (cfg.deviceWindowDocked) {
    if (panelView.tex) SDL_DestroyTexture(panelView.tex);
    panelView.tex = nullptr;
  }
  destroy(panelView);
  destroy(page);
  SDL_Quit();
  return 0;
}

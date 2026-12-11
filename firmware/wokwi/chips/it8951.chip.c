// IT8951 + 7.8" 1872x1404 패널 가짜 칩 (Wokwi).
// firmware/lib/eink_fw/it8951.cpp 와 tests/fake_buses.hpp 의 FakeIt8951 과 같은 해석:
//   [0x6000][명령] / [0x0000][데이터...] / [0x1000][더미][읽기...]
// 받은 4bpp 그림을 내부에 두고, DPY_AREA를 받으면 0.5배로 줄여 화면에 그린다 (DU는 흑백).
#include <stdlib.h>
#include <string.h>

#include "wokwi-api.h"

#define W 1872
#define H 1404
#define OUT_W 936
#define OUT_H 702

enum { PRE_CMD = 0x6000, PRE_WRITE = 0x0000, PRE_READ = 0x1000 };
enum { SYS_RUN = 0x0001, SLEEP = 0x0003, REG_RD = 0x0010, REG_WR = 0x0011, LD_IMG_AREA = 0x0021,
       LD_IMG_END = 0x0022, DPY_AREA = 0x0034, VCOM = 0x0039, GET_DEV_INFO = 0x0302 };
enum { REG_LUTAFSR = 0x1224 };

typedef struct {
  pin_t cs, hrdy, rst;
  spi_dev_t spi;
  uint8_t buf[2];
  bool first, dummy;
  uint16_t pre, cmd;
  uint16_t args[8];
  int nargs;
  uint16_t out[24];
  int nout, outpos;
  uint16_t regs[64];   // 작은 레지스터 표 (주소 하위 6비트)
  uint8_t* img;        // W*H, 한 바이트에 한 픽셀 (0..15)
  int lx, ly, lw, lh, lpos;  // 현재 불러오기 영역
  buffer_t fb;
  uint32_t inserted_attr;
  timer_t poll;
  bool present;
} chip_t;

static void set_reply(chip_t* c) {
  uint16_t v = 0;
  if (c->pre == PRE_READ && !c->dummy && c->outpos < c->nout) v = c->out[c->outpos];
  c->buf[0] = (uint8_t)(v >> 8);
  c->buf[1] = (uint8_t)(v & 0xFF);
}

static void render(chip_t* c, int x, int y, int w, int h, int mode) {
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x + w > W) w = W - x;
  if (y + h > H) h = H - y;
  if (w <= 0 || h <= 0) return;
  const int ox0 = x / 2, oy0 = y / 2, ox1 = (x + w + 1) / 2, oy1 = (y + h + 1) / 2;
  uint8_t* row = malloc((size_t)(ox1 - ox0) * 4);
  for (int oy = oy0; oy < oy1 && oy < OUT_H; ++oy) {
    for (int ox = ox0; ox < ox1 && ox < OUT_W; ++ox) {
      // 2x2 평균
      const int sx = ox * 2, sy = oy * 2;
      int g = c->img[sy * W + sx] + c->img[sy * W + sx + 1] + c->img[(sy + 1) * W + sx] + c->img[(sy + 1) * W + sx + 1];
      g = (g + 2) / 4;
      if (mode == 1) g = g >= 8 ? 15 : 0;  // DU: 흑백
      if (mode == 0) g = 15;               // INIT: 흰 화면
      const uint8_t v = (uint8_t)(g * 17);
      uint8_t* p = row + (ox - ox0) * 4;
      p[0] = v; p[1] = v; p[2] = (uint8_t)(v > 4 ? v - 4 : 0); p[3] = 255;  // 살짝 따뜻한 회색
    }
    buffer_write(c->fb, (uint32_t)((oy * OUT_W + ox0) * 4), row, (uint32_t)((ox1 - ox0) * 4));
  }
  free(row);
}

static void start_command(chip_t* c, uint16_t cmd) {
  c->cmd = cmd;
  c->nargs = 0;
  if (cmd == GET_DEV_INFO) {
    const uint32_t addr = 0x001236E0;
    c->out[0] = W;
    c->out[1] = H;
    c->out[2] = (uint16_t)(addr & 0xFFFF);
    c->out[3] = (uint16_t)(addr >> 16);
    for (int i = 4; i < 20; ++i) c->out[i] = 0x3030;
    c->nout = 20;
    c->outpos = 0;
  }
}

static void data_word(chip_t* c, uint16_t w) {
  if (c->cmd == LD_IMG_AREA && c->nargs >= 5) {
    // 4픽셀 묶음, 첫 픽셀이 아래 4비트
    for (int k = 0; k < 4; ++k) {
      const int i = c->lpos++;
      const int px = c->lx + i % c->lw, py = c->ly + i / c->lw;
      if (px < W && py < H) c->img[py * W + px] = (uint8_t)((w >> (4 * k)) & 0xF);
    }
    return;
  }
  if (c->nargs < 8) c->args[c->nargs++] = w;
  if (c->cmd == REG_WR && c->nargs == 2) c->regs[c->args[0] & 63] = c->args[1];
  if (c->cmd == REG_RD && c->nargs == 1) {
    c->out[0] = c->args[0] == REG_LUTAFSR ? 0 : c->regs[c->args[0] & 63];
    c->nout = 1;
    c->outpos = 0;
  }
  if (c->cmd == LD_IMG_AREA && c->nargs == 5) {
    c->lx = c->args[1]; c->ly = c->args[2]; c->lw = c->args[3]; c->lh = c->args[4];
    c->lpos = 0;
    if (c->lw <= 0) c->lw = 1;
  }
  if (c->cmd == DPY_AREA && c->nargs == 5) render(c, c->args[0], c->args[1], c->args[2], c->args[3], c->args[4]);
}

static void on_word(chip_t* c, uint16_t w) {
  if (!c->present) return;
  if (c->first) {
    c->first = false;
    c->pre = w;
    c->dummy = (w == PRE_READ);
    return;
  }
  if (c->pre == PRE_CMD) start_command(c, w);
  else if (c->pre == PRE_WRITE) data_word(c, w);
  else if (c->pre == PRE_READ) {
    if (c->dummy) c->dummy = false;
    else if (c->outpos < c->nout) c->outpos++;
  }
}

static void spi_done(void* user, uint8_t* buffer, uint32_t count) {
  chip_t* c = user;
  if (count == 2) on_word(c, (uint16_t)((buffer[0] << 8) | buffer[1]));
  if (pin_read(c->cs) == LOW) {
    set_reply(c);
    spi_start(c->spi, c->buf, 2);
  }
}

static void cs_change(void* user, pin_t pin, uint32_t value) {
  chip_t* c = user;
  (void)pin;
  if (value == LOW) {
    c->first = true;
    c->pre = 0xFFFF;
    set_reply(c);
    spi_start(c->spi, c->buf, 2);
  } else {
    spi_stop(c->spi);
  }
}

static void poll_inserted(void* user) {
  chip_t* c = user;
  const bool now = attr_read(c->inserted_attr) != 0;
  if (now != c->present) {
    c->present = now;
    pin_write(c->hrdy, now ? HIGH : LOW);
  }
}

void chip_init(void) {
  chip_t* c = calloc(1, sizeof(chip_t));
  c->img = malloc(W * H);
  memset(c->img, 15, W * H);
  c->cs = pin_init("CS", INPUT_PULLUP);
  c->rst = pin_init("RST", INPUT_PULLUP);
  c->hrdy = pin_init("HRDY", OUTPUT_LOW);
  c->inserted_attr = attr_init("inserted", 0);
  uint32_t fw = 0, fh = 0;
  c->fb = framebuffer_init(&fw, &fh);
  render(c, 0, 0, W, H, 2);

  const spi_config_t spi = {
      .user_data = c,
      .sck = pin_init("SCK", INPUT),
      .mosi = pin_init("MOSI", INPUT),
      .miso = pin_init("MISO", INPUT),
      .mode = 0,
      .done = spi_done,
  };
  c->spi = spi_init(&spi);
  const pin_watch_config_t watch = {.user_data = c, .edge = BOTH, .pin_change = cs_change};
  pin_watch(c->cs, &watch);
  const timer_config_t t = {.user_data = c, .callback = poll_inserted};
  c->poll = timer_init(&t);
  timer_start(c->poll, 50000, true);  // 50ms마다 "꽂힘" 손잡이 확인
  poll_inserted(c);
}

// MCP23017 가짜 칩 (Wokwi). BANK=0 레지스터, 순차 주소 증가.
// IODIR 1=입력, GPPU 1=풀업, GPIO 읽기는 핀 상태, OLAT/GPIO 쓰기는 출력 핀.
#include <stdlib.h>
#include <string.h>

#include "wokwi-api.h"

enum { IODIRA = 0x00, IODIRB = 0x01, GPPUA = 0x0C, GPPUB = 0x0D, GPIOA = 0x12, GPIOB = 0x13, OLATA = 0x14, OLATB = 0x15 };

typedef struct {
  pin_t pins[16];
  uint8_t regs[0x16];
  uint8_t ptr;
  bool first;
  uint32_t address;
} chip_t;

static void apply_pins(chip_t* c) {
  for (int i = 0; i < 16; ++i) {
    const int port = i / 8, bit = i % 8;
    const bool input = (c->regs[IODIRA + port] >> bit) & 1;
    const bool pullup = (c->regs[GPPUA + port] >> bit) & 1;
    if (input) {
      pin_mode(c->pins[i], pullup ? INPUT_PULLUP : INPUT);
    } else {
      const bool high = (c->regs[OLATA + port] >> bit) & 1;
      pin_mode(c->pins[i], high ? OUTPUT_HIGH : OUTPUT_LOW);
    }
  }
}

static uint8_t read_port(chip_t* c, int port) {
  uint8_t v = 0;
  for (int bit = 0; bit < 8; ++bit) {
    const int i = port * 8 + bit;
    const bool input = (c->regs[IODIRA + port] >> bit) & 1;
    const bool level = input ? pin_read(c->pins[i]) : ((c->regs[OLATA + port] >> bit) & 1);
    if (level) v |= (uint8_t)(1 << bit);
  }
  return v;
}

static bool on_connect(void* user, uint32_t address, bool connect) {
  chip_t* c = user;
  (void)address;
  (void)connect;
  c->first = true;
  return true;
}

static uint8_t on_read(void* user) {
  chip_t* c = user;
  uint8_t v;
  if (c->ptr == GPIOA) v = read_port(c, 0);
  else if (c->ptr == GPIOB) v = read_port(c, 1);
  else v = c->ptr < sizeof c->regs ? c->regs[c->ptr] : 0;
  c->ptr = (uint8_t)((c->ptr + 1) % sizeof c->regs);
  return v;
}

static bool on_write(void* user, uint8_t data) {
  chip_t* c = user;
  if (c->first) {
    c->first = false;
    c->ptr = data;
    return true;
  }
  uint8_t reg = c->ptr;
  if (reg == GPIOA) reg = OLATA;  // GPIO에 쓰면 출력 래치에
  if (reg == GPIOB) reg = OLATB;
  if (reg < sizeof c->regs) c->regs[reg] = data;
  c->ptr = (uint8_t)((c->ptr + 1) % sizeof c->regs);
  apply_pins(c);
  return true;
}

static void on_disconnect(void* user) { (void)user; }

void chip_init(void) {
  chip_t* c = calloc(1, sizeof(chip_t));
  const char* names[16] = {"GPA0", "GPA1", "GPA2", "GPA3", "GPA4", "GPA5", "GPA6", "GPA7",
                           "GPB0", "GPB1", "GPB2", "GPB3", "GPB4", "GPB5", "GPB6", "GPB7"};
  for (int i = 0; i < 16; ++i) c->pins[i] = pin_init(names[i], INPUT);
  c->regs[IODIRA] = 0xFF;  // 켜질 때 모두 입력
  c->regs[IODIRB] = 0xFF;
  c->address = attr_read(attr_init("address", 0x20));
  apply_pins(c);
  const i2c_config_t cfg = {
      .user_data = c,
      .address = c->address,
      .scl = pin_init("SCL", INPUT),
      .sda = pin_init("SDA", INPUT),
      .connect = on_connect,
      .read = on_read,
      .write = on_write,
      .disconnect = on_disconnect,
  };
  i2c_init(&cfg);
}

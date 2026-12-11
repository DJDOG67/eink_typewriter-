# Wokwi 가짜 칩 빌드 (clang + wasi-libc). 결과물 .wasm 은 저장소에 함께 넣는다.
#   Ubuntu: apt install clang lld wasi-libc
CC      ?= clang
SYSROOT ?= /usr
CFLAGS  = --target=wasm32-unknown-wasi -std=c11 --sysroot=$(SYSROOT) -isystem $(SYSROOT)/include/wasm32-wasi \
          -L$(SYSROOT)/lib/wasm32-wasi -nostartfiles -Wl,--import-memory -Wl,--export-table -Wl,--no-entry \
          -O2 -Wall -Werror -Wno-unused-function

CHIPS = chips/mcp23017.chip.wasm chips/it8951.chip.wasm

all: $(CHIPS)

chips/%.chip.wasm: chips/%.chip.c chips/wokwi-api.h
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(CHIPS)

.PHONY: all clean

#!/usr/bin/env python3
"""diagram.json(가상 회로)과 docs/hardware/pinout.md 표가 firmware/src/pins.hpp 와 같은 핀을 쓰는지 확인한다."""
import json
import re
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[2]
pins = dict(re.findall(r"k(\w+) = (\d+)", (root / "firmware/src/pins.hpp").read_text()))
pins = {k: int(v) for k, v in pins.items()}

# 각 기능이 diagram에서 닿아야 하는 부품 핀
expect = {
    "Sck": ["epd:SCK", "sd:SCK"], "Mosi": ["epd:MOSI", "sd:DI"], "Miso": ["epd:MISO", "sd:DO"],
    "EpdCs": ["epd:CS"], "EpdHrdy": ["epd:HRDY"], "EpdRst": ["epd:RST"], "SdCs": ["sd:CS"],
    "Sda": ["rtc:SDA", "keys_cols:SDA", "keys_rows:SDA"], "Scl": ["rtc:SCL", "keys_cols:SCL", "keys_rows:SCL"],
    "Lever": ["lever:1.l"], "SelA": ["sel_draft:2"], "SelB": ["sel_archive:2"], "Cover": ["cover:2"],
    "Bell": ["led_bell:A"], "Trip": ["led_trip:A"], "Odo": ["led_odo:A"],
}
d = json.loads((root / "firmware/diagram.json").read_text())
links = {(a, b) for a, b, *_ in d["connections"]} | {(b, a) for a, b, *_ in d["connections"]}
errors = []
for name, targets in expect.items():
    gpio = pins[name]
    for t in targets:
        if (f"esp:{gpio}", t) not in links:
            errors.append(f"diagram: {t} 가 esp:{gpio} ({name}) 에 연결되어 있지 않음")

pinout = root / "docs/hardware/pinout.md"
if pinout.exists():
    text = pinout.read_text()
    for name, gpio in pins.items():
        tag = f"`{name}`"
        m = re.search(r"\|[^|\n]*" + re.escape(tag) + r"[^|\n]*\|\s*(\d+)\s*\|", text)
        if not m:
            errors.append(f"pinout.md: {tag} 행이 없음")
        elif int(m.group(1)) != gpio:
            errors.append(f"pinout.md: {tag} 는 GPIO {m.group(1)} 인데 pins.hpp 는 {gpio}")

if errors:
    print("\n".join(errors))
    sys.exit(1)
print(f"ok: {len(expect)} 기능, pinout.md {'확인' if pinout.exists() else '없음(건너뜀)'}")

"""Export only the indexed calibration coordinates from a stock ESP8266 dump."""

import argparse
from hashlib import sha256
import json
from pathlib import Path

FLASH_SIZE = 0x400000
EEPROM_ADDRESS = 0x3FB000
STOCK_MARKERS = {65: ord("a"), 76: ord("a"), 143: ord("a"), 150: 244, 1151: 244}


def export_map(dump: Path, expected_leds: int) -> dict:
    image = dump.read_bytes()
    if len(image) != FLASH_SIZE or image[0] != 0xE9:
        raise ValueError("Expected a complete 4 MiB ESP8266 flash image")
    eeprom = image[EEPROM_ADDRESS : EEPROM_ADDRESS + 2048]
    if any(eeprom[offset] != marker for offset, marker in STOCK_MARKERS.items()):
        raise ValueError("Stock GyverTwink v1.2 EEPROM markers do not match")
    count = int.from_bytes(eeprom[66:68], "little")
    if not 1 <= count <= 500 or count != expected_leds:
        raise ValueError("Unexpected LED count")

    raw = eeprom[151 : 151 + count * 2]
    points = list(zip(raw[0::2], raw[1::2], strict=True))
    min_y, max_y, min_x, max_x, width, height = eeprom[144:150]
    x, y = zip(*points, strict=True)
    if (
        (min(x), max(x), min(y), max(y)) != (min_x, max_x, min_y, max_y)
        or (max_x - min_x, max_y - min_y) != (width, height)
        or not width
        or not height
    ):
        raise ValueError("Coordinates do not match the original stored bounds")
    return {
        "format": "gyvertwink-stock-v1.2-eeprom",
        "flash_sha256": sha256(image).hexdigest(),
        "led_count": count,
        "bounds": {"min_x": min_x, "max_x": max_x, "min_y": min_y, "max_y": max_y},
        "points": points,
    }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dump", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--leds", type=int, required=True)
    args = parser.parse_args()
    result = export_map(args.dump, args.leds)
    with args.output.open("x", encoding="utf-8") as output:
        json.dump(result, output, separators=(",", ":"))
        output.write("\n")
    print(f"Exported and validated {result['led_count']} indexed coordinates")


if __name__ == "__main__":
    main()

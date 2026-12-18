#!/bin/sh
# Renders the OLED screens on the PC in both languages and combines them into
# out/overview_en.png and out/overview_de.png (needs g++, Python with Pillow,
# and the Adafruit GFX library: run "pio run" once, or set GFX to its folder).
cd "$(dirname "$0")" || exit 1
GFX="${GFX:-../../.pio/libdeps/esp32dev/Adafruit GFX Library}"
mkdir -p out/en out/de
g++ -std=c++17 -O1 -DARDUINO=100 -Imock -I../../include -I"$GFX" \
    ui_preview.cpp ../../src/ui_draw.cpp ../../src/texts.cpp "$GFX/Adafruit_GFX.cpp" -o ui_preview.exe || exit 1
./ui_preview.exe en || exit 1
./ui_preview.exe de || exit 1
python sheet.py out/en out/overview_en.png || exit 1
python sheet.py out/de out/overview_de.png

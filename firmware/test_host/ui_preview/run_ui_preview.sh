#!/bin/sh
# Renders the OLED screens on the PC (needs g++ and one "pio run" for the libraries).
cd "$(dirname "$0")" || exit 1
GFX="../../.pio/libdeps/esp32dev/Adafruit GFX Library"
mkdir -p out
g++ -std=c++17 -O1 -DARDUINO=100 -Imock -I../../include -I"$GFX" \
    ui_preview.cpp ../../src/ui_draw.cpp "$GFX/Adafruit_GFX.cpp" -o ui_preview.exe || exit 1
./ui_preview.exe

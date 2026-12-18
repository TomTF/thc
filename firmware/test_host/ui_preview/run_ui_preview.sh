#!/bin/sh
# Rendert die OLED-Bildschirme am PC (braucht g++ und einmal "pio run" für die Bibliotheken).
cd "$(dirname "$0")" || exit 1
GFX="../../.pio/libdeps/esp32dev/Adafruit GFX Library"
mkdir -p out
g++ -std=c++17 -O1 -DARDUINO=100 -Imock -I../../include -I"$GFX" \
    ui_preview.cpp ../../src/ui_draw.cpp "$GFX/Adafruit_GFX.cpp" -o ui_preview.exe || exit 1
./ui_preview.exe

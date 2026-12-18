#!/bin/sh
# PC-Simulationstest der THC-Firmware. Braucht nur einen C++-Compiler (g++).
cd "$(dirname "$0")" || exit 1
g++ -std=c++17 -O1 -Wall -Wno-unused-function -Imock -I../include \
    test_main.cpp ../src/step_engine.cpp ../src/thc_controller.cpp -o thc_sim.exe || exit 1
./thc_sim.exe || exit 1
g++ -std=c++17 -O1 -Wall -Imock -I../include \
    test_remote.cpp ../src/remote.cpp -o remote_test.exe || exit 1
./remote_test.exe

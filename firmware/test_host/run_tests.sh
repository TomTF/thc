#!/bin/sh
# PC simulation test of the THC firmware. Needs only a C++ compiler (g++).
# Extra compiler flags via FLAGS, e.g. FLAGS=-DTHC_DEFAULT_LANG=de sh run_tests.sh
cd "$(dirname "$0")" || exit 1
g++ $FLAGS -std=c++17 -O1 -Wall -Wno-unused-function -Imock -I../include \
    test_main.cpp ../src/step_engine.cpp ../src/thc_controller.cpp ../src/texts.cpp -o thc_sim.exe || exit 1
./thc_sim.exe || exit 1
g++ $FLAGS -std=c++17 -O1 -Wall -Imock -I../include \
    test_remote.cpp ../src/remote.cpp ../src/texts.cpp -o remote_test.exe || exit 1
./remote_test.exe || exit 1
g++ $FLAGS -std=c++17 -O1 -Wall -I../include \
    test_texts.cpp ../src/texts.cpp ../src/console.cpp -o texts_test.exe || exit 1
./texts_test.exe

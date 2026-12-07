#!/bin/sh
# Нужен Xcode CLT и cmake:  xcode-select --install ; brew install cmake
set -e
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
echo "Готово: ./build/WineDeck"

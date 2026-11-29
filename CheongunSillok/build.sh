#!/usr/bin/env bash
set -euo pipefail

CXX="${CXX:-x86_64-w64-mingw32-g++}"
WINDRES="${WINDRES:-x86_64-w64-mingw32-windres}"

mkdir -p build

echo "[1/2] Windows 리소스(매니페스트) 컴파일 중..."
"${WINDRES}" resources/resource.rc -O coff -o build/resource.res

echo "[2/2] 청운실록(CheongunSillok.exe) 정적 크로스 컴파일 중..."
"${CXX}" -std=c++17 -O2 -Wall -Wextra \
  -municode -mwindows -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0601 \
  -static -static-libgcc -static-libstdc++ \
  -Iinclude \
  src/main.cpp \
  src/storage.cpp \
  src/nfc_reader.cpp \
  src/app_gui.cpp \
  build/resource.res \
  -lwinscard -lcomctl32 -lcomdlg32 -lgdi32 -luser32 -lole32 \
  -o build/CheongunSillok.exe

echo "[완료] 빌드 성공: build/CheongunSillok.exe"

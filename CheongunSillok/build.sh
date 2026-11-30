#!/usr/bin/env bash
set -euo pipefail

CXX="${CXX:-x86_64-w64-mingw32-g++}"
WINDRES="${WINDRES:-x86_64-w64-mingw32-windres}"

if [ ! -f "third_party/imgui/imgui.cpp" ] || [ ! -f "resources/font.ttf" ]; then
  chmod +x scripts/fetch_deps.sh
  ./scripts/fetch_deps.sh
fi

mkdir -p build

echo "[1/2] 리소스(매니페스트 + 내장 한글 폰트) 컴파일 중..."
"${WINDRES}" resources/resource.rc -O coff -o build/resource.res

MODULE_SRCS=$(find modules -name "*.cpp" | sort)

echo "[2/2] 청운실록 v3.0 (CheongunSillok.exe) 정적 크로스 컴파일 중..."
"${CXX}" -std=c++17 -O2 -Wall -Wextra \
  -DCHEONGUN_HAS_IMGUI=1 -municode -mwindows -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0601 \
  -static -static-libgcc -static-libstdc++ \
  -I. -Ithird_party/imgui -Ithird_party/imgui/backends \
  src/main.cpp \
  engine/logger.cpp \
  engine/theme.cpp \
  engine/ui_kit.cpp \
  engine/app.cpp \
  ${MODULE_SRCS} \
  third_party/imgui/imgui.cpp \
  third_party/imgui/imgui_draw.cpp \
  third_party/imgui/imgui_tables.cpp \
  third_party/imgui/imgui_widgets.cpp \
  third_party/imgui/backends/imgui_impl_win32.cpp \
  third_party/imgui/backends/imgui_impl_opengl2.cpp \
  build/resource.res \
  -lopengl32 -lgdi32 -luser32 -lshell32 -ldwmapi \
  -o build/CheongunSillok.exe

echo "[완료] 빌드 성공: build/CheongunSillok.exe"

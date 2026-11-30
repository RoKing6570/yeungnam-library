#!/usr/bin/env bash
set -euo pipefail

IMGUI_VER="v1.91.6"
IMGUI_DIR="third_party/imgui"
FONT_OUT="resources/font.ttf"

if [ ! -f "${IMGUI_DIR}/imgui.cpp" ]; then
  echo "[1/2] Dear ImGui ${IMGUI_VER} 다운로드 중..."
  mkdir -p "${IMGUI_DIR}/backends"
  BASE_URL="https://raw.githubusercontent.com/ocornut/imgui/${IMGUI_VER}"
  for f in imconfig.h imgui.h imgui_internal.h imstb_rectpack.h imstb_textedit.h imstb_truetype.h \
           imgui.cpp imgui_draw.cpp imgui_tables.cpp imgui_widgets.cpp; do
    curl -fsSL "${BASE_URL}/${f}" -o "${IMGUI_DIR}/${f}"
  done
  for f in imgui_impl_win32.h imgui_impl_win32.cpp imgui_impl_opengl2.h imgui_impl_opengl2.cpp; do
    curl -fsSL "${BASE_URL}/backends/${f}" -o "${IMGUI_DIR}/backends/${f}"
  done
fi

if [ ! -f "${FONT_OUT}" ]; then
  echo "[2/2] 내장 한글 폰트(NanumGothic) 다운로드 중..."
  mkdir -p resources
  curl -fsSL "https://raw.githubusercontent.com/google/fonts/main/ofl/nanumgothic/NanumGothic-Regular.ttf" -o "${FONT_OUT}"
fi

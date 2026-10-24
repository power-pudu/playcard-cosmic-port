# Cross-compile for 64-bit Windows from Linux or macOS.
# Works with GNU MinGW-w64 (apt install mingw-w64 / brew install mingw-w64)
# and with LLVM-MinGW (https://github.com/mstorsjo/llvm-mingw); the clang
# driver is preferred when both are on PATH.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(COSMIC_MINGW_TRIPLE x86_64-w64-mingw32 CACHE STRING "MinGW target triple")

find_program(_mingw_clang ${COSMIC_MINGW_TRIPLE}-clang)
if(_mingw_clang)
  set(CMAKE_C_COMPILER ${COSMIC_MINGW_TRIPLE}-clang)
  set(CMAKE_CXX_COMPILER ${COSMIC_MINGW_TRIPLE}-clang++)
else()
  set(CMAKE_C_COMPILER ${COSMIC_MINGW_TRIPLE}-gcc)
  set(CMAKE_CXX_COMPILER ${COSMIC_MINGW_TRIPLE}-g++)
endif()
set(CMAKE_RC_COMPILER ${COSMIC_MINGW_TRIPLE}-windres)

set(CMAKE_FIND_ROOT_PATH /usr/${COSMIC_MINGW_TRIPLE} /usr/local/${COSMIC_MINGW_TRIPLE})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

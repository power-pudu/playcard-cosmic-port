# Cross-compile for 64-bit ARM Linux (e.g. Raspberry Pi 4/5, Steam Deck-class ARM SBCs).
# Debian/Ubuntu: apt install g++-aarch64-linux-gnu and a matching arm64 sysroot
# with the SDL3 build dependencies (libx11-dev:arm64, libwayland-dev:arm64,
# libasound2-dev:arm64 / libpulse-dev:arm64, ...). Point COSMIC_SYSROOT at it.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_C_COMPILER aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-linux-gnu-g++)

set(COSMIC_SYSROOT "" CACHE PATH "Optional target sysroot")
if(COSMIC_SYSROOT)
  set(CMAKE_SYSROOT ${COSMIC_SYSROOT})
  set(ENV{PKG_CONFIG_SYSROOT_DIR} ${COSMIC_SYSROOT})
  set(ENV{PKG_CONFIG_LIBDIR} "${COSMIC_SYSROOT}/usr/lib/aarch64-linux-gnu/pkgconfig:${COSMIC_SYSROOT}/usr/share/pkgconfig")
endif()
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

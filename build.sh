#!/usr/bin/env bash

echo "Building the Wayland Handmade program..."
# Compile the xdg shell protocol with C compiler first, otherwise linking will fail
clang -c protocols/xdg-shell-protocol.c -o build/xdg-shell-protocol.o
clang++ \
  -g \
  -o build/program \
  -lwayland-client \
  src/wayland_handmade.cpp \
  build/xdg-shell-protocol.o
echo "Build complete. Executable is located at build/program"


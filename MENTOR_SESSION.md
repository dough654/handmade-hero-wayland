# Mentor Session: Handmade Hero (Linux/Wayland Port)
Last Updated: 2026-01-06

## Current Goal
Port Handmade Hero's Windows platform layer to Linux/Wayland, following Casey Muratori's episode structure as closely as possible.

## Context
- User is experienced programmer (15+ years) but new to C/C++
- Running Hyprland on Arch Linux (Wayland compositor)
- Following along with Casey's Handmade Hero streams
- Translating Win32 concepts to Linux/Wayland equivalents

## Plan
- [x] Establish build setup (episode ~1)
- [x] Open a Wayland window (episodes ~2-4 equivalent)
- [x] Get pixels on screen via software rendering (wl_shm)
- [ ] Handle keyboard/mouse input <-- NEXT
- [ ] Set up audio (ALSA or PipeWire)
- [ ] Implement timing/frame pacing

## Key Decisions
- Wayland over X11: Modern, native to their compositor, better long-term investment
- Keep build simple: raw compiler commands for now, Makefile later if needed
- C-style C++: Following Casey's approach, not "modern C++"
- Use `memfd_create` for shared memory buffers (simpler than shm_open)
- Compile protocol .c files with clang (C) separately, link with clang++ (C++) to avoid linkage issues

## Current Context
Successfully displaying an 800x600 white window via Wayland. Core window setup complete:
- Registry binding for wl_compositor, xdg_wm_base, wl_shm
- Surface chain: wl_surface -> xdg_surface -> xdg_toplevel
- Shared memory buffer creation and pixel rendering
- Event loop with configure acknowledgment
- Ping/pong handling to keep compositor happy

**Completed deep-dive code review session (2026-01-06):**
User now has solid understanding of:
- Wayland display connection and registry binding
- XDG shell concepts (wm_base, xdg_surface, xdg_toplevel) and why the layering exists
- Shared memory model: memfd_create, ftruncate, mmap, and how fd handoff works
- wl_shm_pool and wl_buffer as "view" into shared memory
- Surface state model: attach, damage, commit (double-buffered/transactional)
- Event loop: blocking dispatch, flush/wait cycle

Ready for either:
1. Small refactor of wayland_handmade.cpp (user mentioned this earlier)
2. Move on to episode 3 / input handling (wl_seat, wl_keyboard, wl_pointer)

## Notes
- Win32 -> Wayland is not 1:1; will need to adapt concepts rather than translate code directly
- Wayland protocols needed: wl_compositor, xdg_wm_base (xdg-shell), wl_shm, wl_seat
- Audio is separate from Wayland (ALSA/PipeWire)
- Protocol headers must be generated with `wayland-scanner` from XML in `/usr/share/wayland-protocols/`
- Use `public-code` not `private-code` when generating protocol .c files (avoids hidden visibility)
- Wrap protocol includes in `extern "C" {}` when using from C++

## Build Notes
```bash
# Generate protocol files (one-time)
wayland-scanner client-header /usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml protocols/xdg-shell-client-protocol.h
wayland-scanner public-code /usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml protocols/xdg-shell-protocol.c

# Build
clang -c protocols/xdg-shell-protocol.c -o build/xdg-shell-protocol.o
clang++ -g src/wayland_handmade.cpp build/xdg-shell-protocol.o -o build/program -lwayland-client
```
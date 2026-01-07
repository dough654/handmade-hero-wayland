#include <stdio.h>
#include <wayland-client-core.h>
#include <wayland-client-protocol.h>
#include <string.h>
extern "C" {
  #include "../protocols/xdg-shell-client-protocol.h"
}
#include <sys/mman.h>
#include <unistd.h>

struct wl_compositor *compositor = nullptr;
struct wl_surface *surface = nullptr;
struct wl_shm *shm = nullptr;
struct xdg_wm_base *wm_base = nullptr;

void handle_global(void *, struct wl_registry *registry,
                   uint32_t name, const char *interface,
                   uint32_t version) {
  // printf("Global object: %s (version %d)\n", interface, version);
  if (strcmp(interface, "wl_compositor") == 0) {
    printf("Binding to wl_compositor\n");
    compositor = (struct wl_compositor*) wl_registry_bind(registry, name, &wl_compositor_interface, version);
  }
  if (strcmp(interface, "xdg_wm_base") == 0) {
    printf("Binding to xdg_wm_base\n");
    wm_base = (struct xdg_wm_base*) wl_registry_bind(registry, name, &xdg_wm_base_interface, version);
  }
  if (strcmp(interface, "wl_shm") == 0) {
    printf("Binding to wl_shm\n");
    shm = (struct wl_shm*) wl_registry_bind(registry, name, &wl_shm_interface, version);
  }
}

void handle_global_remove(void *, struct wl_registry *,
                          uint32_t name) {
  printf("Global object removed: %d\n", name);
}

void xdg_surface_handle_configure(void *,
                             struct xdg_surface *xdg_surface,
                             uint32_t serial) {
  printf("xdg_surface configured with serial %u\n", serial);
  // Acknowledge the configure event
  xdg_surface_ack_configure(xdg_surface, serial);
  wl_surface_commit(surface);
}

void xdg_wm_base_handle_ping(void *,
                            struct xdg_wm_base *wm_base,
                            uint32_t serial) {
  printf("Received ping with serial %u, sending pong\n", serial);
  xdg_wm_base_pong(wm_base, serial);
}

int main () {
  // Connect to the Wayland display
  struct wl_display *display = wl_display_connect(nullptr);
  if (!display) {
    fprintf(stderr, "Failed to connect to Wayland display\n");
    return 1;
  }
  printf("Connected to Wayland display\n");

  // Get the registry and set up listeners
  struct wl_registry *registry = wl_display_get_registry(display);
  struct wl_registry_listener registry_listener = {
    .global = handle_global,
    .global_remove = handle_global_remove,
  };

  wl_registry_add_listener(registry, &registry_listener, nullptr);

  // Wait for all registry events to fire
  wl_display_roundtrip(display);

  // Create the wayland surface. This can't be displayed on it's own, we need 
  // to set up the xdg_surface and toplevel first. xdg is a protcol extension
  // that provides window management features like resizing, moving, titlebars, etc.
  // This is the defacto standard for Wayland window management and most compositors
  // support it.
  surface = wl_compositor_create_surface(compositor);
  // Create the xdg_surface from the wl_surface
  struct xdg_surface *xdg_surface = xdg_wm_base_get_xdg_surface(wm_base, surface);
  // Tell the xdg_surface to be a toplevel window
  struct xdg_toplevel *toplevel = xdg_surface_get_toplevel(xdg_surface);
  // Set the window title
  xdg_toplevel_set_title(toplevel, "Wayland Handmade Window");

  // Set up the configure event listener, once we dispatch the outgoing requests
  // in our loop, we'll get the first configure event. Right now, all we're doing
  // is just immediately acknowledging it and commiting the surface.
  struct xdg_surface_listener xdg_surface_listener = {
    .configure = xdg_surface_handle_configure,
  };
  xdg_surface_add_listener(xdg_surface, &xdg_surface_listener, nullptr);

  // Set up the ping-pong communication for the wm_base. This is used by the compositor
  // to check if the client is still alive. We'll use our callback to respond to the pings.
  // So our window doesn't get grayed our or closed by the compositor.
  struct xdg_wm_base_listener wm_base_listener = {
    .ping = xdg_wm_base_handle_ping,
  };
  xdg_wm_base_add_listener(wm_base, &wm_base_listener, nullptr);

  // Calculate the buffer size for 800x600 ARGB8888 format 
  // This format requires 4 bytes per pixel. So our stride (bytes per row)
  // is width * 4, and total size is stride * height.
  int width = 800;
  int height = 600;
  int stride = width * 4;
  int size = stride * height;

  // Create anonymous shared memory file. This is like creating a file
  // on disk, but it lives in memory and is automatically cleaned up.
  int fd = memfd_create("buffer", 0);
  // We then make sure the file is the right size. This will automaticlaly
  // be zeroed out with the new size.
  ftruncate(fd, size);

  // Map the file into our own process' memory space so we can write pixel data to it.
  // Flags mean we can read and write to the file in meory, and MAP_SHARED means that
  // changes will take effect for other processes (like the Wayland compositor) that map the same file.
  void *data = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

 // Create a Wayland shm pool from our file descriptor. This tells the Wayland compositor
  // that we have a block of shared memory it can use for buffers.
  struct wl_shm_pool *pool = wl_shm_create_pool(shm, fd, size);

  // Create a buffer from the pool. This represents a 2D array of pixels
  // that we can attach to our surface for display. We tell it to use the pool 
  // with offset 0, our desired width and height, the stride (bytes per row),
  // and the pixel format (ARGB8888 in this case).
  struct wl_buffer *buffer = wl_shm_pool_create_buffer(
      pool,
      0,              // offset in pool
      width, height,  // dimensions
      stride,         // bytes per row
      WL_SHM_FORMAT_ARGB8888  // pixel format
  );

  // Done with pool - buffer keeps reference to the memory
  wl_shm_pool_destroy(pool);
  close(fd);  // can close fd after pool is created

  // Fill our buffer with white (ARGB: 0xFFFFFFFF)
  // Buffer is stored as basically a flat array of 32 bit pixels (4 bytes)
  // The buffer knows the stride and width, so it knows when to wrap to the next row.
  uint32_t *pixels = (uint32_t *)data;
  for (int i = 0; i < width * height; i++) {
      pixels[i] = 0xFFFFFFFF;  // white
  }

  // Attach the buffer to the surface and commit it for display
  wl_surface_attach(surface, buffer, 0, 0);
  // Mark the entire surface as needing to be redrawn. This tells the compositor
  // that the whole area of the surface has changed and needs to be updated. We could 
  // optimize this by only marking regions that actually changed.
  wl_surface_damage_buffer(surface, 0, 0, width, height);  // mark entire surface as needing redraw

  // Commit the surface to apply the changes and request a redraw
  wl_surface_commit(surface);

  // Setup the event loop, calling wl_display_dispatch endlessly
  // This will do two things:
  // 1. Send any outgoing requests to the Wayland compositor (like our surface creation)
  // 2. Wait for and dispatch incoming events from the compositor (like configure events)
  // While there is nothing to process, it will block until new events arrive. So the 
  // loop will effectively sleep when idle, saving CPU.
  bool running = true;
  while (running) {
    wl_display_dispatch(display);
  }

  // TODO: Unreachable right now
  wl_display_disconnect(display);
  return 0;
}


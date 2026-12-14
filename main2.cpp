#include <sys/mman.h>
#include <unistd.h>

#include "xdg-shell-client-protocol.h"

import std;

#define NON_COPYABLE_NON_MOVABLE(ClassName)                                    \
  ClassName(const ClassName &) = delete;                                       \
  ClassName &operator=(const ClassName &) = delete;                            \
  ClassName(ClassName &&) = delete;                                            \
  ClassName &operator=(ClassName &&) = delete

struct app_state
{
  struct wl_display *display = nullptr;
  struct wl_registry *registry = nullptr;
  struct wl_compositor *compositor = nullptr;
  struct wl_shm *shm = nullptr;
  struct xdg_wm_base *wm_base = nullptr;
  struct wl_surface *surface = nullptr;
  struct xdg_surface *xdg_surface = nullptr;
  struct xdg_toplevel *xdg_toplevel = nullptr;
  bool running = true;
};

/* --- Buffer Release Listener --- */
static void buffer_release(void *data, struct wl_buffer *wl_buffer)
{
  wl_buffer_destroy(wl_buffer);
}
static const struct wl_buffer_listener buffer_listener = {
    .release = buffer_release,
};

/* --- Shared Memory Buffer Helper --- */
static struct wl_buffer *create_shm_buffer(struct wl_shm *shm, int width,
                                           int height)
{
  int stride = width * 4;
  int size = stride * height;

  int fd = memfd_create("wl-shm-buffer", MFD_CLOEXEC);
  if (fd < 0)
    return nullptr;

  if (ftruncate(fd, size) < 0)
  {
    close(fd);
    return nullptr;
  }

  uint32_t *data = static_cast<uint32_t *>(
      mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0));
  if (data == MAP_FAILED)
  {
    close(fd);
    return nullptr;
  }

  for (int i = 0; i < width * height; ++i)
  {
    data[i] = 0xFF2B579A; /* ARGB8888: solid blue */
  }
  munmap(data, size);

  struct wl_shm_pool *pool = wl_shm_create_pool(shm, fd, size);
  struct wl_buffer *buffer = wl_shm_pool_create_buffer(
      pool, 0, width, height, stride, WL_SHM_FORMAT_ARGB8888);
  wl_shm_pool_destroy(pool);
  close(fd);

  wl_buffer_add_listener(buffer, &buffer_listener, nullptr);
  return buffer;
}

/* --- XDG Shell Listeners --- */
static void xdg_wm_base_ping(void *data, struct xdg_wm_base *wm_base,
                             uint32_t serial)
{
  xdg_wm_base_pong(wm_base, serial);
}
static const struct xdg_wm_base_listener wm_base_listener = {
    .ping = xdg_wm_base_ping,
};

static void xdg_surface_configure(void *data, struct xdg_surface *xdg_surface,
                                  uint32_t serial)
{
  struct app_state *state = static_cast<app_state *>(data);
  xdg_surface_ack_configure(xdg_surface, serial);

  /* Attach a buffer and commit ONLY after acking configure */
  struct wl_buffer *buffer = create_shm_buffer(state->shm, 400, 300);
  if (buffer)
  {
    wl_surface_attach(state->surface, buffer, 0, 0);
    wl_surface_commit(state->surface);
  }
}
static const struct xdg_surface_listener xdg_surface_listener = {
    .configure = xdg_surface_configure,
};

static void xdg_toplevel_configure(void *data, struct xdg_toplevel *toplevel,
                                   int32_t width, int32_t height,
                                   struct wl_array *states)
{
}
static void xdg_toplevel_close(void *data, struct xdg_toplevel *toplevel)
{
  struct app_state *state = static_cast<app_state *>(data);
  state->running = false;
}
static const struct xdg_toplevel_listener xdg_toplevel_listener = {
    .configure = xdg_toplevel_configure,
    .close = xdg_toplevel_close,
};

/* --- Registry Listener --- */
static void registry_global(void *data, struct wl_registry *registry,
                            uint32_t name, const char *interface,
                            uint32_t version)
{
  struct app_state *state = static_cast<app_state *>(data);
  if (std::strcmp(interface, wl_compositor_interface.name) == 0)
  {
    state->compositor = static_cast<wl_compositor *>(
        wl_registry_bind(registry, name, &wl_compositor_interface, 4));
  }
  else if (std::strcmp(interface, wl_shm_interface.name) == 0)
  {
    state->shm = static_cast<wl_shm *>(
        wl_registry_bind(registry, name, &wl_shm_interface, 1));
  }
  else if (std::strcmp(interface, xdg_wm_base_interface.name) == 0)
  {
    state->wm_base = static_cast<xdg_wm_base *>(
        wl_registry_bind(registry, name, &xdg_wm_base_interface, 1));
    xdg_wm_base_add_listener(state->wm_base, &wm_base_listener, state);
  }
}
static void registry_global_remove(void *data, struct wl_registry *registry,
                                   uint32_t name)
{
}
static const struct wl_registry_listener registry_listener = {
    .global = registry_global,
    .global_remove = registry_global_remove,
};

int main(void)
{
  int exit_code = 0;
  struct app_state state{};

  struct wl_display_deleter_t
  {
    wl_display &display;
    explicit wl_display_deleter_t(wl_display &d) : display{d} {}
    ~wl_display_deleter_t() { wl_display_disconnect(&display); }
    NON_COPYABLE_NON_MOVABLE(wl_display_deleter_t);
  };
  state.display = wl_display_connect(NULL);
  if (!state.display)
  {
    std::println(stderr, "Failed to connect to Wayland display");
    return 1;
  }
  wl_display_deleter_t display_deleter{*state.display};

  state.registry = wl_display_get_registry(state.display);
  wl_registry_add_listener(state.registry, &registry_listener, &state);
  wl_display_roundtrip(state.display);

  if (!state.compositor || !state.shm || !state.wm_base)
  {
    std::println(stderr, "Missing required Wayland globals");
    exit_code = 1;
    goto cleanup;
  }

  /* 2. Create surface and assign the xdg_toplevel role */
  state.surface = wl_compositor_create_surface(state.compositor);
  state.xdg_surface = xdg_wm_base_get_xdg_surface(state.wm_base, state.surface);
  xdg_surface_add_listener(state.xdg_surface, &xdg_surface_listener, &state);

  state.xdg_toplevel = xdg_surface_get_toplevel(state.xdg_surface);
  xdg_toplevel_add_listener(state.xdg_toplevel, &xdg_toplevel_listener, &state);
  xdg_toplevel_set_title(state.xdg_toplevel, "First Wayland Window");

  /* 3. Initial empty commit to trigger the compositor's configure event */
  wl_surface_commit(state.surface);

  /* 4. Main event loop */
  while (state.running && wl_display_dispatch(state.display) != -1)
  {
  }

cleanup:
  if (state.xdg_toplevel)
    xdg_toplevel_destroy(state.xdg_toplevel);
  if (state.xdg_surface)
    xdg_surface_destroy(state.xdg_surface);
  if (state.surface)
    wl_surface_destroy(state.surface);

  if (state.wm_base)
    xdg_wm_base_destroy(state.wm_base);
  if (state.shm)
    wl_shm_destroy(state.shm);
  if (state.compositor)
    wl_compositor_destroy(state.compositor);
  if (state.registry)
    wl_registry_destroy(state.registry);

  return exit_code;
}

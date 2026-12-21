module;
#include "xdg-shell-client-protocol.h"
#include <poll.h>
#include <wayland-client.h>
module starbreaker.wayland_client;
import std;

void HandleFrameDone(void *data, wl_callback *callback, uint32_t time)
{
  WaylandClient *client = static_cast<WaylandClient *>(data);
  wl_callback_destroy(callback);
  client->frame_callback = nullptr;
}

void HandleRegistryGlobal(void *data, wl_registry *registry, uint32_t global_id,
                          const char *protocol, uint32_t version)
{
  WaylandClient &client = *static_cast<WaylandClient *>(data);
  if (std::strcmp(protocol, wl_compositor_interface.name) == 0)
  {
    client.compositor = static_cast<wl_compositor *>(
        wl_registry_bind(registry, global_id, &wl_compositor_interface, 4));
    return;
  }
  if (std::strcmp(protocol, xdg_wm_base_interface.name) == 0)
  {
    client.wm_base = static_cast<xdg_wm_base *>(
        wl_registry_bind(registry, global_id, &xdg_wm_base_interface, 1));
    return;
  }
}

void WaylandClient::RequestSurfaceFrame()
{
  frame_callback = wl_surface_frame(surface);
  static const wl_callback_listener frame_listener{
      .done = HandleFrameDone,
  };
  wl_callback_add_listener(frame_callback, &frame_listener, this);
}

void WaylandClient::Setup()
{
  display = wl_display_connect(nullptr);
  if (not display)
    std::terminate();

  registry = wl_display_get_registry(display);
  static auto registry_global_remove = [](void *data, wl_registry *registry,
                                          uint32_t name) -> void {};
  static const wl_registry_listener registry_listener{
      .global = HandleRegistryGlobal,
      .global_remove = registry_global_remove,
  };
  wl_registry_add_listener(registry, &registry_listener, this);
  wl_display_roundtrip(display);

  if (not compositor || not wm_base)
    std::terminate();
  static auto xdg_wm_base_ping = [](void *data, xdg_wm_base *wm_base,
                                    uint32_t serial) -> void
  { xdg_wm_base_pong(wm_base, serial); };
  static const xdg_wm_base_listener wm_base_listener = {
      .ping = xdg_wm_base_ping,
  };
  xdg_wm_base_add_listener(wm_base, &wm_base_listener, this);

  surface = wl_compositor_create_surface(compositor);
  xdgsurface = xdg_wm_base_get_xdg_surface(wm_base, surface);

  static auto xdg_surface_configure = [](void *data, xdg_surface *xdgsurface,
                                         uint32_t serial) -> void
  {
    xdg_surface_ack_configure(xdgsurface, serial);
    WaylandClient *cleint = static_cast<WaylandClient *>(data);
    cleint->configure_done = true;
  };
  static const xdg_surface_listener xdgsurface_listener = {
      .configure = xdg_surface_configure,
  };
  xdg_surface_add_listener(xdgsurface, &xdgsurface_listener, this);

  toplevel = xdg_surface_get_toplevel(xdgsurface);
  static auto xdg_toplevel_configure = [](void *data, xdg_toplevel *toplevel,
                                          int32_t w, int32_t h,
                                          wl_array *states) -> void
  {
    WaylandClient *app = static_cast<WaylandClient *>(data);
    app->w = w > 0 ? w : app->w;
    app->h = h > 0 ? h : app->h;
  };
  static auto xdg_toplevel_close = [](void *data,
                                      xdg_toplevel *toplevel) -> void
  {
    WaylandClient *client = static_cast<WaylandClient *>(data);
    client->running = false;
  };
  static const xdg_toplevel_listener toplevel_listener = {
      .configure = xdg_toplevel_configure,
      .close = xdg_toplevel_close,
  };
  xdg_toplevel_add_listener(toplevel, &toplevel_listener, this);
  xdg_toplevel_set_title(toplevel, "First Wayland Window");

  wl_surface_commit(surface);
  while (not configure_done && wl_display_dispatch(display) != -1)
  {
  }
}

void WaylandClient::Cleanup()
{
  if (frame_callback)
    wl_callback_destroy(frame_callback);
  if (toplevel)
    xdg_toplevel_destroy(toplevel);
  if (xdgsurface)
    xdg_surface_destroy(xdgsurface);
  if (surface)
    wl_surface_destroy(surface);
  if (wm_base)
    xdg_wm_base_destroy(wm_base);
  if (compositor)
    wl_compositor_destroy(compositor);
  if (registry)
    wl_registry_destroy(registry);
  if (display)
    wl_display_disconnect(display);
}

void WaylandClient::ProcessEvents()
{
  while (wl_display_prepare_read(display) != 0)
    wl_display_dispatch_pending(display);
  wl_display_flush(display);

  std::array<pollfd, 1> poll_items{
      pollfd{.fd = wl_display_get_fd(display), .events = POLLIN}};
  int timeout_ms = frame_callback == nullptr ? 0 : -1;

  if (poll(poll_items.data(), poll_items.size(), timeout_ms) > 0)
    wl_display_read_events(display);
  else
    wl_display_cancel_read(display);

  wl_display_dispatch_pending(display);
}

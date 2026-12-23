module;
#include "fractional-scale-v1-client-protocol.h"
#include "viewporter-client-protocol.h"
#include "xdg-decoration-unstable-v1-client-protocol.h"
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

void SetupXdgWmBase(WaylandClient &self, wl_registry *registry,
                    uint32_t global_id)
{
  self.wm_base = static_cast<xdg_wm_base *>(
      wl_registry_bind(registry, global_id, &xdg_wm_base_interface, 1));
  static auto xdg_wm_base_ping = [](void *data, xdg_wm_base *wm_base,
                                    uint32_t serial) -> void
  { xdg_wm_base_pong(wm_base, serial); };
  static const xdg_wm_base_listener wm_base_listener = {
      .ping = xdg_wm_base_ping,
  };
  xdg_wm_base_add_listener(self.wm_base, &wm_base_listener, &self);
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
    SetupXdgWmBase(client, registry, global_id);
    return;
  }
  if (std::strcmp(protocol, wp_viewporter_interface.name) == 0)
  {
    client.viewporter = static_cast<wp_viewporter *>(
        wl_registry_bind(registry, global_id, &wp_viewporter_interface, 1));
    return;
  }
  if (std::strcmp(protocol, wp_fractional_scale_manager_v1_interface.name) == 0)
  {
    void *bound_protocol = wl_registry_bind(
        registry, global_id, &wp_fractional_scale_manager_v1_interface, 1);
    client.fractional_scale_manager =
        static_cast<wp_fractional_scale_manager_v1 *>(bound_protocol);
    return;
  }
  if (std::strcmp(protocol, zxdg_decoration_manager_v1_interface.name) == 0)
  {
    void *bound_protocol = wl_registry_bind(
        registry, global_id, &zxdg_decoration_manager_v1_interface, 1);
    client.decoration_manager =
        static_cast<zxdg_decoration_manager_v1 *>(bound_protocol);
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

void SetupWlDisplay(WaylandClient &self)
{
  self.display = wl_display_connect(nullptr);
  if (not self.display)
    std::terminate();
}

void SetupWlRegistry(WaylandClient &self)
{
  static auto registry_global_remove = [](void *data, wl_registry *registry,
                                          uint32_t name) -> void {};
  static const wl_registry_listener registry_listener{
      .global = HandleRegistryGlobal,
      .global_remove = registry_global_remove,
  };
  self.registry = wl_display_get_registry(self.display);
  wl_registry_add_listener(self.registry, &registry_listener, &self);
  wl_display_roundtrip(self.display);

  if (not self.compositor || not self.wm_base)
    std::terminate();
}

void SetupXdgSurface(WaylandClient &self)
{
  static auto xdg_surface_configure = [](void *data, xdg_surface *xdgsurface,
                                         uint32_t serial) -> void
  {
    xdg_surface_ack_configure(xdgsurface, serial);
    WaylandClient *client = static_cast<WaylandClient *>(data);
    client->configure_done = true;
  };
  static const xdg_surface_listener xdgsurface_listener = {
      .configure = xdg_surface_configure,
  };
  self.surface = wl_compositor_create_surface(self.compositor);
  self.xdgsurface = xdg_wm_base_get_xdg_surface(self.wm_base, self.surface);
  xdg_surface_add_listener(self.xdgsurface, &xdgsurface_listener, &self);
}

void SetupXdgToplevel(WaylandClient &self)
{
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
  self.toplevel = xdg_surface_get_toplevel(self.xdgsurface);
  xdg_toplevel_add_listener(self.toplevel, &toplevel_listener, &self);
  xdg_toplevel_set_title(self.toplevel, "First Wayland Window");
}

void SetupFractionalScaleAndViewport(WaylandClient &self)
{
  static auto on_preferred_scale =
      [](void *data, wp_fractional_scale_v1 *, uint32_t scale)
  {
    WaylandClient &client = *static_cast<WaylandClient *>(data);
    client.display_scale = static_cast<double>(scale) / 120.0;
    client.scale_done = true;
  };
  static const wp_fractional_scale_v1_listener fractional_scale_listener = {
      .preferred_scale = on_preferred_scale,
  };
  if (not self.fractional_scale_manager || not self.viewporter)
    std::terminate();
  self.viewport = wp_viewporter_get_viewport(self.viewporter, self.surface);
  self.fractional_scale = wp_fractional_scale_manager_v1_get_fractional_scale(
      self.fractional_scale_manager, self.surface);
  wp_fractional_scale_v1_add_listener(self.fractional_scale,
                                      &fractional_scale_listener, &self);
}

void SetupToplevelDecoration(WaylandClient &self)
{
  if (not self.decoration_manager)
    return;
  self.toplevel_decoration = zxdg_decoration_manager_v1_get_toplevel_decoration(
      self.decoration_manager, self.toplevel);
  zxdg_toplevel_decoration_v1_set_mode(
      self.toplevel_decoration, ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE);
}

void WaylandClient::Setup()
{
  SetupWlDisplay(*this);
  SetupWlRegistry(*this);
  SetupXdgSurface(*this);
  SetupXdgToplevel(*this);
  SetupToplevelDecoration(*this);
  SetupFractionalScaleAndViewport(*this);

  wl_surface_commit(surface);
  while (not configure_done || not scale_done)
    if (wl_display_dispatch(display) == -1)
      std::terminate();
}

void CleanupToplevelDecoration(WaylandClient &self)
{
  if (self.toplevel_decoration)
    zxdg_toplevel_decoration_v1_destroy(self.toplevel_decoration);
  self.toplevel_decoration = nullptr;
}

void CleanupFrameCallback(WaylandClient &self)
{
  if (self.frame_callback)
    wl_callback_destroy(self.frame_callback);
  self.frame_callback = nullptr;
}

void CleanupXdgToplevel(WaylandClient &self)
{
  if (self.toplevel)
    xdg_toplevel_destroy(self.toplevel);
  self.toplevel = nullptr;
}

void CleanupXdgSurface(WaylandClient &self)
{
  if (self.xdgsurface)
    xdg_surface_destroy(self.xdgsurface);
  self.xdgsurface = nullptr;

  if (self.surface)
    wl_surface_destroy(self.surface);
  self.surface = nullptr;
}

void CleanupWlRegistry(WaylandClient &self)
{
  if (self.decoration_manager)
    zxdg_decoration_manager_v1_destroy(self.decoration_manager);
  self.decoration_manager = nullptr;

  if (self.fractional_scale_manager)
    wp_fractional_scale_manager_v1_destroy(self.fractional_scale_manager);
  self.fractional_scale_manager = nullptr;

  if (self.viewporter)
    wp_viewporter_destroy(self.viewporter);
  self.viewporter = nullptr;

  if (self.wm_base)
    xdg_wm_base_destroy(self.wm_base);
  self.wm_base = nullptr;

  if (self.compositor)
    wl_compositor_destroy(self.compositor);
  self.compositor = nullptr;

  if (self.registry)
    wl_registry_destroy(self.registry);
  self.registry = nullptr;
}

void CleanupWlDisplay(WaylandClient &self)
{
  if (self.display)
    wl_display_disconnect(self.display);
  self.display = nullptr;
}

void CleanupFractionalScaleAndViewport(WaylandClient &self)
{
  if (self.fractional_scale)
    wp_fractional_scale_v1_destroy(self.fractional_scale);
  self.fractional_scale = nullptr;

  if (self.viewport)
    wp_viewport_destroy(self.viewport);
  self.viewport = nullptr;
}

void WaylandClient::Cleanup()
{
  CleanupFrameCallback(*this);
  CleanupFractionalScaleAndViewport(*this);
  CleanupToplevelDecoration(*this);
  CleanupXdgToplevel(*this);
  CleanupXdgSurface(*this);
  CleanupWlRegistry(*this);
  CleanupWlDisplay(*this);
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

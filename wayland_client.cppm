module;
#include "fractional-scale-v1-client-protocol.h"
#include "viewporter-client-protocol.h"
#include "xdg-decoration-unstable-v1-client-protocol.h"
#include "xdg-shell-client-protocol.h"
#include <wayland-client.h>
export module starbreaker.wayland_client;

export struct WaylandClient
{
  wl_compositor *compositor = nullptr;
  wl_display *display = nullptr;
  wl_registry *registry = nullptr;
  wl_surface *surface = nullptr;

  xdg_toplevel *toplevel = nullptr;
  xdg_surface *xdgsurface = nullptr;
  xdg_wm_base *wm_base = nullptr;

  wp_fractional_scale_manager_v1 *fractional_scale_manager = nullptr;
  wp_fractional_scale_v1 *fractional_scale = nullptr;
  wp_viewporter *viewporter = nullptr;
  wp_viewport *viewport = nullptr;

  zxdg_decoration_manager_v1 *decoration_manager = nullptr;
  zxdg_toplevel_decoration_v1 *toplevel_decoration = nullptr;

  wl_callback *frame_callback = nullptr;

  int w = 640, h = 480;
  double display_scale = 1.0;
  bool configure_done = false, scale_done = false;
  bool running = true;

  void ProcessEvents();
  void RequestSurfaceFrame();

  void Setup();
  void Cleanup();
};

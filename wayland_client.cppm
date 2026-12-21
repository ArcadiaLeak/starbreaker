module;
#include "xdg-shell-client-protocol.h"
#include <wayland-client.h>
export module starbreaker.wayland_client;

export struct WaylandClient
{
  wl_display *display = nullptr;
  wl_registry *registry = nullptr;
  wl_compositor *compositor = nullptr;
  xdg_wm_base *wm_base = nullptr;
  wl_surface *surface = nullptr;
  xdg_surface *xdgsurface = nullptr;
  xdg_toplevel *toplevel = nullptr;
  wl_callback *frame_callback = nullptr;

  int w = 800, h = 600;
  double display_scale = 1.0;
  bool running = true, configure_done = false;

  void ProcessEvents();
  void RequestSurfaceFrame();

  void Setup();
  void Cleanup();
};

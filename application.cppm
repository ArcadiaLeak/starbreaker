module;
#include "xdg-shell-client-protocol.h"
#include <freetype/freetype.h>
#include <harfbuzz/hb.h>
#include <wayland-client.h>
#include <webgpu/webgpu.h>
export module starbreaker.application;

export struct Application
{
  wl_display *display = nullptr;
  wl_registry *registry = nullptr;
  wl_compositor *compositor = nullptr;
  xdg_wm_base *wm_base = nullptr;
  wl_surface *surface = nullptr;
  xdg_surface *xdgsurface = nullptr;
  xdg_toplevel *toplevel = nullptr;
  wl_callback *frame_callback = nullptr;

  WGPUInstance instance = nullptr;
  WGPUSurface wgpu_surface = nullptr;
  WGPUAdapter adapter = nullptr;
  WGPUDevice device = nullptr;
  WGPUQueue queue = nullptr;
  WGPUTextureFormat surface_format = WGPUTextureFormat_Undefined;
  WGPUPresentMode present_mode = WGPUPresentMode_Fifo;

  int w = 800, h = 600;
  double display_scale = 1.0;

  int configured_w = 0, configured_h = 0;
  bool running = true, configured = false;

  FT_Library ftlibrary = nullptr;
  hb_font_t *hbfont = nullptr;

  void HandleRegistryGlobal(wl_registry *registry, uint32_t global_id,
                            const char *protocol, uint32_t version);

  void Run();

  void SetupWayland();
  void SetupWgpu();
  void SetupFreetypeAndHarfbuzz();

  void FindSurfaceFormat(const WGPUSurfaceCapabilities &capabilities);
  void FindPresentMode(const WGPUSurfaceCapabilities &capabilities);

  void ProcessEvents();
  void ConfigureWgpuSurface();
  void Iterate();

  void CleanupWayland();
  void CleanupWgpu();
  void CleanupFreetypeAndHarfbuzz();
};

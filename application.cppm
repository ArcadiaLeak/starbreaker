module;
#include "xdg-shell-client-protocol.h"
#include <freetype/freetype.h>
#include <harfbuzz/hb.h>
#include <wayland-client.h>
#include <webgpu/webgpu.h>
export module starbreaker.application;
import starbreaker.wayland_client;

export struct Application
{
  WaylandClient wl;

  WGPUInstance instance = nullptr;
  WGPUSurface wgpu_surface = nullptr;
  WGPUAdapter adapter = nullptr;
  WGPUDevice device = nullptr;
  WGPUQueue queue = nullptr;
  WGPUTextureFormat surface_format = WGPUTextureFormat_Undefined;
  WGPUPresentMode present_mode = WGPUPresentMode_Fifo;
  int configured_w = 0, configured_h = 0;

  FT_Library ftlibrary = nullptr;
  hb_font_t *hbfont = nullptr;

  void Run();

  void SetupWgpu();
  void SetupFreetypeAndHarfbuzz();

  void FindSurfaceFormat(const WGPUSurfaceCapabilities &capabilities);
  void FindPresentMode(const WGPUSurfaceCapabilities &capabilities);

  void ConfigureWgpuSurface();
  void Iterate();

  void CleanupWgpu();
  void CleanupFreetypeAndHarfbuzz();
};

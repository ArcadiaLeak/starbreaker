module;
#include "xdg-shell-client-protocol.h"
#include <freetype/freetype.h>
#include <harfbuzz/hb.h>
#include <wayland-client.h>
#include <webgpu/webgpu.h>
export module starbreaker.application;

import starbreaker.wayland_client;
import starbreaker.wgpu_manager;

export struct Application
{
  WaylandClient wl;
  WgpuManager wgpu;

  FT_Library ftlibrary = nullptr;
  hb_font_t *hbfont = nullptr;

  void Run();

  void SetupFreetypeAndHarfbuzz();

  void ConfigureWgpuSurface();
  void Iterate();

  void CleanupFreetypeAndHarfbuzz();
};

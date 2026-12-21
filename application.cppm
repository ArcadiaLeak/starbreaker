export module starbreaker.application;

import starbreaker.font_manager;
import starbreaker.wayland_client;
import starbreaker.wgpu_manager;

export struct Application
{
  WaylandClient wl;
  WgpuManager wgpu;
  FontManager font;

  void Run();
  void Iterate();
};

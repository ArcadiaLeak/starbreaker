module;
#include <wayland-client.h>
#include <webgpu/webgpu.h>
export module starbreaker.wgpu_manager;

export struct WgpuManager
{
  WGPUInstance instance = nullptr;
  WGPUSurface surface = nullptr;
  WGPUAdapter adapter = nullptr;
  WGPUDevice device = nullptr;
  WGPUQueue queue = nullptr;
  WGPUTextureFormat surface_format = WGPUTextureFormat_Undefined;
  WGPUPresentMode present_mode = WGPUPresentMode_Fifo;
  int configured_w = 0, configured_h = 0;

  void Setup(wl_display *wldisplay, wl_surface *wlsurface);
  void Cleanup();
};

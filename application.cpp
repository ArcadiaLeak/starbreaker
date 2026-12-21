module;
#include "xdg-shell-client-protocol.h"
#include <freetype/freetype.h>
#include <freetype/ftglyph.h>
#include <harfbuzz/hb-ft.h>
#include <harfbuzz/hb.h>
#include <unicode/utext.h>
#include <wayland-client.h>
#include <webgpu/webgpu.h>
module starbreaker.application;
import std;

void Application::SetupFreetypeAndHarfbuzz()
{
  FT_Init_FreeType(&ftlibrary);
  FT_Face ftface = nullptr;
  if (FT_New_Face(ftlibrary, "assets/DejaVuSans.ttf", 0, &ftface))
    std::terminate();
  FT_UInt fontdpi = static_cast<FT_UInt>(96.0 * wl.display_scale);
  if (FT_Set_Char_Size(ftface, 0, 10 * 64, fontdpi, fontdpi))
    std::terminate();
  hbfont = hb_ft_font_create_referenced(ftface);
  FT_Done_Face(ftface);
}

void Application::CleanupFreetypeAndHarfbuzz()
{
  if (hbfont)
    hb_font_destroy(hbfont);
  if (ftlibrary)
    FT_Done_FreeType(ftlibrary);
}

void Application::Run()
{
  wl.Setup();
  wgpu.Setup(wl.display, wl.surface);
  SetupFreetypeAndHarfbuzz();

  while (wl.running)
    Iterate();

  CleanupFreetypeAndHarfbuzz();
  wgpu.Cleanup();
  wl.Cleanup();
}

void Application::ConfigureWgpuSurface()
{
  if (wl.w == wgpu.configured_w && wl.h == wgpu.configured_h)
    return;
  WGPUSurfaceConfiguration config{};
  config.device = wgpu.device;
  config.format = wgpu.surface_format;
  config.usage = WGPUTextureUsage_RenderAttachment;
  config.width = static_cast<uint32_t>(wl.w);
  config.height = static_cast<uint32_t>(wl.h);
  config.alphaMode = WGPUCompositeAlphaMode_Auto;
  config.presentMode = wgpu.present_mode;
  wgpuSurfaceConfigure(wgpu.surface, &config);
  wgpu.configured_w = wl.w;
  wgpu.configured_h = wl.h;
}

void Application::Iterate()
{
  wl.ProcessEvents();
  if (wl.frame_callback != nullptr || not wl.running)
    return;
  ConfigureWgpuSurface();

  WGPUSurfaceTexture surface_texture{};
  wgpuSurfaceGetCurrentTexture(wgpu.surface, &surface_texture);
  if (surface_texture.status !=
          WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal &&
      surface_texture.status !=
          WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal)
    return;

  WGPUTextureView view =
      wgpuTextureCreateView(surface_texture.texture, nullptr);
  WGPUCommandEncoder encoder =
      wgpuDeviceCreateCommandEncoder(wgpu.device, nullptr);

  WGPURenderPassColorAttachment color_attachment{};
  color_attachment.view = view;
  color_attachment.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
  color_attachment.loadOp = WGPULoadOp_Clear;
  color_attachment.storeOp = WGPUStoreOp_Store;
  color_attachment.clearValue = {0.08f, 0.08f, 0.10f, 1.0f};
  WGPURenderPassDescriptor render_pass_descriptor{};
  render_pass_descriptor.colorAttachmentCount = 1;
  render_pass_descriptor.colorAttachments = &color_attachment;

  WGPURenderPassEncoder render_pass =
      wgpuCommandEncoderBeginRenderPass(encoder, &render_pass_descriptor);
  wgpuRenderPassEncoderEnd(render_pass);
  wgpuRenderPassEncoderRelease(render_pass);

  WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(encoder, nullptr);
  wgpuQueueSubmit(wgpu.queue, 1, &cmd);
  wgpuSurfacePresent(wgpu.surface);

  wgpuCommandBufferRelease(cmd);
  wgpuCommandEncoderRelease(encoder);
  wgpuTextureViewRelease(view);
  wgpuTextureRelease(surface_texture.texture);

  wl.RequestSurfaceFrame();
}

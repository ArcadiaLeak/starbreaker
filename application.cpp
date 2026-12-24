module;
#include "xdg-shell-client-protocol.h"
#include <dawn/dawn_proc.h>
#include <dawn/native/DawnNative.h>
#include <webgpu/webgpu.h>

#include "include/gpu/graphite/Context.h"
#include "include/gpu/graphite/ContextOptions.h"
#include "include/gpu/graphite/Recorder.h"
#include "include/gpu/graphite/dawn/DawnBackendContext.h"
#include "include/gpu/graphite/dawn/DawnUtils.h"
module starbreaker.application;
import std;

void Application::Run()
{
  wl.Setup();
  dawnProcSetProcs(&dawn::native::GetProcs());
  wgpu.Setup(wl.display, wl.surface);
  font.Setup();

  while (wl.running)
    Iterate();

  font.Cleanup();
  wgpu.Cleanup();
  wl.Cleanup();
}

void ConfigureWgpuSurface(Application &self)
{
  if (self.wl.w == self.wgpu.configured_w &&
      self.wl.h == self.wgpu.configured_h)
    return;
  WGPUSurfaceConfiguration config{};
  config.device = self.wgpu.device;
  config.format = self.wgpu.surface_format;
  config.usage = WGPUTextureUsage_RenderAttachment;
  config.width = static_cast<uint32_t>(self.wl.w);
  config.height = static_cast<uint32_t>(self.wl.h);
  config.alphaMode = WGPUCompositeAlphaMode_Auto;
  config.presentMode = self.wgpu.present_mode;
  wgpuSurfaceConfigure(self.wgpu.surface, &config);
  self.wgpu.configured_w = self.wl.w;
  self.wgpu.configured_h = self.wl.h;
}

void Application::Iterate()
{
  wl.ProcessEvents();
  if (wl.frame_callback != nullptr || not wl.running)
    return;
  ConfigureWgpuSurface(*this);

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

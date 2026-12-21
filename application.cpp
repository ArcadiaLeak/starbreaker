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

void Application::CleanupWgpu()
{
  if (wgpu_surface)
    wgpuSurfaceUnconfigure(wgpu_surface);
  if (queue)
    wgpuQueueRelease(queue);
  if (device)
    wgpuDeviceRelease(device);
  if (adapter)
    wgpuAdapterRelease(adapter);
  if (wgpu_surface)
    wgpuSurfaceRelease(wgpu_surface);
  if (instance)
    wgpuInstanceRelease(instance);
}

void Application::SetupWgpu()
{
  std::array<WGPUInstanceFeatureName, 1> features{
      WGPUInstanceFeatureName_TimedWaitAny};
  WGPUInstanceDescriptor inst_desc{
      .requiredFeatureCount = features.size(),
      .requiredFeatures = features.data(),
  };
  instance = wgpuCreateInstance(&inst_desc);

  WGPUSurfaceSourceWaylandSurface wayland_src = {
      .chain = {.sType = WGPUSType_SurfaceSourceWaylandSurface},
      .display = wl.display,
      .surface = wl.surface,
  };
  WGPUSurfaceDescriptor surf_desc = {
      .nextInChain = &wayland_src.chain,
  };
  wgpu_surface = wgpuInstanceCreateSurface(instance, &surf_desc);

  WGPURequestAdapterOptions adapter_opts{
      .powerPreference = WGPUPowerPreference_HighPerformance,
      .compatibleSurface = wgpu_surface,
  };
  static auto adapter_callback = [](WGPURequestAdapterStatus status,
                                    WGPUAdapter adapter, WGPUStringView,
                                    void *u1, void *) -> void
  {
    if (status != WGPURequestAdapterStatus_Success)
      return;
    WGPUAdapter *out_adapter = static_cast<WGPUAdapter *>(u1);
    *out_adapter = adapter;
  };
  WGPURequestAdapterCallbackInfo adapter_callback_info{
      .mode = WGPUCallbackMode_WaitAnyOnly,
      .callback = adapter_callback,
      .userdata1 = &adapter,
  };
  WGPUFuture adapter_future = wgpuInstanceRequestAdapter(
      instance, &adapter_opts, adapter_callback_info);
  WGPUFutureWaitInfo adapter_wait_info{.future = adapter_future};
  wgpuInstanceWaitAny(instance, 1, &adapter_wait_info, UINT64_MAX);

  WGPUDeviceDescriptor device_descriptor{};
  static auto device_callback = [](WGPURequestDeviceStatus status,
                                   WGPUDevice device, WGPUStringView msg,
                                   void *u1, void *) -> void
  {
    if (status != WGPURequestDeviceStatus_Success)
      return;
    WGPUDevice *out_device = static_cast<WGPUDevice *>(u1);
    *out_device = device;
  };
  WGPURequestDeviceCallbackInfo device_callback_info{
      .mode = WGPUCallbackMode_WaitAnyOnly,
      .callback = device_callback,
      .userdata1 = &device,
  };
  WGPUFuture device_future = wgpuAdapterRequestDevice(
      adapter, &device_descriptor, device_callback_info);
  WGPUFutureWaitInfo device_wait_info{.future = device_future};
  wgpuInstanceWaitAny(instance, 1, &device_wait_info, UINT64_MAX);

  queue = wgpuDeviceGetQueue(device);

  WGPUSurfaceCapabilities capabilities{};
  wgpuSurfaceGetCapabilities(wgpu_surface, adapter, &capabilities);

  FindSurfaceFormat(capabilities);
  FindPresentMode(capabilities);

  wgpuSurfaceCapabilitiesFreeMembers(capabilities);
}

void Application::FindSurfaceFormat(const WGPUSurfaceCapabilities &capabilities)
{
  for (std::size_t i = 0; i < capabilities.formatCount; ++i)
    if (capabilities.formats[i] == WGPUTextureFormat_RGBA8Unorm)
    {
      surface_format = capabilities.formats[i];
      return;
    }
  if (surface_format == WGPUTextureFormat_Undefined)
    std::terminate();
}

void Application::FindPresentMode(const WGPUSurfaceCapabilities &capabilities)
{
  for (std::size_t i = 0; i < capabilities.presentModeCount; ++i)
    if (capabilities.presentModes[i] == WGPUPresentMode_Mailbox)
    {
      present_mode = capabilities.presentModes[i];
      return;
    }
}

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
  SetupWgpu();
  SetupFreetypeAndHarfbuzz();

  while (wl.running)
    Iterate();

  CleanupFreetypeAndHarfbuzz();
  CleanupWgpu();
  wl.Cleanup();
}

void Application::ConfigureWgpuSurface()
{
  if (wl.w == configured_w && wl.h == configured_h)
    return;
  WGPUSurfaceConfiguration config{};
  config.device = device;
  config.format = surface_format;
  config.usage = WGPUTextureUsage_RenderAttachment;
  config.width = static_cast<uint32_t>(wl.w);
  config.height = static_cast<uint32_t>(wl.h);
  config.alphaMode = WGPUCompositeAlphaMode_Auto;
  config.presentMode = present_mode;
  wgpuSurfaceConfigure(wgpu_surface, &config);
  configured_w = wl.w;
  configured_h = wl.h;
}

void Application::Iterate()
{
  wl.ProcessEvents();
  if (wl.frame_callback != nullptr || not wl.running)
    return;
  ConfigureWgpuSurface();

  WGPUSurfaceTexture surface_texture{};
  wgpuSurfaceGetCurrentTexture(wgpu_surface, &surface_texture);
  if (surface_texture.status !=
          WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal &&
      surface_texture.status !=
          WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal)
    return;

  WGPUTextureView view =
      wgpuTextureCreateView(surface_texture.texture, nullptr);
  WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(device, nullptr);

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
  wgpuQueueSubmit(queue, 1, &cmd);
  wgpuSurfacePresent(wgpu_surface);

  wgpuCommandBufferRelease(cmd);
  wgpuCommandEncoderRelease(encoder);
  wgpuTextureViewRelease(view);
  wgpuTextureRelease(surface_texture.texture);

  wl.RequestSurfaceFrame();
}

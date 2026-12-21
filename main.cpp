#include "xdg-shell-client-protocol.h"
#include <freetype/freetype.h>
#include <freetype/ftglyph.h>
#include <harfbuzz/hb-ft.h>
#include <harfbuzz/hb.h>
#include <poll.h>
#include <unicode/utext.h>
#include <wayland-client.h>
#include <webgpu/webgpu.h>

import std;

struct Application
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

static void FrameDone(void *data, wl_callback *callback, uint32_t time)
{
  Application *app = static_cast<Application *>(data);
  wl_callback_destroy(callback);
  app->frame_callback = nullptr;
}
static const wl_callback_listener frame_listener = {
    .done = FrameDone,
};

void Application::HandleRegistryGlobal(wl_registry *registry,
                                       uint32_t global_id, const char *protocol,
                                       uint32_t version)
{
  if (std::strcmp(protocol, wl_compositor_interface.name) == 0)
  {
    compositor = static_cast<wl_compositor *>(
        wl_registry_bind(registry, global_id, &wl_compositor_interface, 4));
    return;
  }
  if (std::strcmp(protocol, xdg_wm_base_interface.name) == 0)
  {
    wm_base = static_cast<xdg_wm_base *>(
        wl_registry_bind(registry, global_id, &xdg_wm_base_interface, 1));
    return;
  }
}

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

void Application::CleanupWayland()
{
  if (frame_callback)
    wl_callback_destroy(frame_callback);
  if (toplevel)
    xdg_toplevel_destroy(toplevel);
  if (xdgsurface)
    xdg_surface_destroy(xdgsurface);
  if (surface)
    wl_surface_destroy(surface);
  if (wm_base)
    xdg_wm_base_destroy(wm_base);
  if (compositor)
    wl_compositor_destroy(compositor);
  if (registry)
    wl_registry_destroy(registry);
  if (display)
    wl_display_disconnect(display);
}

void Application::SetupWayland()
{
  display = wl_display_connect(nullptr);
  if (not display)
    std::terminate();

  registry = wl_display_get_registry(display);
  static auto registry_global = [](void *data, wl_registry *registry,
                                   uint32_t name, const char *interface,
                                   uint32_t version) -> void
  {
    Application *app = static_cast<Application *>(data);
    app->HandleRegistryGlobal(registry, name, interface, version);
  };
  static auto registry_global_remove = [](void *data, wl_registry *registry,
                                          uint32_t name) -> void {};
  static const wl_registry_listener registry_listener{
      .global = registry_global,
      .global_remove = registry_global_remove,
  };
  wl_registry_add_listener(registry, &registry_listener, this);
  wl_display_roundtrip(display);

  if (not compositor || not wm_base)
    std::terminate();
  static auto xdg_wm_base_ping = [](void *data, xdg_wm_base *wm_base,
                                    uint32_t serial) -> void
  { xdg_wm_base_pong(wm_base, serial); };
  static const xdg_wm_base_listener wm_base_listener = {
      .ping = xdg_wm_base_ping,
  };
  xdg_wm_base_add_listener(wm_base, &wm_base_listener, this);

  /* Create surface and assign the xdg_toplevel role */
  surface = wl_compositor_create_surface(compositor);
  xdgsurface = xdg_wm_base_get_xdg_surface(wm_base, surface);

  static auto xdg_surface_configure = [](void *data, xdg_surface *xdgsurface,
                                         uint32_t serial) -> void
  {
    xdg_surface_ack_configure(xdgsurface, serial);
    Application *app = static_cast<Application *>(data);
    app->configured = true;
  };
  static const xdg_surface_listener xdgsurface_listener = {
      .configure = xdg_surface_configure,
  };
  xdg_surface_add_listener(xdgsurface, &xdgsurface_listener, this);

  toplevel = xdg_surface_get_toplevel(xdgsurface);
  static auto xdg_toplevel_configure = [](void *data, xdg_toplevel *toplevel,
                                          int32_t w, int32_t h,
                                          wl_array *states) -> void
  {
    Application *app = static_cast<Application *>(data);
    app->w = w > 0 ? w : app->w;
    app->h = h > 0 ? h : app->h;
  };
  static auto xdg_toplevel_close = [](void *data,
                                      xdg_toplevel *toplevel) -> void
  {
    Application *app = static_cast<Application *>(data);
    app->running = false;
  };
  static const xdg_toplevel_listener toplevel_listener = {
      .configure = xdg_toplevel_configure,
      .close = xdg_toplevel_close,
  };
  xdg_toplevel_add_listener(toplevel, &toplevel_listener, this);
  xdg_toplevel_set_title(toplevel, "First Wayland Window");

  /* Initial empty commit to trigger the compositor's configure event */
  wl_surface_commit(surface);
  while (not configured && wl_display_dispatch(display) != -1)
  {
  }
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
      .display = display,
      .surface = surface,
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
  FT_UInt fontdpi = static_cast<FT_UInt>(96.0 * display_scale);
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
  SetupWayland();
  SetupWgpu();
  SetupFreetypeAndHarfbuzz();

  while (running)
    Iterate();

  CleanupFreetypeAndHarfbuzz();
  CleanupWgpu();
  CleanupWayland();
}

void Application::ProcessEvents()
{
  while (wl_display_prepare_read(display) != 0)
    wl_display_dispatch_pending(display);
  wl_display_flush(display);

  std::array<pollfd, 1> poll_items{
      pollfd{.fd = wl_display_get_fd(display), .events = POLLIN}};
  int timeout_ms = frame_callback == nullptr ? 0 : -1;

  if (poll(poll_items.data(), poll_items.size(), timeout_ms) > 0)
    wl_display_read_events(display);
  else
    wl_display_cancel_read(display);

  wl_display_dispatch_pending(display);
}

void Application::ConfigureWgpuSurface()
{
  if (w == configured_w && h == configured_h)
    return;
  WGPUSurfaceConfiguration config{};
  config.device = device;
  config.format = surface_format;
  config.usage = WGPUTextureUsage_RenderAttachment;
  config.width = static_cast<uint32_t>(w);
  config.height = static_cast<uint32_t>(h);
  config.alphaMode = WGPUCompositeAlphaMode_Auto;
  config.presentMode = present_mode;
  wgpuSurfaceConfigure(wgpu_surface, &config);
  configured_w = w;
  configured_h = h;
}

void Application::Iterate()
{
  ProcessEvents();
  if (frame_callback != nullptr || not running)
    return;
  ConfigureWgpuSurface();

  WGPUSurfaceTexture surface_texture{};
  wgpuSurfaceGetCurrentTexture(wgpu_surface, &surface_texture);
  if (surface_texture.status !=
          WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal &&
      surface_texture.status !=
          WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal)
    return;

  frame_callback = wl_surface_frame(surface);
  wl_callback_add_listener(frame_callback, &frame_listener, this);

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
}

int main(void)
{
  Application app{};
  app.Run();
  return 0;
}

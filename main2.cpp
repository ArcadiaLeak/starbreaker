#include "xdg-shell-client-protocol.h"
#include <poll.h>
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

  WGPUInstance instance = nullptr;
  WGPUSurface wgpu_surface = nullptr;
  WGPUAdapter adapter = nullptr;
  WGPUDevice device = nullptr;
  WGPUQueue queue = nullptr;
  WGPUTextureFormat surface_format = WGPUTextureFormat_Undefined;

  int w = 800, h = 600;
  bool configured = false;
  bool needs_resize = false;
  bool running = true;

  void HandleRegistryGlobal(wl_registry *registry, uint32_t global_id,
                            const char *protocol, uint32_t version);
  void Cleanup();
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

void Application::Cleanup()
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

/* --- XDG Shell Listeners --- */
static void xdg_wm_base_ping(void *data, xdg_wm_base *wm_base, uint32_t serial)
{
  xdg_wm_base_pong(wm_base, serial);
}
static const xdg_wm_base_listener wm_base_listener = {
    .ping = xdg_wm_base_ping,
};

static void xdg_toplevel_configure(void *data, xdg_toplevel *toplevel,
                                   int32_t w, int32_t h, wl_array *states)
{
  Application *state = static_cast<Application *>(data);
  int new_w = w > 0 ? w : 800;
  int new_h = h > 0 ? h : 600;
  if (new_w != state->w || new_h != state->h)
  {
    state->w = new_w;
    state->h = new_h;
    state->needs_resize = true;
  }
}
static void xdg_toplevel_close(void *data, xdg_toplevel *toplevel)
{
  Application *state = static_cast<Application *>(data);
  state->running = false;
}
static const xdg_toplevel_listener toplevel_listener = {
    .configure = xdg_toplevel_configure,
    .close = xdg_toplevel_close,
};

static void configure_wgpu_surface(Application &state)
{
  WGPUSurfaceConfiguration config = {
      .device = state.device,
      .format = state.surface_format,
      .usage = WGPUTextureUsage_RenderAttachment,
      .width = static_cast<uint32_t>(state.w),
      .height = static_cast<uint32_t>(state.h),
      .alphaMode = WGPUCompositeAlphaMode_Auto,
      .presentMode = WGPUPresentMode_Fifo,
  };
  wgpuSurfaceConfigure(state.wgpu_surface, &config);
  state.needs_resize = false;
}

int main(void)
{
  Application app{};
  app.display = wl_display_connect(nullptr);
  if (not app.display)
  {
    std::println(stderr, "Failed to connect to Wayland display");
    return 1;
  }

  app.registry = wl_display_get_registry(app.display);
  auto registry_global = [](void *data, wl_registry *registry, uint32_t name,
                            const char *interface, uint32_t version) -> void
  {
    Application *app = static_cast<Application *>(data);
    app->HandleRegistryGlobal(registry, name, interface, version);
  };
  auto registry_global_remove = [](void *data, wl_registry *registry,
                                   uint32_t name) -> void {};
  const wl_registry_listener registry_listener{
      .global = registry_global,
      .global_remove = registry_global_remove,
  };
  wl_registry_add_listener(app.registry, &registry_listener, &app);
  wl_display_roundtrip(app.display);

  if (!app.compositor || !app.wm_base)
  {
    app.Cleanup();
    std::println(stderr, "Missing required Wayland globals");
    return 1;
  }
  xdg_wm_base_add_listener(app.wm_base, &wm_base_listener, &app);

  /* 2. Create surface and assign the xdg_toplevel role */
  app.surface = wl_compositor_create_surface(app.compositor);
  app.xdgsurface = xdg_wm_base_get_xdg_surface(app.wm_base, app.surface);
  auto xdg_surface_configure = [](void *data, xdg_surface *xdgsurface,
                                  uint32_t serial) -> void
  {
    Application *state = static_cast<Application *>(data);
    xdg_surface_ack_configure(xdgsurface, serial);
    state->configured = true;
  };
  const xdg_surface_listener xdgsurface_listener = {
      .configure = xdg_surface_configure,
  };
  xdg_surface_add_listener(app.xdgsurface, &xdgsurface_listener, &app);

  app.toplevel = xdg_surface_get_toplevel(app.xdgsurface);
  xdg_toplevel_add_listener(app.toplevel, &toplevel_listener, &app);
  xdg_toplevel_set_title(app.toplevel, "First Wayland Window");

  /* 3. Initial empty commit to trigger the compositor's configure event */
  wl_surface_commit(app.surface);
  wl_display_roundtrip(app.display);

  WGPUInstanceDescriptor inst_desc{};
  app.instance = wgpuCreateInstance(&inst_desc);

  WGPUSurfaceSourceWaylandSurface wayland_src = {
      .chain = {.sType = WGPUSType_SurfaceSourceWaylandSurface},
      .display = app.display,
      .surface = app.surface,
  };
  WGPUSurfaceDescriptor surf_desc = {
      .nextInChain = &wayland_src.chain,
  };
  app.wgpu_surface = wgpuInstanceCreateSurface(app.instance, &surf_desc);

  /* Request Adapter */
  struct adapter_req
  {
    WGPUAdapter adapter = nullptr;
    bool done = false;
  } a_req;
  WGPURequestAdapterOptions adapter_opts = {
      .powerPreference = WGPUPowerPreference_HighPerformance,
      .compatibleSurface = app.wgpu_surface,
  };
  wgpuInstanceRequestAdapter(
      app.instance, &adapter_opts,
      {
          .mode = WGPUCallbackMode_AllowProcessEvents,
          .callback =
              [](WGPURequestAdapterStatus status, WGPUAdapter adapter,
                 WGPUStringView msg, void *u1, void *)
          {
            auto *req = static_cast<adapter_req *>(u1);
            if (status == WGPURequestAdapterStatus_Success)
              req->adapter = adapter;
            else
              std::println(stderr, "Adapter error: {}",
                           std::string_view(msg.data, msg.length));
            req->done = true;
          },
          .userdata1 = &a_req,
      });
  while (!a_req.done)
    wgpuInstanceProcessEvents(app.instance);
  app.adapter = a_req.adapter;

  /* Request Device */
  struct device_req
  {
    WGPUDevice device = nullptr;
    bool done = false;
  } d_req;
  WGPUDeviceDescriptor dev_desc{};
  wgpuAdapterRequestDevice(
      app.adapter, &dev_desc,
      {
          .mode = WGPUCallbackMode_AllowProcessEvents,
          .callback =
              [](WGPURequestDeviceStatus status, WGPUDevice device,
                 WGPUStringView msg, void *u1, void *)
          {
            auto *req = static_cast<device_req *>(u1);
            if (status == WGPURequestDeviceStatus_Success)
              req->device = device;
            else
              std::println(stderr, "Device error: {}",
                           std::string_view(msg.data, msg.length));
            req->done = true;
          },
          .userdata1 = &d_req,
      });
  while (!d_req.done)
    wgpuInstanceProcessEvents(app.instance);
  app.device = d_req.device;
  app.queue = wgpuDeviceGetQueue(app.device);

  /* Query preferred surface format and configure swapchain */
  WGPUSurfaceCapabilities caps{};
  wgpuSurfaceGetCapabilities(app.wgpu_surface, app.adapter, &caps);
  app.surface_format = caps.formats[0];
  wgpuSurfaceCapabilitiesFreeMembers(caps);

  configure_wgpu_surface(app);

  /* 4. Main event loop */
  while (app.running)
  {
    /* Process all pending Wayland events without blocking */
    while (wl_display_prepare_read(app.display) != 0)
    {
      wl_display_dispatch_pending(app.display);
    }
    wl_display_flush(app.display);

    pollfd pfd = {.fd = wl_display_get_fd(app.display), .events = POLLIN};
    if (poll(&pfd, 1, 0) > 0)
      wl_display_read_events(app.display);
    else
      wl_display_cancel_read(app.display);

    wl_display_dispatch_pending(app.display);

    if (not app.configured)
      continue;
    if (app.needs_resize)
      configure_wgpu_surface(app);

    WGPUSurfaceTexture surf_tex{};
    wgpuSurfaceGetCurrentTexture(app.wgpu_surface, &surf_tex);
    if (surf_tex.status != WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal &&
        surf_tex.status != WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal)
    {
      app.needs_resize = true;
      continue;
    }

    WGPUTextureView view = wgpuTextureCreateView(surf_tex.texture, nullptr);
    WGPUCommandEncoder encoder =
        wgpuDeviceCreateCommandEncoder(app.device, nullptr);

    WGPURenderPassColorAttachment color_att = {
        .view = view,
        .depthSlice = WGPU_DEPTH_SLICE_UNDEFINED,
        .loadOp = WGPULoadOp_Clear,
        .storeOp = WGPUStoreOp_Store,
        .clearValue = {0.1, 0.2, 0.4, 1.0},
    };
    WGPURenderPassDescriptor pass_desc = {
        .colorAttachmentCount = 1,
        .colorAttachments = &color_att,
    };

    WGPURenderPassEncoder pass =
        wgpuCommandEncoderBeginRenderPass(encoder, &pass_desc);
    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);

    WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(encoder, nullptr);
    wgpuQueueSubmit(app.queue, 1, &cmd);
    wgpuSurfacePresent(app.wgpu_surface);

    wgpuCommandBufferRelease(cmd);
    wgpuCommandEncoderRelease(encoder);
    wgpuTextureViewRelease(view);
    wgpuTextureRelease(surf_tex.texture);
  }

  app.Cleanup();
  return 0;
}

#include "xdg-shell-client-protocol.h"
#include <poll.h>
#include <wayland-client.h>
#include <webgpu/webgpu.h>

import std;

struct app_state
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

  void Cleanup();
};

void app_state::Cleanup()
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

static void xdg_surface_configure(void *data, xdg_surface *xdgsurface,
                                  uint32_t serial)
{
  app_state *state = static_cast<app_state *>(data);
  xdg_surface_ack_configure(xdgsurface, serial);
  state->configured = true;
}
static const xdg_surface_listener xdg_surface_listener = {
    .configure = xdg_surface_configure,
};

static void xdg_toplevel_configure(void *data, xdg_toplevel *toplevel,
                                   int32_t w, int32_t h, wl_array *states)
{
  app_state *state = static_cast<app_state *>(data);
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
  app_state *state = static_cast<app_state *>(data);
  state->running = false;
}
static const xdg_toplevel_listener toplevel_listener = {
    .configure = xdg_toplevel_configure,
    .close = xdg_toplevel_close,
};

/* --- Registry Listener --- */
static void registry_global(void *data, wl_registry *registry, uint32_t name,
                            const char *interface, uint32_t version)
{
  app_state *state = static_cast<app_state *>(data);
  if (std::strcmp(interface, wl_compositor_interface.name) == 0)
  {
    state->compositor = static_cast<wl_compositor *>(
        wl_registry_bind(registry, name, &wl_compositor_interface, 4));
  }
  else if (std::strcmp(interface, xdg_wm_base_interface.name) == 0)
  {
    state->wm_base = static_cast<xdg_wm_base *>(
        wl_registry_bind(registry, name, &xdg_wm_base_interface, 1));
    xdg_wm_base_add_listener(state->wm_base, &wm_base_listener, state);
  }
}
static void registry_global_remove(void *data, wl_registry *registry,
                                   uint32_t name)
{
}
static const wl_registry_listener registry_listener = {
    .global = registry_global,
    .global_remove = registry_global_remove,
};

static void configure_wgpu_surface(app_state &state)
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
  app_state state{};

  state.display = wl_display_connect(nullptr);
  if (!state.display)
  {
    std::println(stderr, "Failed to connect to Wayland display");
    return 1;
  }

  state.registry = wl_display_get_registry(state.display);
  wl_registry_add_listener(state.registry, &registry_listener, &state);
  wl_display_roundtrip(state.display);

  if (!state.compositor || !state.wm_base)
  {
    std::println(stderr, "Missing required Wayland globals");
    state.Cleanup();
    return 1;
  }

  /* 2. Create surface and assign the xdg_toplevel role */
  state.surface = wl_compositor_create_surface(state.compositor);
  state.xdgsurface = xdg_wm_base_get_xdg_surface(state.wm_base, state.surface);
  xdg_surface_add_listener(state.xdgsurface, &xdg_surface_listener, &state);

  state.toplevel = xdg_surface_get_toplevel(state.xdgsurface);
  xdg_toplevel_add_listener(state.toplevel, &toplevel_listener, &state);
  xdg_toplevel_set_title(state.toplevel, "First Wayland Window");

  /* 3. Initial empty commit to trigger the compositor's configure event */
  wl_surface_commit(state.surface);
  wl_display_roundtrip(state.display);

  WGPUInstanceDescriptor inst_desc{};
  state.instance = wgpuCreateInstance(&inst_desc);

  WGPUSurfaceSourceWaylandSurface wayland_src = {
      .chain = {.sType = WGPUSType_SurfaceSourceWaylandSurface},
      .display = state.display,
      .surface = state.surface,
  };
  WGPUSurfaceDescriptor surf_desc = {
      .nextInChain = &wayland_src.chain,
  };
  state.wgpu_surface = wgpuInstanceCreateSurface(state.instance, &surf_desc);

  /* Request Adapter */
  struct adapter_req
  {
    WGPUAdapter adapter = nullptr;
    bool done = false;
  } a_req;
  WGPURequestAdapterOptions adapter_opts = {
      .powerPreference = WGPUPowerPreference_HighPerformance,
      .compatibleSurface = state.wgpu_surface,
  };
  wgpuInstanceRequestAdapter(
      state.instance, &adapter_opts,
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
    wgpuInstanceProcessEvents(state.instance);
  state.adapter = a_req.adapter;

  /* Request Device */
  struct device_req
  {
    WGPUDevice device = nullptr;
    bool done = false;
  } d_req;
  WGPUDeviceDescriptor dev_desc{};
  wgpuAdapterRequestDevice(
      state.adapter, &dev_desc,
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
    wgpuInstanceProcessEvents(state.instance);
  state.device = d_req.device;
  state.queue = wgpuDeviceGetQueue(state.device);

  /* Query preferred surface format and configure swapchain */
  WGPUSurfaceCapabilities caps{};
  wgpuSurfaceGetCapabilities(state.wgpu_surface, state.adapter, &caps);
  state.surface_format = caps.formats[0];
  wgpuSurfaceCapabilitiesFreeMembers(caps);

  configure_wgpu_surface(state);

  /* 4. Main event loop */
  while (state.running)
  {
    /* Process all pending Wayland events without blocking */
    while (wl_display_prepare_read(state.display) != 0)
    {
      wl_display_dispatch_pending(state.display);
    }
    wl_display_flush(state.display);

    pollfd pfd = {.fd = wl_display_get_fd(state.display), .events = POLLIN};
    if (poll(&pfd, 1, 0) > 0)
      wl_display_read_events(state.display);
    else
      wl_display_cancel_read(state.display);

    wl_display_dispatch_pending(state.display);

    if (state.configured)
    {
      if (state.needs_resize)
        configure_wgpu_surface(state);

      WGPUSurfaceTexture surf_tex{};
      wgpuSurfaceGetCurrentTexture(state.wgpu_surface, &surf_tex);
      if (surf_tex.status !=
              WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal &&
          surf_tex.status !=
              WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal)
      {
        state.needs_resize = true;
        continue;
      }

      WGPUTextureView view = wgpuTextureCreateView(surf_tex.texture, nullptr);
      WGPUCommandEncoder encoder =
          wgpuDeviceCreateCommandEncoder(state.device, nullptr);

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
      wgpuQueueSubmit(state.queue, 1, &cmd);
      wgpuSurfacePresent(state.wgpu_surface);

      wgpuCommandBufferRelease(cmd);
      wgpuCommandEncoderRelease(encoder);
      wgpuTextureViewRelease(view);
      wgpuTextureRelease(surf_tex.texture);
    }
  }

  state.Cleanup();
  return 0;
}

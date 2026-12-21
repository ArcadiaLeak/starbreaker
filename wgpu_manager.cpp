module;
#include <wayland-client.h>
#include <webgpu/webgpu.h>
module starbreaker.wgpu_manager;
import std;

void WgpuManager::Cleanup()
{
  if (surface)
    wgpuSurfaceUnconfigure(surface);
  if (queue)
    wgpuQueueRelease(queue);
  if (device)
    wgpuDeviceRelease(device);
  if (adapter)
    wgpuAdapterRelease(adapter);
  if (surface)
    wgpuSurfaceRelease(surface);
  if (instance)
    wgpuInstanceRelease(instance);
}

void FindSurfaceFormat(WgpuManager &self,
                       const WGPUSurfaceCapabilities &capabilities)
{
  for (std::size_t i = 0; i < capabilities.formatCount; ++i)
    if (capabilities.formats[i] == WGPUTextureFormat_RGBA8Unorm)
    {
      self.surface_format = capabilities.formats[i];
      return;
    }
  if (self.surface_format == WGPUTextureFormat_Undefined)
    std::terminate();
}

void FindPresentMode(WgpuManager &self,
                     const WGPUSurfaceCapabilities &capabilities)
{
  for (std::size_t i = 0; i < capabilities.presentModeCount; ++i)
    if (capabilities.presentModes[i] == WGPUPresentMode_Mailbox)
    {
      self.present_mode = capabilities.presentModes[i];
      return;
    }
}

void WgpuManager::Setup(wl_display *wldisplay, wl_surface *wlsurface)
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
      .display = wldisplay,
      .surface = wlsurface,
  };
  WGPUSurfaceDescriptor surf_desc = {
      .nextInChain = &wayland_src.chain,
  };
  surface = wgpuInstanceCreateSurface(instance, &surf_desc);

  WGPURequestAdapterOptions adapter_opts{
      .powerPreference = WGPUPowerPreference_HighPerformance,
      .compatibleSurface = surface,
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
  wgpuSurfaceGetCapabilities(surface, adapter, &capabilities);

  FindSurfaceFormat(*this, capabilities);
  FindPresentMode(*this, capabilities);

  wgpuSurfaceCapabilitiesFreeMembers(capabilities);
}

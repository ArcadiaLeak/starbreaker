module;
#include <wayland-client.h>
#include <webgpu/webgpu.h>
module starbreaker.wgpu_manager;
import std;

void CleanupWgpuInstance(WgpuManager &self)
{
  if (self.instance)
    wgpuInstanceRelease(self.instance);
  self.instance = nullptr;
}

void CleanupWgpuSurface(WgpuManager &self)
{
  if (self.surface)
    wgpuSurfaceRelease(self.surface);
  self.surface = nullptr;
}

void CleanupWgpuAdapter(WgpuManager &self)
{
  if (self.adapter)
    wgpuAdapterRelease(self.adapter);
  self.adapter = nullptr;
}

void CleanupWgpuDevice(WgpuManager &self)
{
  if (self.device)
    wgpuDeviceRelease(self.device);
  self.device = nullptr;
}

void CleanupWgpuQueue(WgpuManager &self)
{
  if (self.queue)
    wgpuQueueRelease(self.queue);
  self.queue = nullptr;
}

void WgpuManager::Cleanup()
{
  if (surface)
    wgpuSurfaceUnconfigure(surface);
  CleanupWgpuQueue(*this);
  CleanupWgpuDevice(*this);
  CleanupWgpuAdapter(*this);
  CleanupWgpuSurface(*this);
  CleanupWgpuInstance(*this);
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

void SetupWgpuInstance(WgpuManager &self)
{
  std::array<WGPUInstanceFeatureName, 1> features{
      WGPUInstanceFeatureName_TimedWaitAny};
  WGPUInstanceDescriptor inst_desc{
      .requiredFeatureCount = features.size(),
      .requiredFeatures = features.data(),
  };
  self.instance = wgpuCreateInstance(&inst_desc);
}

void SetupWgpuSurface(WgpuManager &self, wl_display *wldisplay,
                      wl_surface *wlsurface)
{
  WGPUSurfaceSourceWaylandSurface wayland_src{
      .chain = {.sType = WGPUSType_SurfaceSourceWaylandSurface},
      .display = wldisplay,
      .surface = wlsurface,
  };
  WGPUSurfaceDescriptor surface_descriptor{
      .nextInChain = &wayland_src.chain,
  };
  self.surface = wgpuInstanceCreateSurface(self.instance, &surface_descriptor);
}

void SetupWgpuAdapter(WgpuManager &self)
{
  WGPURequestAdapterOptions adapter_options{
      .powerPreference = WGPUPowerPreference_HighPerformance,
      .compatibleSurface = self.surface,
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
      .userdata1 = &self.adapter,
  };
  WGPUFuture adapter_future = wgpuInstanceRequestAdapter(
      self.instance, &adapter_options, adapter_callback_info);
  WGPUFutureWaitInfo adapter_wait_info{.future = adapter_future};
  wgpuInstanceWaitAny(self.instance, 1, &adapter_wait_info, UINT64_MAX);
}

void SetupWgpuDevice(WgpuManager &self)
{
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
      .userdata1 = &self.device,
  };
  WGPUFuture device_future = wgpuAdapterRequestDevice(
      self.adapter, &device_descriptor, device_callback_info);
  WGPUFutureWaitInfo device_wait_info{.future = device_future};
  wgpuInstanceWaitAny(self.instance, 1, &device_wait_info, UINT64_MAX);
}

void WgpuManager::Setup(wl_display *wldisplay, wl_surface *wlsurface)
{
  SetupWgpuInstance(*this);
  SetupWgpuSurface(*this, wldisplay, wlsurface);
  SetupWgpuAdapter(*this);
  SetupWgpuDevice(*this);
  queue = wgpuDeviceGetQueue(device);

  WGPUSurfaceCapabilities capabilities{};
  wgpuSurfaceGetCapabilities(surface, adapter, &capabilities);
  FindSurfaceFormat(*this, capabilities);
  FindPresentMode(*this, capabilities);
  wgpuSurfaceCapabilitiesFreeMembers(capabilities);
}

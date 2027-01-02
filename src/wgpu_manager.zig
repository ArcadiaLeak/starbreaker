const std = @import("std");
const wgpu = @import("webgpu_extern.zig");
const wl = @import("wayland_extern.zig");

pub const WgpuManager = struct {
    instance: wgpu.WGPUInstance = null,
    surface: wgpu.WGPUSurface = null,
    adapter: wgpu.WGPUAdapter = null,
    device: wgpu.WGPUDevice = null,
    queue: wgpu.WGPUQueue = null,
    surface_format: wgpu.WGPUTextureFormat = wgpu.WGPUTextureFormat_Undefined,
    present_mode: wgpu.WGPUPresentMode = wgpu.WGPUPresentMode_Fifo,

    configured_w: c_int = 0,
    configured_h: c_int = 0,

    fn initWgpuInstance(self: *WgpuManager) !void {
        const features = [_]wgpu.WGPUInstanceFeatureName{
            wgpu.WGPUInstanceFeatureName_TimedWaitAny,
        };
        const inst_desc = wgpu.WGPUInstanceDescriptor{
            .requiredFeatureCount = features.len,
            .requiredFeatures = &features,
        };
        self.instance = wgpu.wgpuCreateInstance(&inst_desc) orelse
            return error.WgpuInstanceCreateFailed;
    }

    pub fn initWgpuSurface(
        self: *WgpuManager,
        wldisplay: ?*wl.wl_display,
        wlsurface: ?*wl.wl_surface,
    ) !void {
        var wayland_src = wgpu.WGPUSurfaceSourceWaylandSurface{
            .chain = .{ .sType = wgpu.WGPUSType_SurfaceSourceWaylandSurface },
            .display = wldisplay,
            .surface = wlsurface,
        };
        const surface_descriptor = wgpu.WGPUSurfaceDescriptor{
            .nextInChain = &wayland_src.chain,
        };
        self.surface = wgpu.wgpuInstanceCreateSurface(
            self.instance,
            &surface_descriptor,
        ) orelse return error.WgpuSurfaceCreateFailed;
    }

    fn wgpuAdapterCallback(
        status: wgpu.WGPURequestAdapterStatus,
        adapter: wgpu.WGPUAdapter,
        _: wgpu.WGPUStringView,
        userdata1: ?*anyopaque,
        _: ?*anyopaque,
    ) callconv(.c) void {
        if (status != wgpu.WGPURequestAdapterStatus_Success) return;
        const out_adapter: *wgpu.WGPUAdapter = @ptrCast(@alignCast(userdata1.?));
        out_adapter.* = adapter;
    }

    fn initWgpuAdapter(self: *WgpuManager) !void {
        const adapter_options = wgpu.WGPURequestAdapterOptions{
            .powerPreference = wgpu.WGPUPowerPreference_HighPerformance,
            .compatibleSurface = self.surface,
        };
        const adapter_callback_info = wgpu.WGPURequestAdapterCallbackInfo{
            .mode = wgpu.WGPUCallbackMode_WaitAnyOnly,
            .callback = wgpuAdapterCallback,
            .userdata1 = @ptrCast(&self.adapter),
        };
        const adapter_future = wgpu.wgpuInstanceRequestAdapter(
            self.instance,
            &adapter_options,
            adapter_callback_info,
        );
        var adapter_wait = wgpu.WGPUFutureWaitInfo{ .future = adapter_future };
        const wait_status = wgpu.wgpuInstanceWaitAny(
            self.instance,
            1,
            &adapter_wait,
            std.math.maxInt(u64),
        );
        if (wait_status != wgpu.WGPUWaitStatus_Success or self.adapter == null)
            return error.WgpuAdapterRequestFailed;
    }

    fn wgpuDeviceCallback(
        status: wgpu.WGPURequestDeviceStatus,
        device: wgpu.WGPUDevice,
        _: wgpu.WGPUStringView,
        userdata1: ?*anyopaque,
        _: ?*anyopaque,
    ) callconv(.c) void {
        if (status != wgpu.WGPURequestDeviceStatus_Success) return;
        const out_device: *wgpu.WGPUDevice = @ptrCast(@alignCast(userdata1.?));
        out_device.* = device;
    }

    fn initWgpuDevice(self: *WgpuManager) !void {
        const device_descriptor = wgpu.WGPUDeviceDescriptor{};
        const device_callback_info = wgpu.WGPURequestDeviceCallbackInfo{
            .mode = wgpu.WGPUCallbackMode_WaitAnyOnly,
            .callback = wgpuDeviceCallback,
            .userdata1 = @ptrCast(&self.device),
        };
        const device_future = wgpu.wgpuAdapterRequestDevice(
            self.adapter,
            &device_descriptor,
            device_callback_info,
        );
        var device_wait = wgpu.WGPUFutureWaitInfo{ .future = device_future };
        const wait_status = wgpu.wgpuInstanceWaitAny(
            self.instance,
            1,
            &device_wait,
            std.math.maxInt(u64),
        );
        if (wait_status != wgpu.WGPUWaitStatus_Success or self.device == null)
            return error.WgpuDeviceRequestFailed;
    }

    fn findSurfaceFormat(
        self: *WgpuManager,
        capabilities: *const wgpu.WGPUSurfaceCapabilities,
    ) !void {
        const formats = capabilities.formats[0..capabilities.formatCount];
        for (formats) |format| {
            if (format == wgpu.WGPUTextureFormat_RGBA8Unorm) {
                self.surface_format = format;
                return;
            }
        }
        if (self.surface_format == wgpu.WGPUTextureFormat_Undefined)
            return error.UnsupportedSurfaceFormat;
    }

    fn findPresentMode(
        self: *WgpuManager,
        capabilities: *const wgpu.WGPUSurfaceCapabilities,
    ) void {
        const present_modes = capabilities.presentModes[0..capabilities.presentModeCount];
        for (present_modes) |mode| {
            if (mode == wgpu.WGPUPresentMode_Mailbox) {
                self.present_mode = mode;
                return;
            }
        }
    }

    pub fn init(
        self: *WgpuManager,
        wldisplay: ?*wl.wl_display,
        wlsurface: ?*wl.wl_surface,
    ) !void {
        try self.initWgpuInstance();
        errdefer self.deinitWgpuInstance();

        try self.initWgpuSurface(wldisplay, wlsurface);
        errdefer self.deinitWgpuSurface();

        try self.initWgpuAdapter();
        errdefer self.deinitWgpuAdapter();

        try self.initWgpuDevice();
        errdefer self.deinitWgpuDevice();

        self.queue = wgpu.wgpuDeviceGetQueue(self.device);
        errdefer self.deinitWgpuQueue();

        var capabilities = wgpu.WGPUSurfaceCapabilities{};
        _ = wgpu.wgpuSurfaceGetCapabilities(
            self.surface,
            self.adapter,
            &capabilities,
        );
        try self.findSurfaceFormat(&capabilities);
        self.findPresentMode(&capabilities);
        wgpu.wgpuSurfaceCapabilitiesFreeMembers(capabilities);
    }

    fn deinitWgpuInstance(self: *WgpuManager) void {
        if (self.instance) |instance| wgpu.wgpuInstanceRelease(instance);
        self.instance = null;
    }

    fn deinitWgpuSurface(self: *WgpuManager) void {
        if (self.surface) |surface| wgpu.wgpuSurfaceRelease(surface);
        self.surface = null;
    }

    fn deinitWgpuAdapter(self: *WgpuManager) void {
        if (self.adapter) |adapter| wgpu.wgpuAdapterRelease(adapter);
        self.adapter = null;
    }

    fn deinitWgpuDevice(self: *WgpuManager) void {
        if (self.device) |device| wgpu.wgpuDeviceRelease(device);
        self.device = null;
    }

    fn deinitWgpuQueue(self: *WgpuManager) void {
        if (self.queue) |queue| wgpu.wgpuQueueRelease(queue);
        self.queue = null;
    }

    pub fn deinit(self: *WgpuManager) void {
        if (self.surface) |surface|
            wgpu.wgpuSurfaceUnconfigure(surface);
        self.deinitWgpuQueue();
        self.deinitWgpuDevice();
        self.deinitWgpuAdapter();
        self.deinitWgpuSurface();
        self.deinitWgpuInstance();
    }

    pub fn configureWgpuSurface(self: *WgpuManager, w: c_int, h: c_int) void {
        const config = wgpu.WGPUSurfaceConfiguration{
            .device = self.device,
            .format = self.surface_format,
            .usage = wgpu.WGPUTextureUsage_RenderAttachment,
            .width = @intCast(w),
            .height = @intCast(h),
            .alphaMode = wgpu.WGPUCompositeAlphaMode_Auto,
            .presentMode = self.present_mode,
        };
        wgpu.wgpuSurfaceConfigure(self.surface, &config);
        self.configured_w = w;
        self.configured_h = h;
    }

    pub fn iterate(self: *WgpuManager) void {
        var surface_texture: wgpu.WGPUSurfaceTexture = undefined;
        wgpu.wgpuSurfaceGetCurrentTexture(
            self.surface,
            &surface_texture,
        );
        switch (surface_texture.status) {
            wgpu.WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal,
            wgpu.WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal,
            => {},
            else => return,
        }

        const view = wgpu.wgpuTextureCreateView(surface_texture.texture, null);
        const encoder = wgpu.wgpuDeviceCreateCommandEncoder(self.device, null);

        const color_attachments = [_]wgpu.WGPURenderPassColorAttachment{.{
            .view = view,
            .depthSlice = wgpu.WGPU_DEPTH_SLICE_UNDEFINED,
            .loadOp = wgpu.WGPULoadOp_Clear,
            .storeOp = wgpu.WGPUStoreOp_Store,
            .clearValue = .{ .r = 0.08, .g = 0.08, .b = 0.10, .a = 1.0 },
        }};
        const render_pass_descriptor = wgpu.WGPURenderPassDescriptor{
            .colorAttachmentCount = color_attachments.len,
            .colorAttachments = &color_attachments,
        };
        const render_pass = wgpu.wgpuCommandEncoderBeginRenderPass(
            encoder,
            &render_pass_descriptor,
        );
        wgpu.wgpuRenderPassEncoderEnd(render_pass);
        wgpu.wgpuRenderPassEncoderRelease(render_pass);

        const cmd = wgpu.wgpuCommandEncoderFinish(encoder, null);
        wgpu.wgpuQueueSubmit(self.queue, 1, &cmd);
        _ = wgpu.wgpuSurfacePresent(self.surface);

        wgpu.wgpuCommandBufferRelease(cmd);
        wgpu.wgpuCommandEncoderRelease(encoder);
        wgpu.wgpuTextureViewRelease(view);
        wgpu.wgpuTextureRelease(surface_texture.texture);
    }
};

const std = @import("std");
const wl = @import("wayland_extern.zig");

pub const WaylandClient = struct {
    compositor: ?*wl.wl_compositor = null,
    display: ?*wl.wl_display = null,
    registry: ?*wl.wl_registry = null,
    surface: ?*wl.wl_surface = null,

    toplevel: ?*wl.xdg_toplevel = null,
    xdgsurface: ?*wl.xdg_surface = null,
    wm_base: ?*wl.xdg_wm_base = null,

    fractional_scale_manager: ?*wl.wp_fractional_scale_manager_v1 = null,
    fractional_scale: ?*wl.wp_fractional_scale_v1 = null,
    viewporter: ?*wl.wp_viewporter = null,
    viewport: ?*wl.wp_viewport = null,

    decoration_manager: ?*wl.zxdg_decoration_manager_v1 = null,
    toplevel_decoration: ?*wl.zxdg_toplevel_decoration_v1 = null,

    frame_callback: ?*wl.wl_callback = null,

    w: c_int = 640,
    h: c_int = 480,
    display_scale: f64 = 1.0,
    configure_done: bool = false,
    scale_done: bool = false,
    running: bool = true,

    fn initWlDisplay(self: *WaylandClient) !void {
        self.display = wl.wl_display_connect(null) orelse
            return error.WaylandConnectFailed;
    }

    fn handleRegistryGlobal(
        data: ?*anyopaque,
        registry: ?*wl.wl_registry,
        global_id: u32,
        protocol: [*c]const u8,
        version: u32,
    ) callconv(.c) void {
        _ = version;
        const client: *WaylandClient = @ptrCast(@alignCast(data));
        const proto_span = std.mem.span(protocol);

        if (std.mem.eql(u8, proto_span, std.mem.span(wl.wl_compositor_interface.name))) {
            client.compositor = @ptrCast(
                wl.wl_registry_bind(registry, global_id, &wl.wl_compositor_interface, 4),
            );
            return;
        }
        if (std.mem.eql(u8, proto_span, std.mem.span(wl.xdg_wm_base_interface.name))) {
            client.wm_base = @ptrCast(
                wl.wl_registry_bind(registry, global_id, &wl.xdg_wm_base_interface, 1),
            );
            _ = wl.xdg_wm_base_add_listener(client.wm_base, &wm_base_listener, client);
            return;
        }
        if (std.mem.eql(u8, proto_span, std.mem.span(wl.wp_viewporter_interface.name))) {
            client.viewporter = @ptrCast(
                wl.wl_registry_bind(registry, global_id, &wl.wp_viewporter_interface, 1),
            );
            return;
        }
        if (std.mem.eql(u8, proto_span, std.mem.span(wl.wp_fractional_scale_manager_v1_interface.name))) {
            client.fractional_scale_manager = @ptrCast(
                wl.wl_registry_bind(registry, global_id, &wl.wp_fractional_scale_manager_v1_interface, 1),
            );
            return;
        }
        if (std.mem.eql(u8, proto_span, std.mem.span(wl.zxdg_decoration_manager_v1_interface.name))) {
            client.decoration_manager = @ptrCast(
                wl.wl_registry_bind(registry, global_id, &wl.zxdg_decoration_manager_v1_interface, 1),
            );
            return;
        }
    }
    fn handleRegistryGlobalRemove(
        data: ?*anyopaque,
        registry: ?*wl.wl_registry,
        name: u32,
    ) callconv(.c) void {
        _ = data;
        _ = registry;
        _ = name;
    }
    const registry_listener: wl.wl_registry_listener = .{
        .global = handleRegistryGlobal,
        .global_remove = handleRegistryGlobalRemove,
    };

    fn initWlRegistry(self: *WaylandClient) !void {
        self.registry = wl.wl_display_get_registry(self.display);
        _ = wl.wl_registry_add_listener(self.registry, &registry_listener, self);
        _ = wl.wl_display_roundtrip(self.display);
        if (self.compositor == null or self.wm_base == null)
            return error.MissingWaylandGlobals;
    }

    fn handleXdgWmBasePing(
        data: ?*anyopaque,
        wm_base: ?*wl.xdg_wm_base,
        serial: u32,
    ) callconv(.c) void {
        _ = data;
        wl.xdg_wm_base_pong(wm_base, serial);
    }
    const wm_base_listener: wl.xdg_wm_base_listener = .{
        .ping = handleXdgWmBasePing,
    };

    fn handleXdgSurfaceConfigure(
        data: ?*anyopaque,
        xdgsurface: ?*wl.xdg_surface,
        serial: u32,
    ) callconv(.c) void {
        wl.xdg_surface_ack_configure(xdgsurface, serial);
        const client: *WaylandClient = @ptrCast(@alignCast(data));
        client.configure_done = true;
    }
    const xdgsurface_listener: wl.xdg_surface_listener = .{
        .configure = handleXdgSurfaceConfigure,
    };

    pub fn initXdgSurface(self: *WaylandClient) void {
        self.surface = wl.wl_compositor_create_surface(self.compositor);
        self.xdgsurface = wl.xdg_wm_base_get_xdg_surface(self.wm_base, self.surface);
        _ = wl.xdg_surface_add_listener(self.xdgsurface, &xdgsurface_listener, self);
    }

    fn handleXdgToplevelConfigure(
        data: ?*anyopaque,
        toplevel: ?*wl.xdg_toplevel,
        w: i32,
        h: i32,
        states: ?*wl.wl_array,
    ) callconv(.c) void {
        _ = toplevel;
        _ = states;
        const app: *WaylandClient = @ptrCast(@alignCast(data));
        if (w > 0) app.w = w;
        if (h > 0) app.h = h;
    }

    fn handleXdgToplevelClose(
        data: ?*anyopaque,
        toplevel: ?*wl.xdg_toplevel,
    ) callconv(.c) void {
        _ = toplevel;
        const client: *WaylandClient = @ptrCast(@alignCast(data));
        client.running = false;
    }
    const toplevel_listener: wl.xdg_toplevel_listener = .{
        .configure = handleXdgToplevelConfigure,
        .close = handleXdgToplevelClose,
    };

    pub fn initXdgToplevel(self: *WaylandClient) void {
        self.toplevel = wl.xdg_surface_get_toplevel(self.xdgsurface);
        _ = wl.xdg_toplevel_add_listener(self.toplevel, &toplevel_listener, self);
        wl.xdg_toplevel_set_title(self.toplevel, "First Wayland Window");
    }

    pub fn initToplevelDecoration(self: *WaylandClient) void {
        const decoration_manager = self.decoration_manager orelse return;
        self.toplevel_decoration = wl.zxdg_decoration_manager_v1_get_toplevel_decoration(
            decoration_manager,
            self.toplevel,
        );
        wl.zxdg_toplevel_decoration_v1_set_mode(
            self.toplevel_decoration,
            wl.ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE,
        );
    }

    fn handlePreferredScale(
        data: ?*anyopaque,
        fractional_scale: ?*wl.wp_fractional_scale_v1,
        scale: u32,
    ) callconv(.c) void {
        _ = fractional_scale;
        const client: *WaylandClient = @ptrCast(@alignCast(data));
        client.display_scale = @as(f64, @floatFromInt(scale)) / 120.0;
        client.scale_done = true;
    }
    const fractional_scale_listener: wl.wp_fractional_scale_v1_listener = .{
        .preferred_scale = handlePreferredScale,
    };

    pub fn initFractionalScaleAndViewport(self: *WaylandClient) !void {
        const fractional_scale_manager = self.fractional_scale_manager orelse
            return error.MissingFractionalScaleManager;
        const viewporter = self.viewporter orelse return error.MissingViewporter;

        self.fractional_scale = wl.wp_fractional_scale_manager_v1_get_fractional_scale(
            fractional_scale_manager,
            self.surface,
        );
        self.viewport = wl.wp_viewporter_get_viewport(viewporter, self.surface);

        _ = wl.wp_fractional_scale_v1_add_listener(
            self.fractional_scale,
            &fractional_scale_listener,
            self,
        );
    }

    pub fn init(self: *WaylandClient) !void {
        try self.initWlDisplay();
        errdefer self.deinitWlDisplay();

        try self.initWlRegistry();
        errdefer self.deinitWlRegistry();

        self.initXdgSurface();
        errdefer self.deinitXdgSurface();

        self.initXdgToplevel();
        errdefer self.deinitXdgToplevel();

        self.initToplevelDecoration();
        errdefer self.deinitToplevelDecoration();

        try self.initFractionalScaleAndViewport();
        errdefer self.deinitFractionalScaleAndViewport();

        wl.wl_surface_commit(self.surface);
        while (!self.configure_done or !self.scale_done)
            if (wl.wl_display_dispatch(self.display) == -1)
                return error.WaylandDispatchFailed;
    }

    fn deinitToplevelDecoration(self: *WaylandClient) void {
        if (self.toplevel_decoration) |dec| wl.zxdg_toplevel_decoration_v1_destroy(dec);
        self.toplevel_decoration = null;
    }

    fn deinitFrameCallback(self: *WaylandClient) void {
        if (self.frame_callback) |cb| wl.wl_callback_destroy(cb);
        self.frame_callback = null;
    }

    fn deinitXdgToplevel(self: *WaylandClient) void {
        if (self.toplevel) |toplevel| wl.xdg_toplevel_destroy(toplevel);
        self.toplevel = null;
    }

    fn deinitXdgSurface(self: *WaylandClient) void {
        if (self.xdgsurface) |xdgsurface| wl.xdg_surface_destroy(xdgsurface);
        self.xdgsurface = null;

        if (self.surface) |surface| wl.wl_surface_destroy(surface);
        self.surface = null;
    }

    fn deinitWlRegistry(self: *WaylandClient) void {
        if (self.decoration_manager) |dm| wl.zxdg_decoration_manager_v1_destroy(dm);
        self.decoration_manager = null;

        if (self.fractional_scale_manager) |fsm| wl.wp_fractional_scale_manager_v1_destroy(fsm);
        self.fractional_scale_manager = null;

        if (self.viewporter) |vp| wl.wp_viewporter_destroy(vp);
        self.viewporter = null;

        if (self.wm_base) |wm_base| wl.xdg_wm_base_destroy(wm_base);
        self.wm_base = null;

        if (self.compositor) |comp| wl.wl_compositor_destroy(comp);
        self.compositor = null;

        if (self.registry) |reg| wl.wl_registry_destroy(reg);
        self.registry = null;
    }

    fn deinitWlDisplay(self: *WaylandClient) void {
        if (self.display) |display| wl.wl_display_disconnect(display);
        self.display = null;
    }

    fn deinitFractionalScaleAndViewport(self: *WaylandClient) void {
        if (self.fractional_scale) |fs| wl.wp_fractional_scale_v1_destroy(fs);
        self.fractional_scale = null;

        if (self.viewport) |vp| wl.wp_viewport_destroy(vp);
        self.viewport = null;
    }

    pub fn processEvents(self: *WaylandClient) void {
        while (wl.wl_display_prepare_read(self.display) != 0)
            _ = wl.wl_display_dispatch_pending(self.display);
        _ = wl.wl_display_flush(self.display);

        var poll_items = [_]std.posix.pollfd{
            .{
                .fd = wl.wl_display_get_fd(self.display),
                .events = std.posix.POLL.IN,
                .revents = 0,
            },
        };
        const timeout_ms: i32 = if (self.frame_callback == null) 0 else -1;
        const ready = std.posix.poll(&poll_items, timeout_ms) catch 0;
        if (ready > 0)
            _ = wl.wl_display_read_events(self.display)
        else
            wl.wl_display_cancel_read(self.display);
        _ = wl.wl_display_dispatch_pending(self.display);
    }

    fn handleFrameDone(data: ?*anyopaque, callback: ?*wl.wl_callback, time: u32) callconv(.c) void {
        _ = time;
        const client: *WaylandClient = @ptrCast(@alignCast(data));
        wl.wl_callback_destroy(callback);
        client.frame_callback = null;
    }
    const frame_listener: wl.wl_callback_listener = .{
        .done = handleFrameDone,
    };

    pub fn requestSurfaceFrame(self: *WaylandClient) void {
        self.frame_callback = wl.wl_surface_frame(self.surface);
        _ = wl.wl_callback_add_listener(
            self.frame_callback,
            &frame_listener,
            self,
        );
    }

    pub fn deinit(self: *WaylandClient) void {
        self.deinitFrameCallback();
        self.deinitFractionalScaleAndViewport();
        self.deinitToplevelDecoration();
        self.deinitXdgToplevel();
        self.deinitXdgSurface();
        self.deinitWlRegistry();
        self.deinitWlDisplay();
    }
};

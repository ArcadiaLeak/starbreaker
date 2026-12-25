const std = @import("std");
const wl = @import("wayland_all.zig");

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

    pub fn initWlDisplay(self: *WaylandClient) !void {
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
        const client: *WaylandClient = @ptrCast(@alignCast(data));
        const proto_span = std.mem.span(protocol);
        _ = version;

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

    pub fn initWlRegistry(self: *WaylandClient) !void {
        self.registry = wl.wl_display_get_registry(self.display);
        _ = wl.wl_registry_add_listener(self.registry, &registry_listener, self);
        _ = wl.wl_display_roundtrip(self.display);
        if (self.compositor == null or self.wm_base == null)
            return error.MissingWaylandGlobals;
    }
};

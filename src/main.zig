const std = @import("std");

const font = @import("font_manager.zig");
const skyline = @import("skyline_packer.zig");
const wl = @import("wayland_client.zig");
const wgpu = @import("wgpu_manager.zig");

fn configureWgpuSurface(
    wayland_client: *wl.WaylandClient,
    wgpu_manager: *wgpu.WgpuManager,
) void {
    if (wayland_client.w == wgpu_manager.configured_w and
        wayland_client.h == wgpu_manager.configured_h)
        return;
    wgpu_manager.configureWgpuSurface(
        wayland_client.w,
        wayland_client.h,
    );
}

fn iterate(
    wayland_client: *wl.WaylandClient,
    wgpu_manager: *wgpu.WgpuManager,
) void {
    wayland_client.processEvents();
    if (wayland_client.frame_callback != null or !wayland_client.running)
        return;
    configureWgpuSurface(wayland_client, wgpu_manager);
    wgpu_manager.iterate();
    wayland_client.requestSurfaceFrame();
}

pub fn main(init: std.process.Init) !void {
    std.debug.print("All your {s} are belong to us.\n", .{"codebase"});

    const arena: std.mem.Allocator = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    for (args) |arg|
        std.log.info("arg: {s}", .{arg});

    var wayland_client = wl.WaylandClient{};
    try wayland_client.init();
    defer wayland_client.deinit();

    var wgpu_manager = wgpu.WgpuManager{};
    try wgpu_manager.init(
        wayland_client.display,
        wayland_client.surface,
    );
    defer wgpu_manager.deinit();

    var font_manager = font.FontManager{};
    try font_manager.init();
    defer font_manager.deinit();

    const atlas_w: c_int = 512;
    const atlas_h: c_int = 512;
    const nodes = try arena.alloc(skyline.SkylineNode, atlas_w);
    defer arena.free(nodes);

    var skyline_packer = skyline.SkylinePacker{};
    try skyline_packer.init(atlas_w, atlas_h, nodes);
    defer skyline_packer.deinit();

    var rects = [_]skyline.SkylineRect{
        .{ .id = 0, .w = 100, .h = 50 },
        .{ .id = 1, .w = 200, .h = 150 },
        .{ .id = 2, .w = 64, .h = 64 },
    };
    _ = try skyline_packer.packRects(&rects);

    while (wayland_client.running)
        iterate(&wayland_client, &wgpu_manager);
}

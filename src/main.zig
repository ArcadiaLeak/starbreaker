const std = @import("std");
const wl = @import("wayland_client.zig");
const wgpu = @import("wgpu_manager.zig");

pub fn main(init: std.process.Init) !void {
    std.debug.print("All your {s} are belong to us.\n", .{"codebase"});

    const arena: std.mem.Allocator = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    for (args) |arg|
        std.log.info("arg: {s}", .{arg});

    var wl_client = wl.WaylandClient{};
    try wl_client.init();
    defer wl_client.deinit();

    var wgpu_manager = wgpu.WgpuManager{};
    try wgpu_manager.init(wl_client.display, wl_client.surface);
    defer wgpu_manager.deinit();
}

const std = @import("std");
const wl = @import("wayland_client.zig");

pub fn main(init: std.process.Init) !void {
    std.debug.print("All your {s} are belong to us.\n", .{"codebase"});

    const arena: std.mem.Allocator = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    for (args) |arg|
        std.log.info("arg: {s}", .{arg});

    var client = wl.WaylandClient{};
    try client.initWlDisplay();
    try client.initWlRegistry();
}

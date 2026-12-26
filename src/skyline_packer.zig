const std = @import("std");

pub const SkylineNode = struct {
    x: c_int = 0,
    y: c_int = 0,
    next: ?*SkylineNode = null,
};

pub const SkylinePacker = struct {
    w: c_int = 0,
    h: c_int = 0,
    alignment: c_int = 0,
    num_nodes: c_int = 0,
    active_head: ?*SkylineNode = null,
    free_head: ?*SkylineNode = null,
    extra: [2]SkylineNode = .{ .{}, .{} },

    pub fn init(self: *SkylinePacker) !void {
        _ = self;
    }

    pub fn deinit(self: *SkylinePacker) void {
        _ = self;
    }
};

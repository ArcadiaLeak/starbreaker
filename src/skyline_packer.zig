const std = @import("std");

pub const SkylineRect = struct {
    id: c_int = 0,
    was_packed: c_int = 0,
    w: c_int = 0,
    h: c_int = 0,
    x: c_int = 0,
    y: c_int = 0,
};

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
    active_head: *SkylineNode = undefined,
    free_head: *SkylineNode = undefined,
    extra: [2]SkylineNode = .{ .{}, .{} },

    pub fn init(
        self: *SkylinePacker,
        width: c_int,
        height: c_int,
        nodes: []SkylineNode,
    ) !void {
        for (0..nodes.len - 1) |i|
            nodes[i].next = &nodes[i + 1];
        nodes[nodes.len - 1].next = null;
        self.free_head = &nodes[0];
        self.active_head = &self.extra[0];
        self.w = width;
        self.h = height;
        self.num_nodes = @intCast(nodes.len);
        self.alignment = @divTrunc(
            self.w + self.num_nodes - 1,
            self.num_nodes,
        );

        self.extra[0].x = 0;
        self.extra[0].y = 0;
        self.extra[0].next = &self.extra[1];
        self.extra[1].x = width;
        self.extra[1].y = 1 << 30;
        self.extra[1].next = null;
    }

    pub fn deinit(self: *SkylinePacker) void {
        _ = self;
    }

    fn rectHeightLessThan(_: void, lhs: SkylineRect, rhs: SkylineRect) bool {
        if (lhs.h != rhs.h) return lhs.h > rhs.h;
        if (lhs.w != rhs.w) return lhs.w > rhs.w;
        return lhs.was_packed < rhs.was_packed;
    }

    pub fn packRects(
        self: *SkylinePacker,
        rects: []SkylineRect,
    ) !void {
        _ = self;
        for (rects, 0..) |*rect, i|
            rect.was_packed = @intCast(i);
        std.mem.sortUnstable(SkylineRect, rects, {}, rectHeightLessThan);
    }

    const FindResult = struct {
        x: c_int = 0,
        y: c_int = 0,
        prev_link: ?**SkylineNode = null,
    };

    fn findBestPos(self: *SkylinePacker, param_w: c_int, h: c_int) FindResult {
        var best_waste: c_int = 1 << 30;
        var best_x: c_int = undefined;
        var best_y: c_int = 1 << 30;
        var result: FindResult = .{};
        var tail: *SkylineNode = undefined;
        var best: ?**SkylineNode = null;

        const w: c_int = (param_w + self.alignment - 1) -
            param_w % self.alignment;
        if (w > self.w or h > self.h)
            return result;

        var node: *SkylineNode = self.active_head;
        var prev: **SkylineNode = &self.active_head;
    }

    fn findMinY(
        self: *SkylinePacker,
        first: *SkylineNode,
        x0: c_int,
        width: c_int,
        pwaste: *c_int,
    ) c_int {
        _ = self;
        const x1: c_int = x0 + width;
    }
};

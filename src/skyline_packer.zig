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
    free_head: ?*SkylineNode = null,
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

    fn rectOriginalOrder(_: void, lhs: SkylineRect, rhs: SkylineRect) bool {
        return lhs.was_packed < rhs.was_packed;
    }

    pub fn packRects(
        self: *SkylinePacker,
        rects: []SkylineRect,
    ) !bool {
        for (rects, 0..) |*rect, i|
            rect.was_packed = @intCast(i);
        std.mem.sortUnstable(SkylineRect, rects, {}, rectHeightLessThan);

        for (rects) |*rect| {
            if (rect.w == 0 or rect.h == 0) {
                rect.x = 0;
                rect.y = 0;
            } else {
                const result: FindResult = self.packRectangle(rect.w, rect.h);
                if (result.prev_link == null) {
                    rect.x = 0x7fffffff;
                    rect.y = 0x7fffffff;
                } else {
                    rect.x = result.x;
                    rect.y = result.y;
                }
            }
        }
        std.mem.sortUnstable(SkylineRect, rects, {}, rectOriginalOrder);

        var allRectsPacked: bool = true;
        for (rects) |*rect| {
            rect.was_packed = @intFromBool(!(rect.x == 0x7fffffff and
                rect.y == 0x7fffffff));
            if (rect.was_packed == 0)
                allRectsPacked = false;
        }
        return allRectsPacked;
    }

    const FindResult = struct {
        x: c_int,
        y: c_int,
        prev_link: ?**SkylineNode,
    };

    fn packRectangle(self: *SkylinePacker, w: c_int, h: c_int) FindResult {
        var result = self.findBestPos(w, h);
        if (result.prev_link == null or result.y + h > self.h or
            self.free_head == null)
        {
            result.prev_link = null;
            return result;
        }

        var node: *SkylineNode = self.free_head.?;
        node.x = result.x;
        node.y = result.y + h;
        self.free_head = node.next;

        var current: *SkylineNode = result.prev_link.?.*;
        if (current.x < result.x) {
            const next: ?*SkylineNode = current.next;
            current.next = node;
            current = next.?;
        } else result.prev_link.?.* = node;

        while (current.next) |next| {
            if (next.x > result.x + w) break;
            current.next = self.free_head;
            self.free_head = current;
            current = next;
        }
        node.next = current;

        if (current.x < result.x + w)
            current.x = result.x + w;

        if (std.debug.runtime_safety) {
            current = self.active_head;
            while (current.x < self.w) {
                std.debug.assert(current.x < current.next.?.x);
                current = current.next.?;
            }
            std.debug.assert(current.next == null);

            var count: c_int = 0;
            var head_opt: ?*SkylineNode = self.active_head;
            while (head_opt) |head| {
                head_opt = head.next;
                count += 1;
            }
            head_opt = self.free_head;
            while (head_opt) |head| {
                head_opt = head.next;
                count += 1;
            }
            std.debug.assert(count == self.num_nodes + 2);
        }
        return result;
    }

    fn findBestPos(self: *SkylinePacker, orig_w: c_int, h: c_int) FindResult {
        const ceil_w: c_int = orig_w + self.alignment - 1;
        const w: c_int = ceil_w - @rem(ceil_w, self.alignment);
        std.debug.assert(@rem(w, self.alignment) == 0);
        if (w > self.w or h > self.h)
            return .{ .x = 0, .y = 0, .prev_link = null };

        var node: *SkylineNode = self.active_head;
        var prev: **SkylineNode = &self.active_head;
        var best_y: c_int = 1 << 30;
        var best: ?**SkylineNode = null;
        while (node.x + w <= self.w) : ({
            prev = &node.next.?;
            node = node.next.?;
        }) {
            const y = self.findMinY(node, node.x, w);
            if (y < best_y) {
                best_y = y;
                best = prev;
            }
        }

        const best_x: c_int =
            if (best) |bnode| bnode.*.x else 0;
        return .{ .x = best_x, .y = best_y, .prev_link = best };
    }

    fn findMinY(
        self: *SkylinePacker,
        first: *SkylineNode,
        x0: c_int,
        width: c_int,
    ) c_int {
        var node: *SkylineNode = first;

        _ = self;
        std.debug.assert(node.next.?.x > x0);
        std.debug.assert(node.x <= x0);

        var min_y: c_int = 0;
        while (node.x < x0 + width) : (node = node.next.?) {
            if (node.y > min_y)
                min_y = node.y;
        }

        return min_y;
    }
};

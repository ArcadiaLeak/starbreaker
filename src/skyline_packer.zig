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
    active_head: ?*SkylineNode = null,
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

    pub fn packRects(
        self: *SkylinePacker,
        rects: []SkylineRect,
    ) !void {
        _ = self;
        for (rects, 0..) |*rect, i|
            rect.was_packed = @intCast(i);
        std.mem.sortUnstable(SkylineRect, rects, {}, rectHeightLessThan);
    }

    // static stbrp__findresult stbrp__skyline_pack_rectangle(stbrp_context *context, int width, int height)
    // {
    //    // find best position according to heuristic
    //    stbrp__findresult res = stbrp__skyline_find_best_pos(context, width, height);
    //    stbrp_node *node, *cur;
    //
    //    // bail if:
    //    //    1. it failed
    //    //    2. the best node doesn't fit (we don't always check this)
    //    //    3. we're out of memory
    //    if (res.prev_link == NULL || res.y + height > context->height || context->free_head == NULL) {
    //       res.prev_link = NULL;
    //       return res;
    //    }
    //
    //    // on success, create new node
    //    node = context->free_head;
    //    node->x = (stbrp_coord) res.x;
    //    node->y = (stbrp_coord) (res.y + height);
    //
    //    context->free_head = node->next;
    //
    //    // insert the new node into the right starting point, and
    //    // let 'cur' point to the remaining nodes needing to be
    //    // stiched back in
    //
    //    cur = *res.prev_link;
    //    if (cur->x < res.x) {
    //       // preserve the existing one, so start testing with the next one
    //       stbrp_node *next = cur->next;
    //       cur->next = node;
    //       cur = next;
    //    } else {
    //       *res.prev_link = node;
    //    }
    //
    //    // from here, traverse cur and free the nodes, until we get to one
    //    // that shouldn't be freed
    //    while (cur->next && cur->next->x <= res.x + width) {
    //       stbrp_node *next = cur->next;
    //       // move the current node to the free list
    //       cur->next = context->free_head;
    //       context->free_head = cur;
    //       cur = next;
    //    }
    //
    //    // stitch the list back in
    //    node->next = cur;
    //
    //    if (cur->x < res.x + width)
    //       cur->x = (stbrp_coord) (res.x + width);
    //
    // #ifdef _DEBUG
    //    cur = context->active_head;
    //    while (cur->x < context->width) {
    //       STBRP_ASSERT(cur->x < cur->next->x);
    //       cur = cur->next;
    //    }
    //    STBRP_ASSERT(cur->next == NULL);
    //
    //    {
    //       int count=0;
    //       cur = context->active_head;
    //       while (cur) {
    //          cur = cur->next;
    //          ++count;
    //       }
    //       cur = context->free_head;
    //       while (cur) {
    //          cur = cur->next;
    //          ++count;
    //       }
    //       STBRP_ASSERT(count == context->num_nodes+2);
    //    }
    // #endif
    //
    //    return res;
    // }
};

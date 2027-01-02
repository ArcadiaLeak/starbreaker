const skyline = @import("skyline_packer.zig");
const std = @import("std");

const atlas_w: c_int = 512;
const atlas_h: c_int = 512;

const GlyphAtlasItem = struct {};

pub const GlyphAtlas = struct {
    arena: std.heap.ArenaAllocator,
    by_insertion: std.ArrayList(*GlyphAtlasItem) = .empty,
    sorted: std.ArrayList(*GlyphAtlasItem) = .empty,

    packer_nodes: []skyline.SkylineNode,
    packer: *skyline.SkylinePacker,

    pub fn init(allocator: std.mem.Allocator) !GlyphAtlas {
        var arena = std.heap.ArenaAllocator.init(allocator);
        errdefer arena.deinit();

        const packer_nodes = try arena.allocator()
            .alloc(skyline.SkylineNode, atlas_w);
        errdefer arena.allocator().free(packer_nodes);

        const packer = try arena.allocator().create(skyline.SkylinePacker);
        errdefer arena.allocator().destroy(packer);

        packer.* = .{};
        try packer.init(atlas_w, atlas_h, packer_nodes);
        errdefer packer.deinit();

        return .{
            .arena = arena,
            .packer_nodes = packer_nodes,
            .packer = packer,
        };
    }

    pub fn deinit(self: *GlyphAtlas) void {
        self.packer.deinit();
        self.arena.allocator().destroy(self.packer);

        self.arena.allocator().free(self.packer_nodes);
        self.arena.deinit();
    }
};

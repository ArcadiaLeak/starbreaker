const std = @import("std");

const shape = @import("glyph_shape_obj.zig");
const typo_clib = @import("typographer_extern.zig");
const typographer = @import("typographer.zig");
const skyline = @import("skyline_packer.zig");

const atlas_w: c_int = 512;
const atlas_h: c_int = 512;

const GlyphAtlasItem = struct {
    ft_glyph: typo_clib.FT_Glyph,
    glyph_id: typo_clib.hb_codepoint_t,
    subpixel_phase: c_int,
    atlas_position: [3]u32 = .{ 0, 0, 0 },
    lsb_delta: f64 = 0,
    rsb_delta: f64 = 0,

    fn init(
        font_manager: *typographer.FontManager,
        glyph_id: typo_clib.hb_codepoint_t,
        phase: c_int,
    ) !GlyphAtlasItem {
        const ft_glyph: typo_clib.FT_Glyph =
            try font_manager.ftGetGlyph(glyph_id, phase);
        return .{
            .ft_glyph = ft_glyph,
            .glyph_id = glyph_id,
            .subpixel_phase = phase,
        };
    }

    fn deinit(self: *GlyphAtlasItem) void {
        typo_clib.FT_Done_Glyph(self.ft_glyph);
    }
};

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

    pub fn ensureSatisfies(
        self: *GlyphAtlas,
        font_manager: *typographer.FontManager,
        shape_obj: *shape.GlyphShapeObj,
    ) !void {
        _ = self;
        const buffer_len: c_uint =
            typo_clib.hb_buffer_get_length(shape_obj.hb_buffer);
        const glyph_infos = typo_clib.hb_buffer_get_glyph_infos(
            shape_obj.hb_buffer,
            null,
        )[0..buffer_len];

        const atlas_item = try GlyphAtlasItem.init(
            font_manager,
            glyph_infos[0].codepoint,
            0,
        );
        const bitmap_glyph: typo_clib.FT_BitmapGlyph =
            try typographer.asBitmapGlyph(atlas_item.ft_glyph);
        _ = bitmap_glyph;
    }
};

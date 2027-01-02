const std = @import("std");

const shape = @import("glyph_shape_obj.zig");
const typographer_c = @import("typographer_extern.zig");
const typographer = @import("typographer.zig");
const skyline = @import("skyline_packer.zig");

const atlas_w: c_int = 512;
const atlas_h: c_int = 512;

const GlyphCacheLabel = struct {
    glyph_id: typographer_c.hb_codepoint_t,
    subpixel_phase: c_int,
};

fn compareAtlasLabel(
    key: GlyphCacheLabel,
    item: *GlyphAtlasItem,
) std.math.Order {
    const by_id = std.math.order(key.glyph_id, item.glyph_id);
    return if (by_id == .eq)
        std.math.order(key.subpixel_phase, item.subpixel_phase)
    else
        by_id;
}

const GlyphAtlasItem = struct {
    ft_glyph: typographer_c.FT_Glyph = null,
    glyph_id: typographer_c.hb_codepoint_t,
    subpixel_phase: c_int,
    atlas_position: [3]u32 = .{ 0, 0, 0 },
    lsb_delta: f64 = 0,
    rsb_delta: f64 = 0,

    fn deinit(self: *GlyphAtlasItem) void {
        if (self.ft_glyph) |ft_glyph| typographer_c.FT_Done_Glyph(ft_glyph);
        self.ft_glyph = null;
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

        for (self.by_insertion.items) |atlas_item| {
            atlas_item.deinit();
            self.arena.allocator().destroy(atlas_item);
        }
        self.arena.deinit();
    }

    pub fn ensureSatisfies(
        self: *GlyphAtlas,
        allocator: std.mem.Allocator,
        font_manager: *typographer.FontManager,
        shape_obj: *shape.GlyphShapeObj,
    ) !bool {
        const buffer_len: c_uint =
            typographer_c.hb_buffer_get_length(shape_obj.hb_buffer);
        const glyph_infos = typographer_c.hb_buffer_get_glyph_infos(
            shape_obj.hb_buffer,
            null,
        )[0..buffer_len];
        var ever_inserted: bool = false;
        for (shape_obj.glyph_steps.items, glyph_infos) |step, glyph_info| {
            const atlas_label = GlyphCacheLabel{
                .glyph_id = glyph_info.codepoint,
                .subpixel_phase = step.subpixel_phase,
            };
            const index: ?usize = std.sort.binarySearch(
                *GlyphAtlasItem,
                self.sorted.items,
                atlas_label,
                compareAtlasLabel,
            );
            if (index != null)
                continue;
            var ft_glyph = try font_manager.ftGetGlyph(
                glyph_info.codepoint,
                step.subpixel_phase,
            );
            defer if (ft_glyph) |glyph| typographer_c.FT_Done_Glyph(glyph);

            const ft_bitmap_glyph: typographer_c.FT_BitmapGlyph =
                try typographer.asBitmapGlyph(ft_glyph);
            if (ft_bitmap_glyph.*.bitmap.width == 0 or
                ft_bitmap_glyph.*.bitmap.rows == 0)
                continue;
            const ft_face = typographer_c.hb_ft_font_get_ft_face(
                font_manager.hb_font,
            );

            const atlas_item = try self.arena.allocator()
                .create(GlyphAtlasItem);
            errdefer self.arena.allocator().destroy(atlas_item);
            atlas_item.* = .{
                .glyph_id = glyph_info.codepoint,
                .subpixel_phase = step.subpixel_phase,
            };
            const glyph_slot: typographer_c.FT_GlyphSlot =
                ft_face.*.glyph;
            atlas_item.lsb_delta =
                @as(f64, @floatFromInt(glyph_slot.*.lsb_delta)) / 64.0;
            atlas_item.rsb_delta =
                @as(f64, @floatFromInt(glyph_slot.*.rsb_delta)) / 64.0;
            std.mem.swap(
                typographer_c.FT_Glyph,
                &atlas_item.ft_glyph,
                &ft_glyph,
            );
            try self.by_insertion.append(allocator, atlas_item);

            const sorted_idx: usize = std.sort.lowerBound(
                *GlyphAtlasItem,
                self.sorted.items,
                atlas_label,
                compareAtlasLabel,
            );
            try self.sorted.insert(
                allocator,
                sorted_idx,
                atlas_item,
            );
            ever_inserted = true;
        }
        return ever_inserted;
    }
};

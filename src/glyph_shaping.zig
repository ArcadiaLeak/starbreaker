const font = @import("font_manager.zig");

pub const GlyphShapeItem = struct {
    shape_str: []const u8 = "",
    next: ?*GlyphShapeItem = null,
    prev: ?*GlyphShapeItem = null,
};

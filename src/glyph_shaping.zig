const std = @import("std");
const font = @import("font_extern.zig");

pub const GlyphShapeItem = struct {
    shape_str: []const u8 = "",
    list_node: std.DoublyLinkedList.Node = .{},
    hb_buffer: *font.hb_buffer_t,

    pub fn init(self: *GlyphShapeItem) !void {
        self.* = .{ .hb_buffer = font.hb_buffer_create().? };
    }

    pub fn reshapeText(self: *GlyphShapeItem, hb_font: *font.hb_font_t) !void {
        font.hb_buffer_reset(self.hb_buffer);
        const text_len: c_int = @intCast(self.shape_str.len);
        const text_offset: c_int = 0;
        font.hb_buffer_add_utf8(
            self.hb_buffer,
            self.shape_str.ptr,
            text_len,
            text_offset,
            text_len,
        );
        font.hb_buffer_guess_segment_properties(self.hb_buffer);
        font.hb_shape(hb_font, self.hb_buffer, null, 0);
    }
};

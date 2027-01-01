const icu = @import("icuuc_extern.zig");
const typographer = @import("typographer_extern.zig");
const std = @import("std");

const CodepointInfo = struct {
    byte_offset: u32,
    codepoint: u32,
};
fn writeCodepointInfo(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(CodepointInfo),
    input_str: []const u8,
) !void {
    _ = allocator;
    _ = out;
    var status: icu.UErrorCode = icu.U_ZERO_ERROR;
    const utext: *icu.UText = icu.utext_openUTF8_78(
        null,
        input_str.ptr,
        @intCast(input_str.len),
        &status,
    );
    if (icu.U_FAILURE(status))
        return error.utextOpenFailed;
    defer _ = icu.utext_close_78(utext);
}

pub const GlyphShapeObj = struct {
    allocator: std.mem.Allocator,
    shape_str: []const u8 = "",
    list_node: std.DoublyLinkedList.Node = .{},
    hb_buffer: *typographer.hb_buffer_t,

    codepoint_infos: std.ArrayList(CodepointInfo) = .empty,

    pub fn init(
        self: *GlyphShapeObj,
        allocator: std.mem.Allocator,
    ) !void {
        self.* = .{
            .allocator = allocator,
            .hb_buffer = typographer.hb_buffer_create().?,
        };
    }

    pub fn deinit(self: *GlyphShapeObj) void {
        self.codepoint_infos.deinit(self.allocator);
    }

    pub fn reshapeText(self: *GlyphShapeObj, hb_font: *typographer.hb_font_t) !void {
        typographer.hb_buffer_reset(self.hb_buffer);
        const text_len: c_int = @intCast(self.shape_str.len);
        const text_offset: c_int = 0;
        typographer.hb_buffer_add_utf8(
            self.hb_buffer,
            self.shape_str.ptr,
            text_len,
            text_offset,
            text_len,
        );
        typographer.hb_buffer_guess_segment_properties(self.hb_buffer);
        typographer.hb_shape(hb_font, self.hb_buffer, null, 0);
        try writeCodepointInfo(
            self.allocator,
            &self.codepoint_infos,
            self.shape_str,
        );
    }
};

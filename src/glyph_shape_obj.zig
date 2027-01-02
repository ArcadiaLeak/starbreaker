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
    var status: icu.UErrorCode = icu.U_ZERO_ERROR;
    const utext: *icu.UText = icu.utext_openUTF8_78(
        null,
        input_str.ptr,
        @intCast(input_str.len),
        &status,
    );
    if (icu.U_FAILURE(status)) return error.utextOpenFailed;
    defer _ = icu.utext_close_78(utext);

    while (true) {
        const byte_offset: i64 = icu.utext_getNativeIndex_78(utext);
        const codepoint: icu.UChar32 = icu.utext_next32_78(utext);
        if (codepoint == icu.U_SENTINEL)
            break;
        const codepoint_info: *CodepointInfo =
            try out.addOne(allocator);
        codepoint_info.byte_offset = @intCast(byte_offset);
        codepoint_info.codepoint = @intCast(codepoint);
    }
}

fn getPositionInPixels(pos: typographer.hb_position_t) f64 {
    const glyph_position_unit: f64 = 1.0 / 64.0;
    return @as(f64, @floatFromInt(pos)) * glyph_position_unit;
}

const GlyphCaretStep = struct {
    pen_position: f64 = 0,
    pen_advance: f64 = 0,
    horz_offset: f64 = 0,
    vert_offset: f64 = 0,
    horz_position: f64 = 0,
    subpixel_phase: c_int = 0,
};

pub const GlyphShapeObj = struct {
    shape_str: []const u8 = "",
    list_node: std.DoublyLinkedList.Node = .{},
    hb_buffer: *typographer.hb_buffer_t,

    codepoint_infos: std.ArrayList(CodepointInfo) = .empty,
    glyph_steps: std.ArrayList(GlyphCaretStep) = .empty,

    pub fn init(self: *GlyphShapeObj) !void {
        self.* = .{ .hb_buffer = typographer.hb_buffer_create().? };
    }

    pub fn deinit(self: *GlyphShapeObj, allocator: std.mem.Allocator) void {
        self.codepoint_infos.deinit(allocator);
    }

    pub fn reshapeText(
        self: *GlyphShapeObj,
        allocator: std.mem.Allocator,
        hb_font: *typographer.hb_font_t,
    ) !void {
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
            allocator,
            &self.codepoint_infos,
            self.shape_str,
        );
        try self.writeGlyphSteps(allocator);
    }

    fn writeGlyphSteps(
        self: *GlyphShapeObj,
        allocator: std.mem.Allocator,
    ) !void {
        const buffer_len: c_uint =
            typographer.hb_buffer_get_length(self.hb_buffer);
        const positions = typographer.hb_buffer_get_glyph_positions(
            self.hb_buffer,
            null,
        )[0..buffer_len];
        var current_pen: f64 = 0;
        for (positions) |position| {
            const step: *GlyphCaretStep = try self.glyph_steps.addOne(allocator);
            step.horz_offset = getPositionInPixels(position.x_offset);
            step.horz_position = current_pen + step.horz_offset;
            step.pen_position = current_pen;
            const subpixel_phase_count: f64 = 4;
            const phase: f64 = subpixel_phase_count *
                (step.horz_position - @trunc(step.horz_position));
            step.subpixel_phase = @intFromFloat(@round(phase));
            step.vert_offset = getPositionInPixels(position.y_offset);
            step.pen_advance = getPositionInPixels(position.x_advance);
            current_pen += step.pen_advance;
        }
    }
};

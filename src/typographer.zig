const clib = @import("typographer_extern.zig");

pub fn asBitmapGlyph(ft_glyph: clib.FT_Glyph) !clib.FT_BitmapGlyph {
    return if (ft_glyph.*.format == clib.FT_GLYPH_FORMAT_BITMAP)
        @ptrCast(@alignCast(ft_glyph))
    else
        error.CastToBitmapGlyphFailed;
}

pub const FontManager = struct {
    ft_library: clib.FT_Library = null,
    hb_font: *clib.hb_font_t = undefined,
    display_scale: f64 = 1.0,

    fn ftNewFace(ft_library: clib.FT_Library) !clib.FT_Face {
        var ft_face: clib.FT_Face = undefined;
        const ft_error = clib.FT_New_Face(
            ft_library,
            "assets/DejaVuSans.ttf",
            0,
            &ft_face,
        );
        return if (ft_error == 0) ft_face else error.NewFaceFailed;
    }

    fn ftSetCharSize(
        ft_face: clib.FT_Face,
        display_scale: f64,
        char_width: clib.FT_F26Dot6,
        char_height: clib.FT_F26Dot6,
    ) !void {
        const resolution: clib.FT_UInt = @intFromFloat(96.0 * display_scale);
        const ft_error = clib.FT_Set_Char_Size(
            ft_face,
            char_width,
            char_height,
            resolution,
            resolution,
        );
        if (ft_error != 0)
            return error.SetCharSizeFailed;
    }

    pub fn ftGetGlyph(
        self: *const FontManager,
        glyph_id: clib.hb_codepoint_t,
        phase: c_int,
    ) !clib.FT_Glyph {
        const ft_face: clib.FT_Face = clib.hb_ft_font_get_ft_face(self.hb_font);
        var errcode: clib.FT_Error = clib.FT_Load_Glyph(
            ft_face,
            glyph_id,
            clib.FT_LOAD_DEFAULT | clib.FT_LOAD_TARGET_LIGHT,
        );
        if (errcode != 0)
            return error.FTLoadGlyphFailed;
        var ft_glyph: clib.FT_Glyph = null;
        errcode = clib.FT_Get_Glyph(ft_face.*.glyph, &ft_glyph);
        if (errcode != 0)
            return error.FTGetGlyphFailed;
        errdefer clib.FT_Done_Glyph(ft_glyph);
        const origin = clib.FT_Vector{
            .x = @as(clib.FT_Pos, @intCast(phase)) * 16,
            .y = 0,
        };
        errcode = clib.FT_Glyph_To_Bitmap(
            &ft_glyph,
            clib.FT_RENDER_MODE_NORMAL,
            &origin,
            1,
        );
        if (errcode != 0)
            return error.FTGlyphToBitmapFailed;
        return ft_glyph;
    }

    pub fn init(self: *FontManager) !void {
        if (clib.FT_Init_FreeType(&self.ft_library) != 0)
            return error.FreeTypeInitFailed;
        errdefer _ = clib.FT_Done_FreeType(self.ft_library);

        const ft_face = try ftNewFace(self.ft_library);
        defer _ = clib.FT_Done_Face(ft_face);

        try ftSetCharSize(ft_face, self.display_scale, 0, 10 * 64);
        self.hb_font = clib.hb_ft_font_create_referenced(ft_face) orelse
            return error.HarfBuzzFontCreateFailed;
    }

    pub fn deinit(self: *FontManager) void {
        clib.hb_font_destroy(self.hb_font);

        if (self.ft_library) |ft_library|
            _ = clib.FT_Done_FreeType(ft_library);
        self.ft_library = null;
    }
};

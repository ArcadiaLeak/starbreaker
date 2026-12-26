const font = @import("font_extern.zig");

pub const FontManager = struct {
    ft_library: font.FT_Library = null,
    hb_font: ?*font.hb_font_t = null,
    display_scale: f64 = 1.0,

    fn ftNewFace(ft_library: font.FT_Library) !font.FT_Face {
        var ft_face: font.FT_Face = undefined;
        const ft_error = font.FT_New_Face(
            ft_library,
            "assets/DejaVuSans.ttf",
            0,
            &ft_face,
        );
        return if (ft_error == 0) ft_face else error.NewFaceFailed;
    }

    fn ftSetCharSize(
        ft_face: font.FT_Face,
        display_scale: f64,
        char_width: font.FT_F26Dot6,
        char_height: font.FT_F26Dot6,
    ) !void {
        const resolution: font.FT_UInt = @intFromFloat(96.0 * display_scale);
        const ft_error = font.FT_Set_Char_Size(
            ft_face,
            char_width,
            char_height,
            resolution,
            resolution,
        );
        if (ft_error != 0)
            return error.SetCharSizeFailed;
    }

    pub fn init(self: *FontManager) !void {
        if (font.FT_Init_FreeType(&self.ft_library) != 0)
            return error.FreeTypeInitFailed;
        errdefer _ = font.FT_Done_FreeType(self.ft_library);

        const ft_face = try ftNewFace(self.ft_library);
        defer _ = font.FT_Done_Face(ft_face);

        try ftSetCharSize(ft_face, self.display_scale, 0, 10 * 64);
        self.hb_font = font.hb_ft_font_create_referenced(ft_face) orelse
            return error.HarfBuzzFontCreateFailed;
    }

    pub fn deinit(self: *FontManager) void {
        if (self.hb_font) |hb_font| font.hb_font_destroy(hb_font);
        self.hb_font = null;

        if (self.ft_library) |ft_library|
            _ = font.FT_Done_FreeType(ft_library);
        self.ft_library = null;
    }
};

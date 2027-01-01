const clib = @import("typographer_extern.zig");

pub const FontManager = struct {
    ft_library: clib.FT_Library = null,
    hb_font: ?*clib.hb_font_t = null,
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
        if (self.hb_font) |hb_font| clib.hb_font_destroy(hb_font);
        self.hb_font = null;

        if (self.ft_library) |ft_library|
            _ = clib.FT_Done_FreeType(ft_library);
        self.ft_library = null;
    }
};

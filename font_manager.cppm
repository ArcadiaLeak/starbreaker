module;
#include <freetype/freetype.h>
#include <harfbuzz/hb.h>
export module starbreaker.font_manager;

export struct FontManager
{
  FT_Library ftlibrary = nullptr;
  hb_font_t *hbfont = nullptr;
  double display_scale = 1.0;

  void Setup();
  void Cleanup();
};

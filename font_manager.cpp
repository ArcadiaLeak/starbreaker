module;
#include <freetype/freetype.h>
#include <harfbuzz/hb-ft.h>
#include <harfbuzz/hb.h>
module starbreaker.font_manager;
import std;

void FontManager::Setup()
{
  FT_Init_FreeType(&ftlibrary);
  FT_Face ftface = nullptr;
  if (FT_New_Face(ftlibrary, "assets/DejaVuSans.ttf", 0, &ftface))
    std::terminate();
  FT_UInt fontdpi = static_cast<FT_UInt>(96.0 * display_scale);
  if (FT_Set_Char_Size(ftface, 0, 10 * 64, fontdpi, fontdpi))
    std::terminate();
  hbfont = hb_ft_font_create_referenced(ftface);
  FT_Done_Face(ftface);
}

void FontManager::Cleanup()
{
  if (hbfont)
    hb_font_destroy(hbfont);
  hbfont = nullptr;
  if (ftlibrary)
    FT_Done_FreeType(ftlibrary);
  ftlibrary = nullptr;
}

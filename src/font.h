#ifndef FONT_H
#define FONT_H

typedef struct Font Font;
struct Font {
  String8 chars;
  Image atlas;
  u32 glyph_w;
  u32 glyph_h;
  u32 **glyph_data_from_char_idx_table;
};

internal Font font_load_from_image_file_path(Arena *arena, String8 path, u32 glyph_w, u32 glyph_h, String8 chars);

#endif // FONT_H

#ifndef FONT_C
#define FONT_C

internal Font
font_load_from_image_file_path(Arena *arena, String8 path, u32 glyph_w, u32 glyph_h, String8 chars) {
  Font font = {0};
  font.chars = str8_copy(arena, chars);
  font.atlas = image_load(arena, path);
  font.glyph_w = glyph_w;
  font.glyph_h = glyph_h;
  font.glyph_data_from_char_idx_table = push_array(arena, u32 *, font.chars.size);
  u32 num_glyph_x = font.atlas.w/glyph_w;
  for (u32 idx = 0; idx < chars.size; idx += 1) {
    u32 glyph_x = (idx%num_glyph_x);
    u32 glyph_y = (idx/num_glyph_x);
    font.glyph_data_from_char_idx_table[idx] = (u32 *)font.atlas.data + glyph_y*glyph_h*font.atlas.w + glyph_x*glyph_w;
  }
  return(font);
}

#endif // FONT_C

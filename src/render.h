#ifndef RENDER_H
#define RENDER_H

/////////////////
// NOTE: Textures

typedef struct R_Texture R_Texture;
struct R_Texture {
  s32 w;
  s32 h;
  s32 pitch;
  u32 *data;
};

//////////////////////
// NOTE: Color Helpers

internal u32 argb_pack(u8 r, u8 g, u8 b, u8 a);
internal void argb_unpack(u32 color, u8 *r, u8 *g, u8 *b, u8 *a);
internal u32 argb_from_normal(Vector4 n);
internal Vector4 normal_from_argb(u32 color);
internal u32 linear_color_blend(u32 c0, u32 c1);

/////////////////
// NOTE: Textures

internal R_Texture r_texture_from_font_glyph(Font font, u8 c);
internal R_Texture r_texture_alloc(Arena *arena, u32 w, u32 h);

///////////////////
// NOTE: Draw Calls

internal void r_clear(R_Texture render, u32 color);
internal void r_rect(R_Texture render, s32 x0, s32 y0, s32 x1, s32 y1, u32 color);
internal void r_texture(R_Texture render, s32 x0, s32 y0, s32 x1, s32 y1, R_Texture texture);
internal void r_texture_mask(R_Texture render, s32 x0, s32 y0, s32 x1, s32 y1, R_Texture texture, u32 mask);
internal void r_texture_color_mask(R_Texture render, s32 x0, s32 y0, s32 x1, s32 y1, R_Texture texture, Vector4 color, u32 mask);
internal void r_char(R_Texture target, s32 x, s32 y, u8 c, Font font);
internal void r_char_mask(R_Texture target, s32 x, s32 y, u8 c, Font font, u32 mask);
internal void r_char_color_mask(R_Texture target, s32 x, s32 y, u8 c, Font font, Vector4 color, u32 mask);
internal void r_text(R_Texture target, s32 x, s32 y, String8 text, Font font);
internal void r_text_mask(R_Texture target, s32 x, s32 y, String8 text, Font font, u32 mask);
internal void r_text_color_mask(R_Texture target, s32 x, s32 y, String8 text, Font font, Vector4 color, u32 mask);

////////////////
// NOTE: Windows

internal void r_window_blit(WM_Window handle, R_Texture texture);

#endif // RENDER_H

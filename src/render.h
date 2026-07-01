#ifndef RENDER_H
#define RENDER_H

//////////////
// NOTE: Types

typedef struct R_Texture R_Texture;
struct R_Texture {
  s32 w;
  s32 h;
  s32 pitch;
  u32 *data;
};

typedef u32 R_Flags;
enum {
  R_FLAG_MASK_COLOR = (1<<0),
};

typedef enum R_Method {
  R_METHOD_COPY,
  R_METHOD_BLEND,
} R_Method;

typedef struct R_Setup_Desc R_Setup_Desc;
struct R_Setup_Desc {
  R_Flags flags;
  R_Method method;
  u32 color_mask;
};

typedef struct R_State R_State;
struct R_State {
  Arena *arena;
  R_Method method;
  b32 mask_color;
  u32 color_mask;
};

////////////////
// NOTE: Globals

global R_State *r_state = 0;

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

//////////////////////////////
// NOTE: Main State Init/Setup

internal void r_init(void);
internal void r_setup(R_Setup_Desc *desc);

///////////////////
// NOTE: Draw Calls

internal void r_clear(R_Texture render, u32 color);
internal void r_rect(R_Texture render, s32 x0, s32 y0, s32 x1, s32 y1, u32 color);
internal void r_texture(R_Texture render, R_Texture texture, s32 x0, s32 y0, s32 x1, s32 y1, Vector4 color);
internal void r_char(R_Texture render, Font font, u8 c, s32 x, s32 y, Vector4 color);
internal void r_text(R_Texture render, Font font, String8 text, s32 x, s32 y, Vector4 color);

////////////////
// NOTE: Windows

internal void r_window_blit(WM_Window handle, R_Texture texture);

#endif // RENDER_H

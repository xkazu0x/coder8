#ifndef RENDER_C
#define RENDER_C

//////////////////////
// NOTE: Color Helpers

internal u32
argb_pack(u8 r, u8 g, u8 b, u8 a) {
  u32 result = ((a << 24) | (r << 16) | (g << 8) | (b << 0));
  return(result);
}

internal void
argb_unpack(u32 color, u8 *r, u8 *g, u8 *b, u8 *a) {
  *a = ((color >> 24) & 0xff);
  *r = ((color >> 16) & 0xff);
  *g = ((color >>  8) & 0xff);
  *b = ((color >>  0) & 0xff);
}

internal u32
argb_from_normal(Vector4 n) {
  u8 r = (u8)(255.0f*n.r);
  u8 g = (u8)(255.0f*n.g);
  u8 b = (u8)(255.0f*n.b);
  u8 a = (u8)(255.0f*n.a);
  u32 result = argb_pack(r, g, b, a);
  return(result);
}

internal Vector4
normal_from_argb(u32 color) {
  u8 r, g, b, a;
  argb_unpack(color, &r, &g, &b, &a);
  Vector4 result = {r/255.0f, g/255.0f, b/255.0f, a/255.0f};
  return(result);
}

internal u32
linear_color_blend(u32 c0, u32 c1) {
  u8 r0, g0, b0, a0;
  u8 r1, g1, b1, a1;
  argb_unpack(c0, &r0, &g0, &b0, &a0);
  argb_unpack(c1, &r1, &g1, &b1, &a1);
  f32 t = a1/255.0f;
  u8 r = (u8)(r0 + t*(r1 - r0));
  u8 b = (u8)(b0 + t*(b1 - b0));
  u8 g = (u8)(g0 + t*(g1 - g0));
  u8 a = a0;
  u32 result = argb_pack(r, g, b, a);
  return(result);
}

/////////////////
// NOTE: Textures

internal R_Texture
r_texture_from_font_glyph(Font font, u8 c) {
  R_Texture result = {0};
  result.w = font.glyph_w;
  result.h = font.glyph_h;
  result.pitch = font.atlas.w;
  u64 char_idx = str8_find_first(font.chars, c);
  result.data = font.glyph_data_from_char_idx_table[char_idx];
  return(result);
}

internal R_Texture
r_texture_alloc(Arena *arena, u32 w, u32 h) {
  R_Texture result = {0};
  result.w = w;
  result.h = h;
  result.pitch = w;
  result.data = push_array(arena, u32, w*h);
  return(result);
}

//////////////////////////////
// NOTE: Main State Init/Setup

internal void
r_init(void) {
  Arena *arena = arena_alloc();
  r_state = push_array(arena, R_State, 1);
  r_state->arena = arena;

  // NOTE: default values
  r_state->method = R_METHOD_COPY;
  r_state->mask_color = 0;
  r_state->color_mask = 0;
}

internal void
r_setup(R_Setup_Desc *desc) {
  r_state->method = desc->method;
  r_state->mask_color = (desc->flags & R_FLAG_MASK_COLOR);
  r_state->color_mask = desc->color_mask;
}

///////////////////
// NOTE: Draw Calls

internal void
r_clear(R_Texture render, u32 color) {
  u32 *row = render.data;
  for (s32 y = 0; y < render.h; y += 1) {
    u32 *pixel = row;
    for (s32 x = 0; x < render.w; x += 1) {
      *pixel++ = color;
    }
    row += render.pitch;
  }
}

internal void
r_rect(R_Texture render, s32 x0, s32 y0, s32 x1, s32 y1, u32 color) {
  if (x0 > x1) swap_t(s32, x0, x1);
  if (y0 > y1) swap_t(s32, y0, y1);
  s32 min_x = x0;
  s32 min_y = y0;
  s32 max_x = x1;
  s32 max_y = y1;
  if (min_x < 0) min_x = 0;
  if (min_y < 0) min_y = 0;
  if (max_x > render.w) max_x = render.w;
  if (max_y > render.h) max_y = render.h;
  u32 *row = render.data + min_y*render.pitch + min_x;
  for (s32 y = min_y; y < max_y; y += 1) {
    u32 *pixel = row;
    for (s32 x = min_x; x < max_x; x += 1) {
      *pixel++ = color;
    }
    row += render.pitch;
  }
}

internal void
r_texture(R_Texture render, R_Texture texture, s32 x0, s32 y0, s32 x1, s32 y1, Vector4 color) {
  if (x0 > x1) swap_t(s32, x0, x1);
  if (y0 > y1) swap_t(s32, y0, y1);
  s32 min_x = x0;
  s32 min_y = y0;
  s32 max_x = x1;
  s32 max_y = y1;
  f32 dx = (f32)(max_x - min_x);
  f32 dy = (f32)(max_y - min_y);
  if (min_x < 0) min_x = 0;
  if (min_y < 0) min_y = 0;
  if (max_x > render.w) max_x = render.w;
  if (max_y > render.h) max_y = render.h;
  u32 *src_row = texture.data;
  u32 *dst_row = render.data + min_y*render.pitch + min_x;
  for (s32 y = min_y; y < max_y; y += 1) {
    f32 ny = (y - min_y)/dy;
    s32 yy = (s32)(ny*texture.h);
    u32 *src_pixel = src_row + yy*texture.pitch;
    u32 *dst_pixel = dst_row;
    for (s32 x = min_x; x < max_x; x += 1) {
      f32 nx = (x - min_x)/dx;
      s32 xx = (s32)(nx*texture.w);
      u32 src_color = *(src_pixel + xx);
      b32 draw_pixel = 1;
      if (r_state->mask_color) {
        if (src_color == r_state->color_mask) {
          draw_pixel = 0;
        }
      }
      if (draw_pixel) {
        // NOTE: color multiply
        u8 r, g, b, a;
        argb_unpack(src_color, &r, &g, &b, &a);
        r = (u8)(r*color.r);
        g = (u8)(g*color.g);
        b = (u8)(b*color.b);
        a = (u8)(a*color.a);

        // NOTE: render method
        switch (r_state->method) {
          case R_METHOD_COPY: {
            *dst_pixel = argb_pack(r, g, b, a);
          } break;
          case R_METHOD_BLEND: {
            u8 rr, gg, bb, aa;
            argb_unpack(*dst_pixel, &rr, &gg, &bb, &aa);
            f32 t = a/255.0f;
            r = (u8)(rr + t*(r - rr));
            b = (u8)(bb + t*(b - bb));
            g = (u8)(gg + t*(g - gg));
            a = aa;
            *dst_pixel = argb_pack(r, g, b, a);
          } break;
        }
      }

      dst_pixel += 1;
    }
    dst_row += render.pitch;
  }
}

internal void
r_char(R_Texture render, Font font, u8 c, s32 x, s32 y, Vector4 color) {
  R_Texture texture = r_texture_from_font_glyph(font, c);
  r_texture(render, texture, x, y, x+texture.w, y+texture.h, color);
}

internal void
r_text(R_Texture render, Font font, String8 text, s32 x, s32 y, Vector4 color) {
  s32 xx = x;
  for_each_index(idx, text.len) {
    r_char(render, font, text.str[idx], xx, y, color);
    xx += font.glyph_w;
  }
}

////////////////
// NOTE: Windows

internal void
r_window_blit(WM_Window handle, R_Texture texture) {
  BITMAPINFO bitmap_info = {0};
  bitmap_info.bmiHeader.biSize = sizeof(bitmap_info.bmiHeader);
  bitmap_info.bmiHeader.biWidth = texture.w;
  bitmap_info.bmiHeader.biHeight = -((s32)texture.h);
  bitmap_info.bmiHeader.biPlanes = 1;
  bitmap_info.bmiHeader.biBitCount = 32;
  bitmap_info.bmiHeader.biCompression = BI_RGB;

  Vector2_S32 window_size = wm_window_get_size(handle);

  s32 display_w = (s32)(texture.w*((f32)window_size.y/(f32)texture.h));
  s32 display_h = (s32)(texture.h*((f32)window_size.x/(f32)texture.w));

  if (window_size.x >= display_w) {
    display_h = window_size.y;
  } else {
    display_w = window_size.x;
  }

  s32 x = (window_size.x - display_w)/2;
  s32 y = (window_size.y - display_h)/2;

  StretchDIBits(w32_wm_window_from_handle(handle)->hdc,
                x, y, display_w, display_h,
                0, 0, texture.w, texture.h,
                texture.data, &bitmap_info,
                DIB_RGB_COLORS, SRCCOPY);
}

#endif // RENDER_C

#ifndef IMAGE_C
#define IMAGE_C

////////////////////
// NOTE: Byte Parser

internal Byte_Parser
byte_parser_make(String8 data) {
  Byte_Parser result = {0};
  result.data = data;
  result.ptr = data.str;
  result.opl = data.str + data.len;
  return(result);
}

internal void
byte_parser_reset(Byte_Parser *p) {
  p->ptr = p->data.str;
  p->opl = p->ptr + p->data.len;
}

internal u8
byte_get8(Byte_Parser *p) {
  u8 result = 0;
  if (p->ptr < p->opl) {
    result = *p->ptr++;
  }
  return(result);
}

internal u16
byte_get16le(Byte_Parser *p) {
  u8 lo = byte_get8(p);
  u8 hi = byte_get8(p);
  u16 result = (hi << 8) | lo;
  return(result);
}

internal u32
byte_get32le(Byte_Parser *p) {
  u16 lo = byte_get16le(p);
  u16 hi = byte_get16le(p);
  u32 result = (hi << 16) | lo;
  return(result);
}

////////////
// NOTE: BMP

internal b32
bmp_test(Byte_Parser *p) {
  if (byte_get8(p) != 'B') invalid_path;
  if (byte_get8(p) != 'M') invalid_path;
  byte_get32le(p); // discard filesize
  byte_get16le(p); // discard reserved
  byte_get16le(p); // discard reserved
  byte_get32le(p); // discard data offset
  u32 sz = byte_get32le(p);
  b32 result = (sz == 12 || sz == 40 || sz == 56 || sz == 108 || sz == 124);
  byte_parser_reset(p);
  return(result);
}

internal BMP_Info
bmp_parse(Byte_Parser *p) {
  BMP_Info info = {0};
  u32 hsz;
  if (byte_get8(p) != 'B') invalid_path;
  if (byte_get8(p) != 'M') invalid_path;
  byte_get32le(p); // discard filesize
  byte_get16le(p); // discard reserved
  byte_get16le(p); // discard reserved
  info.off = byte_get32le(p);
  info.hsz = hsz = byte_get32le(p);
  info.r_mask = info.g_mask = info.b_mask = info.a_mask = 0;
  if (hsz != 12 && hsz != 40 && hsz != 56 && hsz != 108 && hsz != 124) invalid_path;
  if (hsz == 12) {
    info.w = byte_get16le(p);
    info.h = byte_get16le(p);
  } else {
    info.w = byte_get32le(p);
    info.h = byte_get32le(p);
  }
  if (byte_get16le(p) != 1) invalid_path;
  info.bpp = byte_get16le(p);
  if (hsz != 12) {
    u32 compress = byte_get32le(p);
    if (compress == 1 || compress == 2) invalid_path;
    if (compress == 3 && info.bpp != 16 && info.bpp != 32) invalid_path;
    if (compress >= 4) invalid_path;
    byte_get32le(p); // discard size of image
    byte_get32le(p); // discard hres
    byte_get32le(p); // discard vres
    byte_get32le(p); // discard colors used
    byte_get32le(p); // discard colors important
    if (hsz == 40) {
      if (info.bpp == 16) {
        info.r_mask = bitmask5 << 11;
        info.g_mask = bitmask6 << 5;
        info.b_mask = bitmask5 << 0;
      } else if (info.bpp == 32) {
        info.r_mask = bitmask8 << 16;
        info.g_mask = bitmask8 << 8;
        info.b_mask = bitmask8 << 0;
        info.a_mask = bitmask8 << 24;
      }
    }
    if (hsz == 56 || hsz == 108 || hsz == 124) {
      if (compress == 0) {
        if (info.bpp == 16) {
          info.r_mask = bitmask5 << 11;
          info.g_mask = bitmask6 << 5;
          info.b_mask = bitmask5 << 0;
        } else if (info.bpp == 32) {
          info.r_mask = bitmask8 << 16;
          info.g_mask = bitmask8 << 8;
          info.b_mask = bitmask8 << 0;
          info.a_mask = bitmask8 << 24;
        }
      } else if (compress == 3) {
        info.r_mask = byte_get32le(p);
        info.g_mask = byte_get32le(p);
        info.b_mask = byte_get32le(p);
        info.a_mask = byte_get32le(p);
      }
    }
    if (hsz == 108 || hsz == 124) {
      byte_get32le(p); // discard color space
      for (u32 i = 0; i < 12; i += 1) {
        byte_get32le(p); // discard color space parameters
      }
      if (hsz == 124) {
        byte_get32le(p); // discard rendering intent
        byte_get32le(p); // discard offset of profile data
        byte_get32le(p); // discard size of profile data
        byte_get32le(p); // discard reserved
      }
    }
  }
  return(info);
}

//////////////
// NOTE: Image

internal Image
image_load(Arena *arena, String8 path) {
  Image result = {0};
  Temp scratch = scratch_begin(&arena, 1);
  String8 data = data_from_file_path(scratch.arena, path);
  if (data.len > 0) {
    Byte_Parser parser = byte_parser_make(data);
    if (!bmp_test(&parser)) invalid_path;
    BMP_Info info = bmp_parse(&parser);
    if (info.bpp != 32) invalid_path;
    result.w = info.w;
    result.h = info.h;
    result.data = push_array(arena, u8, info.w*info.h*(info.bpp/8));
    u32 row_sz = info.w*info.bpp/8;
    u8 *dst = result.data + (info.h - 1)*row_sz;
    u8 *src = data.str + info.off;
    for (u32 i = 0; i < info.h; i += 1) {
      memory_copy(dst, src, row_sz);
      dst -= row_sz;
      src += row_sz;
    }
  }
  return(result);
};

#endif // IMAGE_C

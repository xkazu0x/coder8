#ifndef IMAGE_H
#define IMAGE_H

////////////////////
// NOTE: Byte Parser

typedef struct Byte_Parser Byte_Parser;
struct Byte_Parser {
  String8 stream;
  u8 *ptr;
  u8 *opl;
};

internal Byte_Parser byte_parser_make(String8 data);
internal void byte_parser_reset(Byte_Parser *p);

internal u8  byte_get8(Byte_Parser *p);
internal u16 byte_get16le(Byte_Parser *p);
internal u32 byte_get32le(Byte_Parser *p);

////////////
// NOTE: BMP

typedef struct BMP_Info BMP_Info;
struct BMP_Info {
  u32 w, h, bpp;
  u32 off, hsz;
  u32 r_mask, g_mask, b_mask, a_mask;
};

internal b32      bmp_test(Byte_Parser *p);
internal BMP_Info bmp_parse(Byte_Parser *p);

//////////////
// NOTE: Image

typedef struct Image Image;
struct Image {
  u8 *data;
  u32 w, h;
};

internal Image image_load(Arena *arena, String8 path);

#endif // IMAGE_H

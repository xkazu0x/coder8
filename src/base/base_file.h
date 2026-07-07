#ifndef BASE_FILE_H
#define BASE_FILE_H

///////////////////
// NOTE: File Types

typedef u32 File_Property_Flags;
enum {
  FILE_PROPERTY_FLAG_IS_HIDDEN    = (1<<0),
  FILE_PROPERTY_FLAG_IS_DIRECTORY = (1<<1),
};

typedef u32 File_Flags;
enum {
  FILE_FLAG_READ        = (1<<0),
  FILE_FLAG_WRITE       = (1<<1),
  FILE_FLAG_EXECUTE     = (1<<2),
  FILE_FLAG_APPEND      = (1<<3),
  FILE_FLAG_SHARE_READ  = (1<<4),
  FILE_FLAG_SHARE_WRITE = (1<<5),
  FILE_FLAG_INHERIT     = (1<<6),
};

typedef struct File_Properties File_Properties;
struct File_Properties {
  u64 size;
  File_Property_Flags flags;
};

typedef struct File_Info File_Info;
struct File_Info {
  String8 name;
  File_Properties props;
};

typedef struct File_Iter File_Iter;
struct File_Iter {
  u64 data[1];
};

typedef struct File File;
struct File {
  u64 data[1];
};

///////////////////////
// NOTE: Handle Helpers

internal File file_zero(void);
internal b32  file_match(File a, File b);

/////////////////////
// NOTE: File Helpers

internal String8 str8_from_file_min_max(Arena *arena, File file, u64 min, u64 max);
internal String8 data_from_file_path(Arena *arena, String8 path);

//////////////////////////
// NOTE: @per_os_impl File

// NOTE: files
internal File            file_open(String8 path, File_Flags flags);
internal void            file_close(File file);
internal u64             file_read(File file, u64 min, u64 max, void *out_data);
internal u64             file_write(File file, u64 min, u64 max, void *data);
internal File_Properties file_properties(File file);
internal b32             file_path_move(String8 dst, String8 src);

// NOTE: directory iteration
internal File_Iter file_iter_begin(Arena *arena, String8 path);
internal b32       file_iter_next(Arena *arena, File_Iter handle, File_Info *info_out);
internal void      file_iter_end(File_Iter handle);

#endif // BASE_FILE_H

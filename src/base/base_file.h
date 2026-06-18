#ifndef BASE_FILE_H
#define BASE_FILE_H

///////////////////
// NOTE: File Types

typedef enum File_Flags {
  FILE_FLAG_READ        = (1<<0),
  FILE_FLAG_WRITE       = (1<<1),
  FILE_FLAG_EXECUTE     = (1<<2),
  FILE_FLAG_SHARE_READ  = (1<<3),
  FILE_FLAG_SHARE_WRITE = (1<<4),
  FILE_FLAG_INHERIT     = (1<<5),
} File_Flags;

typedef struct File_Properties File_Properties;
struct File_Properties {
  u64 size;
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

internal String8 string_from_file_min_max(Arena *arena, File file, u64 min, u64 max);
internal String8 data_from_file_path(Arena *arena, String8 path);

//////////////////////////
// NOTE: @per_os_impl File

internal File            file_open(String8 path, File_Flags flags);
internal void            file_close(File file);
internal u64             file_read(File file, u64 min, u64 max, void *out_data);
internal File_Properties properties_from_file(File file);

#endif // BASE_FILE_H

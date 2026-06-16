#include "base/base.h"
#include "base/base.c"

internal void
entry_point(int argc, char **argv) {
  printf("machine: %.*s\n", str8_varg(get_system_info()->machine_name));
  printf("binary_path: %.*s\n", str8_varg(get_process_info()->binary_path));
}

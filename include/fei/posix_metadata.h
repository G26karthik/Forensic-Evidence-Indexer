#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct fei_posix_metadata {
  unsigned permissions;
  long long metadata_changed_unix_seconds;
  char owner[256];
} fei_posix_metadata;

int fei_read_posix_metadata(const char* path, fei_posix_metadata* output);

#ifdef __cplusplus
}
#endif

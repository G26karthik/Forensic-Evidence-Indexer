#include "fei/posix_metadata.h"

#include <pwd.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

int fei_read_posix_metadata(const char* path, fei_posix_metadata* output) {
  struct stat information;
  if (!path || !output || stat(path, &information) != 0) return -1;
  memset(output, 0, sizeof(*output));
  output->permissions = (unsigned)(information.st_mode & 0777);
  output->metadata_changed_unix_seconds = (long long)information.st_ctime;
  {
    const struct passwd* owner = getpwuid(information.st_uid);
    if (owner && owner->pw_name) snprintf(output->owner, sizeof(output->owner), "%s", owner->pw_name);
    else snprintf(output->owner, sizeof(output->owner), "%lu", (unsigned long)information.st_uid);
  }
  return 0;
}

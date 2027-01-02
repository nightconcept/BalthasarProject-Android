// save_durable.h -- the last step of writing a save (docs/ember-saves.md): the folder on the disk, so that a power cut
// after the rename finds the new name. Where the system has no such call it does nothing (Windows renames with
// MOVEFILE_WRITE_THROUGH).
#ifndef CT_SAVE_DURABLE_H
#define CT_SAVE_DURABLE_H
#if !defined(_WIN32) && !defined(__SWITCH__)
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static inline void CtSaveFolderSync(const char* path) {
  char dir[1200];
  const char* slash = strrchr(path, '/');
  if (!slash) snprintf(dir, sizeof dir, ".");
  else snprintf(dir, sizeof dir, "%.*s", (int)(slash - path + 1), path);
  const int fd = open(dir, O_RDONLY);
  if (fd >= 0) { (void)fsync(fd); close(fd); }       // (a refusal leaves the save in place)
}
#else
static inline void CtSaveFolderSync(const char* path) { (void)path; }
#endif
#endif

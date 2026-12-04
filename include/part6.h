#ifndef PART6_H
#define PART6_H

#include "part4.h"

// Remove a closed file or an empty directory from the current directory
void command_rm(FAT32 *fat32, OpenFile files[], const char *name);
void command_rmdir(FAT32 *fat32, OpenFile files[], const char *name);

#endif

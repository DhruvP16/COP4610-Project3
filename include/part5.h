#ifndef PART5_H
#define PART5_H

#include "part4.h"

// Write string to an open file an its current offset
void command_write(FAT32 *fat32, OpenFile files[], const char *name, const char *string);

// Rename file/directory or move it into an exisiting directory
void command_mv(FAT32 *fat32, OpenFile files[], const char *name, const char *destination);

#endif

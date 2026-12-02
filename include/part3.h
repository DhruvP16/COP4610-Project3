#ifndef PART3_H
#define PART3_H

#include "part1.h"

void command_mkdir(FAT32 *fat32, const char *dirname);
void command_creat(FAT32 *fat32, const char *filename);

#endif

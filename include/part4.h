#ifndef PART4_H
#define PART4_H

#include "part2.h"

#define MAX_OPEN_FILES 10

typedef struct {
    DirectoryEntry entry;
    uint32_t parent_cluster;
    uint32_t offset;
    char mode[4];
    char *path;  // Parent path in the image, or NULL for a free slot.
} OpenFile;

// Using exisitng helpers from part4
OpenFile *find_open_file(const FAT32 *fat32, OpenFile files[], const char *name);
OpenFile *require_open_file(const FAT32 *fat32, OpenFile files[], const char *name);


void command_open(const FAT32 *fat32, OpenFile files[], const EntryList *path,
                  const char *name, const char *mode);
void command_close(const FAT32 *fat32, OpenFile files[], const char *name);
void command_lsof(const OpenFile files[]);
void command_lseek(const FAT32 *fat32, OpenFile files[], const char *name, const char *offset);
void command_read(const FAT32 *fat32, OpenFile files[], const char *name, const char *size);
void close_all_files(OpenFile files[]);

#endif

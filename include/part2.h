#ifndef PART2_H
#define PART2_H

#include <stdbool.h>
#include "part1.h"

typedef struct {
    char name[13];  // 8-character base, period, 3-character extension, terminator
    uint32_t cluster;
    uint32_t size;
    bool is_directory;
} DirectoryEntry;

typedef struct {
    DirectoryEntry *items;
    size_t count;
    size_t capacity;
} EntryList;

// A reader sets end when it has all the data it needs, or returns an error.
typedef const char *(*ClusterReader)(FILE *image, uint64_t offset, uint32_t cluster_bytes,
                                     void *context, bool *end);
const char *read_cluster_chain(const FAT32 *fat32, uint32_t cluster,
                               ClusterReader reader, void *context);

const char *read_directory(const FAT32 *fat32, EntryList *entries);
bool names_equal(const char *a, const char *b);
const DirectoryEntry *find_entry(const EntryList *entries, const char *name);

// The path holds each directory below root, starting with the outermost.
void print_prompt(const char *image_name, const EntryList *path);
void command_ls(const FAT32 *fat32);
void command_cd(FAT32 *fat32, EntryList *path, const char *dirname);

#endif

#ifndef PART5_H
#define PART5_H

#include "part3.h"
#include "part4.h"

// Keep the raw directory entry and its position in the image
typedef struct {
    uint8_t name[11];           // FAT32 short name format
    RawDirEntry entry;          // Copy of 32 byte entry on disk
    uint64_t offset;            // Byte position of the entry in the image
    bool found;                 // True when requested entry is found
    uint64_t long_offsets[20];  // Positions of preceding long-name records
    size_t long_count;          // Number of those records
} EntryLocation;


// Shared helpers for locating and updating directory entries
const char *locate_entry(const FAT32 *fat32, uint32_t parent,
                        const char *name, EntryLocation *location);

bool write_entry(FAT32 *fat32, const EntryLocation *location);
bool remove_long_entries(FAT32 *fat32, const EntryLocation *location);
uint32_t entry_cluster(const RawDirEntry *entry);
uint32_t cluster_count(const FAT32 *fat32);
bool has_open_child(FAT32 *fat32, OpenFile files[], uint32_t directory);

// Write string to an open file an its current offset
void command_write(FAT32 *fat32, OpenFile files[], const char *name, const char *string);

// Rename file/directory or move it into an exisiting directory
void command_mv(FAT32 *fat32, OpenFile files[], const char *name, const char *destination);

#endif

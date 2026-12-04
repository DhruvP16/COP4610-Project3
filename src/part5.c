
#include "part5.h"
#include "part3.h"
#include <stdlib.h>
#include <string.h>

// Keep the raw directory entry and its position in the image.
typedef struct {
    uint8_t name[11];           // FAT32 short name format
    RawDirEntry entry;          // copy of 32 byte entry on disk   
    uint64_t offset;            // Byte position of the entry in the image
    bool found;                 // True when the requested entry is found
    uint64_t long_offsets[20];  // Positions of preceding long-name records
    size_t long_count;          // Number of those records
} EntryLocation;


// Search one directory cluster (call by read_cluster() from part2)
static const char *locate_cluster(FILE *image, uint64_t base, uint32_t bytes, void *context, bool *end) {
    
    // Recover search info passed through the callback
    EntryLocation *location = context;

    // Each directory entry occupies 32 bytes
    for (uint32_t i = 0; i < bytes; i += sizeof(RawDirEntry)) {
        RawDirEntry *entry = &location->entry;

        if (fseek(image, (long)(base + i), SEEK_SET) != 0 ||
            fread(entry, sizeof(*entry), 1, image) != 1) {
            return "could not read directory entry";
        }
        // 0 means the end of the used directory entries
        if (entry->DIR_Name[0] == 0) {
            *end = true;
            break;
        }
        // 0xE5 marks a deleted entry, so skip
        if (entry->DIR_Name[0] == 0xE5) {
            location->long_count = 0;
            continue;
        }
        // Remember long-name record in case this short name is moved
        if (entry->DIR_Attr == 0x0F) {
            if (location->long_count < 20) {
                location->long_offsets[location->long_count++] = base + i;
            }
            continue;
        }
        // Skip labels and compare the full 11 byte short name
        if (!(entry->DIR_Attr & 0x08) && memcmp(entry->DIR_Name, location->name, 11) == 0) {
            location->offset = base + i;
            location->found = true;
            *end = true;
            break;
        }
        // Long-name records belonmg to a different short entry
        location->long_count = 0;
    }
    return NULL;
}


// Search a directory chain and return the raw entry and its disk location
static const char *locate_entry(const FAT32 *fat32, uint32_t parent, const char *name, EntryLocation *location) {
    // Reset the result and convert the name to its padded fat32 format
    memset(location, 0, sizeof(*location));
    if (!format_83_name(name, location->name)) 
        return "invalid name";
    return read_cluster_chain(fat32, parent, locate_cluster, location);
}

// Save modfiied directroy entry at its orginial byte position
static bool write_entry(FAT32 *fat32, const EntryLocation *location) {
    return fseek(fat32->image, (long)location->offset, SEEK_SET) == 0 &&
           fwrite(&location->entry, sizeof(RawDirEntry), 1, fat32->image) == 1 &&
           fflush(fat32->image) == 0;
}


// Long names are not supported, remove their old records when changing a short name
static bool remove_long_entries(FAT32 *fat32, const EntryLocation *location) {
    // Mark each associated long-name record as deleted
    for (size_t i = 0; i < location->long_count; i++) {
        if (fseek(fat32->image, (long)location->long_offsets[i], SEEK_SET) != 0 || fputc(0xE5, fat32->image) == EOF) 
            return false;
    }
    return fflush(fat32->image) == 0;
}

// Combine the high and low 16-bit fields into a cluster number
static uint32_t entry_cluster(const RawDirEntry *entry) {
    return (((uint32_t)entry->DIR_FstClusHI << 16) | entry->DIR_FstClusLO) & FAT_MASK;
}

// Split a cluster number into the two fields store ina fat32 entry
static void update_cluster(RawDirEntry *entry, uint32_t cluster) {
    entry->DIR_FstClusHI = (uint16_t)(cluster >> 16);
    entry->DIR_FstClusLO = (uint16_t)cluster;
}

// Calculate the number of data clusters, excluding reserved sectiors and FATs
static uint32_t cluster_count(const FAT32 *fat32) {
    const BPB *bpb = &fat32->bpb;
    uint64_t used = bpb->BPB_RsvdSecCnt + (uint64_t)bpb->BPB_NumFATs * bpb->BPB_FATSz32;
    return (bpb->BPB_TotSec32 - used) / bpb->BPB_SecPerClus;
}

// Free a newly allocated chain if there is not enough space to finish allocation
static void release_chain(FAT32 *fat32, uint32_t cluster) {
    while (cluster >= 2 && cluster < 0x0FFFFFF0) {
        // Save next cluster before marking the current one as free
        uint32_t next = get_fat(fat32, cluster);
        set_fat(fat32, cluster, FAT_FREE);
        cluster = next;
    }
}

// Write a quoted string at the open files curent offset
void command_write(FAT32 *fat32, OpenFile files[], const char *name, const char *string) {
    // Part4 checks the entry is a file and is currently open
    OpenFile *file = require_open_file(fat32, files, name);
    if (!file)
        return;
    if (!strchr(file->mode, 'w')) {
        printf("Error: %s: file is not open for writing\n", name);
        return;
    }

    // Strip the surrounding quotes without writing them into the file
    size_t length = strlen(string);
    if (length < 2 || string[0] != '"' || string[length - 1] != '"') {
        puts("Error: string must be enclosed in quotation marks");
        return;
    }

    // Exclude two qoutation marks
    length -= 2;
    if (length == 0) 
        return;
    // New offset and check the 32-bit fat32 file size limit
    uint64_t end = (uint64_t)file->offset + length;
    if (end > UINT32_MAX) {
        puts("Error: file size exceeds FAT32 limit");
        return;
    }

    // Find the on-disk entry so can update its size and first cluster
    EntryLocation location;
    const char *error = locate_entry(fat32, fat32->current_cluster, name, &location);
    if (error || !location.found) {
        printf("Error: %s\n", error ? error : "file does not exist");
        return;
    }
    uint32_t bytes = (uint32_t)fat32->bpb.BPB_BytsPerSec * fat32->bpb.BPB_SecPerClus;
    uint32_t limit = cluster_count(fat32);
    uint32_t size = file->entry.size;
    if (end > size) 
        size = (uint32_t)end;
    // Round up to find how many clusters the entire fle needs
    uint32_t needed = ((uint64_t)size + bytes - 1) / bytes;
    uint32_t first = file->entry.cluster;
    uint32_t last = 0, count = 0, cluster = first;

    // Count the existing clusters and find the last one in the chain
    while (cluster != 0) {
        if (cluster < 2 || cluster - 2 >= limit || count >= limit) {
            puts("Error: invalid file cluster chain");
            return;
        }
        last = cluster;
        count++;
        cluster = get_fat(fat32, cluster);
        if (cluster >= 0x0FFFFFF8)
            break;
        if (cluster == 0) {
            puts("Error: invalid file cluster chain");
            return;
        }
    }
    // Make sure the exisiting chain can hold the old file size
    if ((uint64_t)count * bytes < file->entry.size || needed > limit) {
        puts("Error: invalid file size or insufficient space");
        return;
    }

    // Allocate any extra clusters before changing existing file data
    // First and last newly allocated clusters
    uint32_t added = 0, tail = 0;
    while (count < needed) {
        uint32_t next = alloc_cluster(fat32);
        if (!next) {
            // Undo the new allocation if run out of free clusters
            release_chain(fat32, added);
            puts("Error: no free clusters");
            return;
        }
        if (tail)
            set_fat(fat32, tail, next);
        else 
            added = next;
        tail = next;
        count++;
    }
    // Attach the new chain to the existing file (or start an empty file)
    if (added) {
        if (last)
            set_fat(fat32, last, added);
        else
            first = added;
    }

    // Find the cluster containing the current file offset
    cluster = first;
    for (uint32_t i = 0; i < file->offset / bytes; i++) {
        cluster = get_fat(fat32, cluster);
    }
    // Offset within this cluster
    uint32_t skip = file->offset % bytes;
    size_t written = 0;
    // Write as much as possible in each cluster before following the FAT
    while (written < length) {
        size_t chunk = bytes - skip;
        if (chunk > length - written) chunk = length - written;
        // Convert the cluster and local offset to a byte position in the image
        uint64_t position = cluster_offset(&fat32->bpb, cluster) + skip;
        if (fseek(fat32->image, (long)position, SEEK_SET) != 0 || fwrite(string + 1 + written, 1, chunk, fat32->image) != chunk) {
            puts("Error: could not write file data");
            return;
        }
        // Continue as byte zero of the next cluster if more data remains
        written += chunk;
        skip = 0;
        if (written < length) 
            cluster = get_fat(fat32, cluster);
    }

    // Update both the on-disk directory entry and the open file table
    update_cluster(&location.entry, first);
    location.entry.DIR_FileSize = size;
    if (!write_entry(fat32, &location)) {
        puts("Error: could not update file entry");
        return;
    }
    // Part4 commnands using the updated info in memory
    file->entry.cluster = first;
    file->entry.size = size;
    file->offset = (uint32_t)end;
}

// Check whether an open file belongs to the directory or one of its children
static bool has_open_child(FAT32 *fat32, OpenFile files[], uint32_t directory) {
    uint32_t root = fat32->bpb.BPB_RootClus;
    uint32_t limit = cluster_count(fat32);
    // Check the parent directory of each open file
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (!files[i].path)
            continue;
        uint32_t parent = files[i].parent_cluster;
        // Follow each parents .. entry until reach the root
        for (uint32_t n = 0; parent != root && parent != 0 && n < limit; n++) {
            if (parent == directory)
                return true;
            RawDirEntry dotdot;
            uint64_t offset = cluster_offset(&fat32->bpb, parent) + sizeof(RawDirEntry);
            if (fseek(fat32->image, (long)offset, SEEK_SET) != 0 || fread(&dotdot, sizeof(dotdot), 1, fat32->image) != 1)
                return true;
            parent = entry_cluster(&dotdot);
        }
    }
    return false;
}

// Rename an entry or move it into an exisiting directory
void command_mv(FAT32 *fat32, OpenFile files[], const char *name, const char *destination) {
    EntryLocation source, target;
    uint32_t parent = fat32->current_cluster;
    const char *error = locate_entry(fat32, parent, name, &source);
    if (error || !source.found) {
        printf("Error: %s\n", error ? error : "source does not exist");
        return;
    }

    bool is_dir = (source.entry.DIR_Attr & DIR_ATTR_DIRECTORY) != 0;
    uint32_t cluster = entry_cluster(&source.entry);
    // Reject open files and directories containing open files
    if (find_open_file(fat32, files, name) || (is_dir && has_open_child(fat32, files, cluster))) {
        puts("Error: close open files before moving");
        return;
    }

    error = locate_entry(fat32, parent, destination, &target);
    if (error) {
        printf("Error: %s\n", error);
        return;
    }

    // If the destination does not exist, rename the original entry
    if (!target.found) {
        memcpy(source.entry.DIR_Name, target.name, 11);
        // Clear the old lowercase name, flags after chaning the short name
        source.entry.DIR_NTRes &= (uint8_t)~0x18;
        if (!write_entry(fat32, &source) || !remove_long_entries(fat32, &source)) {
            puts("Error: could not rename entry");
        }
        return;
    }
    if (!(target.entry.DIR_Attr & DIR_ATTR_DIRECTORY)) {
        puts("Error: destination is a file");
        return;
    }
    uint32_t destination_cluster = entry_cluster(&target.entry);
    // Prevent a directory from becoming its own parent
    if (is_dir && cluster == destination_cluster) {
        puts("Error: cannot move a directory into itself");
        return;
    }

    // Check for a duplicate name in the destination directory
    EntryLocation duplicate;
    error = locate_entry(fat32, destination_cluster, name, &duplicate);
    if (error || duplicate.found) {
        printf("Error: %s\n", error ? error : "entry already exists in destination");
        return;
    }

    // A directory's second entry is .., which must point to its new parent
    EntryLocation dotdot = {0};
    if (is_dir) {
        dotdot.offset = cluster_offset(&fat32->bpb, cluster) + sizeof(RawDirEntry);
        if (fseek(fat32->image, (long)dotdot.offset, SEEK_SET) != 0 ||
            fread(&dotdot.entry, sizeof(RawDirEntry), 1, fat32->image) != 1 ||
            memcmp(dotdot.entry.DIR_Name, "..         ", 11) != 0) {
            puts("Error: invalid parent directory entry");
            return;
        }
    }

    // Reuse the existing create helper without changing the shell's current directory
    FAT32 dest = *fat32;
    dest.current_cluster = destination_cluster;
    if (!add_dir_entry(&dest, source.entry)) {
        puts("Error: could not add entry to destination");
        return;
    }
    // Point a moved directors .. entry to its new parent cluster
    if (is_dir) {
        update_cluster(&dotdot.entry, destination_cluster);
        if (!write_entry(fat32, &dotdot)) {
            puts("Error: could not update parent directory");
            return;
        }
    }
    // Remove the old directory entry, but keep the actual data clusters
    source.entry.DIR_Name[0] = 0xE5;
    if (!write_entry(fat32, &source) || !remove_long_entries(fat32, &source)) {
        puts("Error: could not remove original entry");
    }
}


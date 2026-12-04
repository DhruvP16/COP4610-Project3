#include "part6.h"
#include "part5.h"
#include <stdlib.h>
#include <string.h>

// Check the entire cluster chain before making any changes to the image
static bool valid_chain(const FAT32 *fat32, uint32_t cluster) {
    uint32_t limit = cluster_count(fat32);

    for (uint32_t count = 0; count < limit; count++) {
        if (cluster < 2 || cluster - 2 >= limit ||
            cluster >= 0x0FFFFFF0 ||
            cluster == fat32->bpb.BPB_RootClus)
            return false;

        cluster = get_fat(fat32, cluster);

        if (cluster >= 0x0FFFFFF8)
            return true;
    }

    return false;
}

// Remove the directory entry and return its data clusters to the FAT
static void delete_entry(FAT32 *fat32, EntryLocation *location) {
    uint32_t cluster = entry_cluster(&location->entry);
    bool is_dir = (location->entry.DIR_Attr & DIR_ATTR_DIRECTORY) != 0;

    // A zero-byte file may not have any allocated clusters
    if ((cluster == 0 && (is_dir || location->entry.DIR_FileSize != 0)) ||
        (cluster != 0 && !valid_chain(fat32, cluster))) {
        puts("Error: invalid cluster chain");
        return;
    }

    // 0xE5 marks an entry as deleted without affecting the following entries
    location->entry.DIR_Name[0] = 0xE5;

    if (!remove_long_entries(fat32, location) ||
        !write_entry(fat32, location)) {
        puts("Error: could not remove directory entry");
        return;
    }

    // Save the next cluster before marking the current one as free
    while (cluster >= 2 && cluster < 0x0FFFFFF8) {
        uint32_t next = get_fat(fat32, cluster);
        set_fat(fat32, cluster, FAT_FREE);
        cluster = next;
    }
}

// Delete a file from the current directory if it is not open
void command_rm(FAT32 *fat32, OpenFile files[], const char *name) {
    EntryLocation location;

    const char *error = locate_entry(fat32, fat32->current_cluster,
                                     name, &location);

    if (error || !location.found) {
        printf("Error: %s\n", error ? error : "file does not exist");
        return;
    }

    if (location.entry.DIR_Attr & DIR_ATTR_DIRECTORY) {
        puts("Error: entry is a directory");
        return;
    }

    if (find_open_file(fat32, files, name)) {
        puts("Error: file is open");
        return;
    }

    delete_entry(fat32, &location);
}

// Remove an empty directory without changing the current working directory
void command_rmdir(FAT32 *fat32, OpenFile files[], const char *name) {
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        puts("Error: cannot remove . or ..");
        return;
    }

    EntryLocation location;

    const char *error = locate_entry(fat32, fat32->current_cluster,
                                     name, &location);

    if (error || !location.found) {
        printf("Error: %s\n", error ? error : "directory does not exist");
        return;
    }

    if (!(location.entry.DIR_Attr & DIR_ATTR_DIRECTORY)) {
        puts("Error: entry is not a directory");
        return;
    }

    uint32_t cluster = entry_cluster(&location.entry);

    if (!valid_chain(fat32, cluster)) {
        puts("Error: invalid cluster chain");
        return;
    }

    if (has_open_child(fat32, files, cluster)) {
        puts("Error: directory contains an open file");
        return;
    }

    // Use a copy of the image info to read the directory being removed
    FAT32 directory = *fat32;
    directory.current_cluster = cluster;

    EntryList entries = {0};
    error = read_directory(&directory, &entries);

    if (error) {
        printf("Error: %s\n", error);
        free(entries.items);
        return;
    }

    // Ignore . and .. when checking if the directory is empty
    for (size_t i = 0; i < entries.count; i++) {
        const char *entry = entries.items[i].name;

        if (strcmp(entry, ".") != 0 && strcmp(entry, "..") != 0) {
            puts("Error: directory is not empty");
            free(entries.items);
            return;
        }
    }

    free(entries.items);
    delete_entry(fat32, &location);
}

#include "part4.h"
#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

// Copy the file's metadata before freeing the temporary directory listing.
static const char *lookup_file(const FAT32 *fat32, const char *name, DirectoryEntry *file) {
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        return "is a directory";
    }
    EntryList entries = {0};
    const char *error = read_directory(fat32, &entries);
    if (error == NULL) {
        const DirectoryEntry *entry = find_entry(&entries, name);
        if (entry == NULL) {
            error = "file does not exist";
        } else if (entry->is_directory) {
            error = "is a directory";
        } else {
            *file = *entry;
        }
    }
    free(entries.items);
    return error;
}

OpenFile *find_open_file(const FAT32 *fat32, OpenFile files[], const char *name) {
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (files[i].path && files[i].parent_cluster == fat32->current_cluster &&
            names_equal(files[i].entry.name, name)) {
            return &files[i];
        }
    }
    return NULL;
}

OpenFile *require_open_file(const FAT32 *fat32, OpenFile files[], const char *name) {
    OpenFile *file = find_open_file(fat32, files, name);
    if (file == NULL) {
        DirectoryEntry entry;
        const char *error = lookup_file(fat32, name, &entry);
        printf("Error: %s: %s\n", name, error ? error : "file is not open");
    }
    return file;
}

// Save the path at open time so lsof still shows it after a cd.
static char *copy_path(const EntryList *path) {
    size_t length = 2;  // Leading slash and terminator.
    for (size_t i = 0; i < path->count; i++) {
        length += strlen(path->items[i].name) + 1;
    }
    char *copy = malloc(length);
    if (copy == NULL) {
        return NULL;
    }
    char *next = copy;
    *next++ = '/';
    for (size_t i = 0; i < path->count; i++) {
        size_t size = strlen(path->items[i].name);
        memcpy(next, path->items[i].name, size);
        next += size;
        *next++ = '/';
    }
    *next = '\0';
    return copy;
}

void command_open(const FAT32 *fat32, OpenFile files[], const EntryList *path,
                  const char *name, const char *mode) {
    if (strcmp(mode, "-r") && strcmp(mode, "-w") &&
        strcmp(mode, "-rw") && strcmp(mode, "-wr")) {
        puts("Error: invalid mode, expected -r, -w, -rw or -wr");
        return;
    }
    if (find_open_file(fat32, files, name)) {
        printf("Error: %s: file is already open\n", name);
        return;
    }
    DirectoryEntry entry;
    const char *error = lookup_file(fat32, name, &entry);
    if (error) {
        printf("Error: %s: %s\n", name, error);
        return;
    }
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (files[i].path == NULL) {
            files[i].path = copy_path(path);
            if (files[i].path == NULL) {
                puts("Error: out of memory opening file");
                return;
            }
            files[i].entry = entry;
            files[i].parent_cluster = fat32->current_cluster;
            files[i].offset = 0;
            strcpy(files[i].mode, mode);
            return;
        }
    }
    printf("Error: at most %d files can be open\n", MAX_OPEN_FILES);
}

void command_close(const FAT32 *fat32, OpenFile files[], const char *name) {
    OpenFile *file = require_open_file(fat32, files, name);
    if (file) {
        free(file->path);
        file->path = NULL;
    }
}

void command_lsof(const OpenFile files[]) {
    bool empty = true;
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        const OpenFile *file = &files[i];
        if (file->path == NULL) {
            continue;
        }
        if (empty) {
            puts("Index\tName\tMode\tOffset\tPath");
            empty = false;
        }
        printf("%d\t%s\t%s\t%" PRIu32 "\t%s%s\n", i, file->entry.name,
               file->mode, file->offset, file->path, file->entry.name);
    }
    if (empty) {
        puts("No open files.");
    }
}

static bool parse_bytes(const char *text, uintmax_t *value) {
    if (*text < '0' || *text > '9') {
        return false;
    }
    char *end;
    errno = 0;
    *value = strtoumax(text, &end, 10);
    return errno == 0 && *end == '\0';
}

void command_lseek(const FAT32 *fat32, OpenFile files[], const char *name, const char *offset) {
    OpenFile *file = require_open_file(fat32, files, name);
    if (file == NULL) {
        return;
    }
    uintmax_t position;
    if (!parse_bytes(offset, &position)) {
        puts("Error: invalid byte offset");
    } else if (position > file->entry.size) {
        puts("Error: offset exceeds file size");
    } else {
        file->offset = (uint32_t)position;
    }
}

typedef struct {
    uint32_t skip;
    uint32_t remaining;
} ReadRange;

// Follow the file's chain to the requested byte range, then stream its contents.
static const char *read_file_cluster(FILE *image, uint64_t offset, uint32_t cluster_bytes,
                                     void *context, bool *end) {
    ReadRange *range = context;
    if (range->skip >= cluster_bytes) {
        range->skip -= cluster_bytes;
        return NULL;
    }
    if (fseek(image, (long)(offset + range->skip), SEEK_SET) != 0) {
        return "could not seek to file data";
    }
    uint32_t bytes = cluster_bytes - range->skip;
    range->skip = 0;
    if (bytes > range->remaining) {
        bytes = range->remaining;
    }
    uint8_t buffer[4096];
    while (bytes > 0) {
        size_t chunk = bytes < sizeof(buffer) ? bytes : sizeof(buffer);
        if (fread(buffer, 1, chunk, image) != chunk) {
            return "could not read file data";
        }
        if (fwrite(buffer, 1, chunk, stdout) != chunk) {
            return "could not print file data";
        }
        bytes -= chunk;
        range->remaining -= chunk;
    }
    *end = range->remaining == 0;
    return NULL;
}

void command_read(const FAT32 *fat32, OpenFile files[], const char *name, const char *size) {
    OpenFile *file = require_open_file(fat32, files, name);
    if (file == NULL) {
        return;
    }
    if (strchr(file->mode, 'r') == NULL) {
        printf("Error: %s: file is not open for reading\n", name);
        return;
    }
    uintmax_t requested;
    if (!parse_bytes(size, &requested)) {
        puts("Error: invalid read size");
        return;
    }
    uint32_t bytes = file->entry.size - file->offset;
    if (requested < bytes) {
        bytes = (uint32_t)requested;
    }
    if (bytes == 0) {
        return;  // Empty files can have no allocated cluster.
    }

    ReadRange range = {file->offset, bytes};
    const char *error = read_cluster_chain(fat32, file->entry.cluster, read_file_cluster, &range);
    if (error == NULL && range.remaining > 0) {
        error = "cluster chain ended before the requested data";
    }
    if (error) {
        printf("Error: %s: %s\n", name, error);
        return;
    }
    file->offset += bytes;

    printf("\n");
}

void close_all_files(OpenFile files[]) {
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        free(files[i].path);
        files[i].path = NULL;
    }
}

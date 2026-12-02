#include "part3.h"
#include "part2.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

// directory entry attributes and fat32 cluster status markers 
#define DIR_ATTR_DIRECTORY 0x10
#define DIR_ATTR_ARCHIVE   0x20
#define FAT_FREE           0x00000000
#define FAT_EOC            0x0FFFFFFF
#define FAT_MASK           0x0FFFFFFF

//on-disk 32 bit fat32 short dir entry struct 
typedef struct __attribute__((packed)) {
    uint8_t  DIR_Name[11];
    uint8_t  DIR_Attr;
    uint8_t  DIR_NTRes;
    uint8_t  DIR_CrtTimeTenth;
    uint16_t DIR_CrtTime;
    uint16_t DIR_CrtDate;
    uint16_t DIR_LstAccDate;
    uint16_t DIR_FstClusHI;
    uint16_t DIR_WrtTime;
    uint16_t DIR_WrtDate;
    uint16_t DIR_FstClusLO;
    uint32_t DIR_FileSize;
} RawDirEntry;

// compute the bute offset in the image file for a given data cluster no. 
static uint64_t cluster_offset(const BPB *bpb, uint32_t cluster) {
    uint64_t first_data = bpb->BPB_RsvdSecCnt + (uint64_t)bpb->BPB_NumFATs * bpb->BPB_FATSz32;
    uint32_t clus_bytes = (uint32_t)bpb->BPB_BytsPerSec * bpb->BPB_SecPerClus;
    return (first_data + (uint64_t)(cluster - 2) * bpb->BPB_SecPerClus) * bpb->BPB_BytsPerSec;
    (void)clus_bytes;
}

// read the 32 bit fat table entry for a given cluster 
static uint32_t get_fat(const FAT32 *fat32, uint32_t cluster) {
    uint64_t offset = (uint64_t)fat32->bpb.BPB_RsvdSecCnt * fat32->bpb.BPB_BytsPerSec +
                      (uint64_t)cluster * 4;
    uint32_t val = FAT_EOC;
    fseek(fat32->image, (long)offset, SEEK_SET);
    if (fread(&val, sizeof(uint32_t), 1, fat32->image) != 1) {
        return FAT_EOC;
    }
    return val & FAT_MASK;
}

// write a new val to a cluster's entry across all mirrored fat tables 
static void set_fat(FAT32 *fat32, uint32_t cluster, uint32_t val) {
    const BPB *bpb = &fat32->bpb;
    uint64_t fat_size_bytes = (uint64_t)bpb->BPB_FATSz32 * bpb->BPB_BytsPerSec;
    uint64_t fat0_start = (uint64_t)bpb->BPB_RsvdSecCnt * bpb->BPB_BytsPerSec;

    for (uint8_t i = 0; i < bpb->BPB_NumFATs; i++) {
        uint64_t offset = fat0_start + i * fat_size_bytes + (uint64_t)cluster * 4;
        fseek(fat32->image, (long)offset, SEEK_SET);
        fwrite(&val, sizeof(uint32_t), 1, fat32->image);
    }
    fflush(fat32->image);
}

// scan the FAT for the first unused cluster, mark it as EOC, and return its index 
static uint32_t alloc_cluster(FAT32 *fat32) {
    const BPB *bpb = &fat32->bpb;
    uint64_t used_sec = bpb->BPB_RsvdSecCnt + (uint64_t)bpb->BPB_NumFATs * bpb->BPB_FATSz32;
    uint32_t total_clus = (bpb->BPB_TotSec32 - used_sec) / bpb->BPB_SecPerClus;

    for (uint32_t c = 2; c < total_clus + 2; c++) {
        if (get_fat(fat32, c) == FAT_FREE) {
            set_fat(fat32, c, FAT_EOC);
            return c;
        }
    }
    return 0;
}

// convert a user-provided filename into an 11-byte uppercase space-padded 8.3 name
static bool format_83_name(const char *src, uint8_t dst[11]) {
    if (!src || !src[0] || strcmp(src, ".") == 0 || strcmp(src, "..") == 0) {
        return false;
    }

    const char *dot = strchr(src, '.');
    size_t base_len = dot ? (size_t)(dot - src) : strlen(src);
    size_t ext_len  = dot ? strlen(dot + 1) : 0;

    if (base_len == 0 || base_len > 8 || ext_len > 3 || (dot && strchr(dot + 1, '.'))) {
        return false;
    }

    memset(dst, ' ', 11);
    for (size_t i = 0; i < base_len; i++) dst[i] = (uint8_t)toupper((unsigned char)src[i]);
    for (size_t i = 0; i < ext_len; i++)  dst[8 + i] = (uint8_t)toupper((unsigned char)dot[1 + i]);
    return true;
}

// construct a 32-byte directory record with the given name, attributes, and starting cluster
static RawDirEntry make_entry(const uint8_t name[11], uint8_t attr, uint32_t cluster) {
    RawDirEntry e = {0};
    memcpy(e.DIR_Name, name, 11);
    e.DIR_Attr      = attr;
    e.DIR_FstClusHI = (uint16_t)(cluster >> 16);
    e.DIR_FstClusLO = (uint16_t)(cluster & 0xFFFF);
    e.DIR_FileSize  = 0;
    return e;
}

// zero-fill a new dir cluster and initialize its "." and ".." entries
static void init_dir_cluster(FAT32 *fat32, uint32_t new_clus, uint32_t parent_clus) {
    uint32_t clus_bytes = (uint32_t)fat32->bpb.BPB_BytsPerSec * fat32->bpb.BPB_SecPerClus;
    uint8_t *buf = calloc(1, clus_bytes);

    uint8_t dot[11]    = ".          ";
    uint8_t dotdot[11] = "..         ";
    uint32_t parent_ref = (parent_clus == fat32->bpb.BPB_RootClus) ? 0 : parent_clus;

    RawDirEntry *entries = (RawDirEntry *)buf;
    entries[0] = make_entry(dot, DIR_ATTR_DIRECTORY, new_clus);
    entries[1] = make_entry(dotdot, DIR_ATTR_DIRECTORY, parent_ref);

    fseek(fat32->image, (long)cluster_offset(&fat32->bpb, new_clus), SEEK_SET);
    fwrite(buf, 1, clus_bytes, fat32->image);
    fflush(fat32->image);
    free(buf);
}

// write a new dir entry into the first free slot, extending the cluster chain if full
static bool add_dir_entry(FAT32 *fat32, RawDirEntry new_entry) {
    uint32_t clus_bytes = (uint32_t)fat32->bpb.BPB_BytsPerSec * fat32->bpb.BPB_SecPerClus;
    uint32_t clus = fat32->current_cluster;
    uint32_t prev = 0;

    while (clus >= 2 && clus < 0x0FFFFFF0) {
        uint64_t base = cluster_offset(&fat32->bpb, clus);
        for (uint32_t off = 0; off < clus_bytes; off += sizeof(RawDirEntry)) {
            uint8_t first_byte;
            fseek(fat32->image, (long)(base + off), SEEK_SET);
            fread(&first_byte, 1, 1, fat32->image);

            if (first_byte == 0x00 || first_byte == 0xE5) {
                fseek(fat32->image, (long)(base + off), SEEK_SET);
                fwrite(&new_entry, sizeof(RawDirEntry), 1, fat32->image);
                fflush(fat32->image);
                return true;
            }
        }
        prev = clus;
        clus = get_fat(fat32, clus);
    }

    // Current directory cluster chain is full; extend with a new cluster
    uint32_t next_clus = alloc_cluster(fat32);
    if (next_clus == 0) return false;

    uint8_t *buf = calloc(1, clus_bytes);
    memcpy(buf, &new_entry, sizeof(RawDirEntry));

    fseek(fat32->image, (long)cluster_offset(&fat32->bpb, next_clus), SEEK_SET);
    fwrite(buf, 1, clus_bytes, fat32->image);
    set_fat(fat32, prev, next_clus);
    free(buf);
    return true;
}

// shared helper to validate names, check duplicates, allocate resources, and create a file or dir 
static void create_entry(FAT32 *fat32, const char *name, bool is_dir) {
    uint8_t short_name[11];
    if (!format_83_name(name, short_name)) {
        printf("Error: invalid name '%s'\n", name);
        return;
    }

    EntryList entries = {0};
    const char *err = read_directory(fat32, &entries);
    if (err || find_entry(&entries, name) != NULL) {
        printf("Error: %s\n", err ? err : "entry already exists");
        free(entries.items);
        return;
    }
    free(entries.items);

    uint32_t clus = 0;
    if (is_dir) {
        clus = alloc_cluster(fat32);
        if (clus == 0) {
            printf("Error: no free clusters\n");
            return;
        }
        init_dir_cluster(fat32, clus, fat32->current_cluster);
    }

    RawDirEntry entry = make_entry(short_name, is_dir ? DIR_ATTR_DIRECTORY : DIR_ATTR_ARCHIVE, clus);
    if (!add_dir_entry(fat32, entry)) {
        if (clus != 0) set_fat(fat32, clus, FAT_FREE);
        printf("Error: failed to add directory entry\n");
    }
}

// create a new subdir in the current working dir 
void command_mkdir(FAT32 *fat32, const char *dirname) {
    create_entry(fat32, dirname, true);
}

// create a new 0-byte file in the current working dir
void command_creat(FAT32 *fat32, const char *filename) {
    create_entry(fat32, filename, false);
}

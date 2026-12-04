#ifndef PART3_H
#define PART3_H

#include "part1.h"
#include <stdbool.h>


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

// Using existing part3 helper, shared for updating fat32 image
uint64_t cluster_offset(const BPB *bpb, uint32_t cluster);
uint32_t get_fat(const FAT32 *fat32, uint32_t cluster);
void set_fat(FAT32 *fat32, uint32_t cluster, uint32_t val);
uint32_t alloc_cluster(FAT32 *fat32);
bool format_83_name(const char *src, uint8_t dst[11]);
bool add_dir_entry(FAT32 *fat32, RawDirEntry new_entry);


void command_mkdir(FAT32 *fat32, const char *dirname);
void command_creat(FAT32 *fat32, const char *filename);

#endif

#ifndef RGSS_LIB_H
#define RGSS_LIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char* reset;
    const char* bold;
    const char* err;
    const char* ok;
    const char* warn;
    const char* accent;
    const char* dir;
    const char* file;
    const char* muted;
    const char* err_stderr;
    const char* reset_stderr;
} TermColors;

extern TermColors g_colors;

void rgss_init_colors(void);

void rgss_format_highlighted_name(const char* name, int pad_width, char* out_buf, size_t out_size);

typedef struct {
    const char* rgss_archive;
    const char* output_dir;
    const char* pack_source_dir;
    bool pack_mode;
    bool info_dump;
    bool suppress_output;
    bool create_project_file;
} ProgramArguments;

typedef struct {
    char* name;
    uint64_t offset;
    uint32_t size;
    uint32_t key;
} RgssFilePointer;

typedef struct {
    char* data_path;
    FILE* stream;
    int version;
    RgssFilePointer* files;
    size_t file_count;
    size_t file_capacity;
} RgssArchive;

int rgss_get_version(const char* path);

bool rgss_archive_open(RgssArchive* archive, const char* path, int version, char* err_msg, size_t err_size);

bool rgss_extract_file_to_disk(const RgssArchive* archive, const RgssFilePointer* fp,
                               const char* target_path, char* err_msg, size_t err_size);

bool rgss_archive_pack(const char* source_dir, const char* out_archive_path, bool suppress,
                       char* err_msg, size_t err_size);

void rgss_archive_free(RgssArchive* archive);

#ifdef __cplusplus
}
#endif

#endif // RGSS_LIB_H

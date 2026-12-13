#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
    #include <direct.h>
    #include <io.h>
    #include <windows.h>
    #define PATH_SEP '\\'
#else
    #include <sys/ioctl.h>
    #include <sys/stat.h>
    #include <sys/types.h>
    #include <unistd.h>
    #define MKDIR(dir) mkdir((dir), 0755)
    #define PATH_SEP '/'
    #define FILE_EXISTS(path) (access((path), F_OK) == 0)
#endif

#include "rgss_lib.h"

#ifndef APP_VERSION
    #define APP_VERSION "1.1"
#endif

#define MAX_PATH_LEN 4096

#ifdef _WIN32
static wchar_t* utf8_to_wide_local(const char* utf8) {
    if (!utf8) return NULL;
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
    if (wlen <= 0) return NULL;
    wchar_t* wbuf = (wchar_t*)malloc((size_t)wlen * sizeof(wchar_t));
    if (!wbuf) return NULL;
    if (MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wbuf, wlen) <= 0) {
        free(wbuf);
        return NULL;
    }
    return wbuf;
}

static char* wide_to_utf8_local(const wchar_t* wide) {
    if (!wide) return NULL;
    int len = WideCharToMultiByte(CP_UTF8, 0, wide, -1, NULL, 0, NULL, NULL);
    if (len <= 0) return NULL;
    char* buf = (char*)malloc((size_t)len);
    if (!buf) return NULL;
    if (WideCharToMultiByte(CP_UTF8, 0, wide, -1, buf, len, NULL, NULL) <= 0) {
        free(buf);
        return NULL;
    }
    return buf;
}

static FILE* fopen_utf8(const char* path, const char* mode) {
    wchar_t* wpath = utf8_to_wide_local(path);
    wchar_t* wmode = utf8_to_wide_local(mode);
    if (!wpath || !wmode) {
        free(wpath);
        free(wmode);
        return NULL;
    }
    FILE* f = _wfopen(wpath, wmode);
    free(wpath);
    free(wmode);
    return f;
}

static bool file_exists_utf8(const char* path) {
    wchar_t* wpath = utf8_to_wide_local(path);
    if (!wpath) return false;
    bool exists = (_waccess(wpath, 0) == 0);
    free(wpath);
    return exists;
}

static int mkdir_utf8(const char* path) {
    wchar_t* wpath = utf8_to_wide_local(path);
    if (!wpath) {
        errno = ENOMEM;
        return -1;
    }
    int res = _wmkdir(wpath);
    free(wpath);
    return res;
}

#define MKDIR(dir) mkdir_utf8(dir)
#define FILE_EXISTS(path) file_exists_utf8(path)
#else
#define fopen_utf8(path, mode) fopen((path), (mode))
#endif

static int count_digits(size_t n) {
    int digits = 1;
    while (n >= 10) {
        n /= 10;
        digits++;
    }
    return digits;
}

static int get_terminal_width(void) {
#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (h != INVALID_HANDLE_VALUE && GetConsoleScreenBufferInfo(h, &csbi)) {
        int w = (int)(csbi.srWindow.Right - csbi.srWindow.Left + 1);
        if (w > 0) return w;
    }
#else
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
        return (int)ws.ws_col;
    }
#endif
    const char* cols = getenv("COLUMNS");
    if (cols && cols[0] != '\0') {
        int w = atoi(cols);
        if (w > 0) return w;
    }
    return 80;
}

static void format_human_size(uint64_t bytes, char* out, size_t out_size) {
    const char* units[] = { "B", "KB", "MB", "GB" };
    double val = (double)bytes;
    int idx = 0;
    while (val >= 1024.0 && idx < 3) {
        val /= 1024.0;
        idx++;
    }
    if (idx == 0) {
        snprintf(out, out_size, "%llu B", (unsigned long long)bytes);
    } else {
        snprintf(out, out_size, "%.2f %s", val, units[idx]);
    }
}

static bool join_paths(char* dst, size_t dst_size, const char* a, const char* b) {
    if (!a || !b || dst_size == 0) return false;
    size_t len_a = strlen(a);
    size_t len_b = strlen(b);
    bool need_sep = (len_a > 0 && a[len_a - 1] != '/' && a[len_a - 1] != '\\');
    size_t total = len_a + (need_sep ? 1 : 0) + len_b;
    if (total >= dst_size) return false;

    memcpy(dst, a, len_a);
    size_t pos = len_a;
    if (need_sep) {
        dst[pos++] = PATH_SEP;
    }
    memcpy(dst + pos, b, len_b);
    dst[pos + len_b] = '\0';
    return true;
}

// Counts UTF-8 codepoints (ignoring continuation bytes 0x80..0xBF)
static size_t utf8_char_count(const char* s) {
    size_t count = 0;
    for (const unsigned char* p = (const unsigned char*)s; *p; p++) {
        if ((*p & 0xC0u) != 0x80u) {
            count++;
        }
    }
    return count;
}

static void str_right_ellipsis(const char* src, size_t max_chars, char* dest, size_t dest_size) {
    if (!src || dest_size == 0) {
        if (dest_size > 0) dest[0] = '\0';
        return;
    }
    size_t total_chars = utf8_char_count(src);
    if (total_chars <= max_chars) {
        snprintf(dest, dest_size, "%s", src);
        return;
    }
    if (max_chars <= 2) {
        dest[0] = '\0';
        return;
    }

    size_t skip_chars = total_chars - (max_chars - 2);
    const char* p = src;
    size_t skipped = 0;
    while (*p && skipped < skip_chars) {
        p++;
        while (((unsigned char)*p & 0xC0u) == 0x80u) {
            p++;
        }
        skipped++;
    }
    snprintf(dest, dest_size, "..%s", p);
}

static bool is_safe_rel_path(const char* rel_path) {
    if (!rel_path || rel_path[0] == '\0') return false;
    if (rel_path[0] == '/' || rel_path[0] == '\\') return false;
    if (strlen(rel_path) >= 2 && isalpha((unsigned char)rel_path[0]) && rel_path[1] == ':') {
        return false;
    }

    const char* seg_start = rel_path;
    for (const char* p = rel_path; ; p++) {
        unsigned char c = (unsigned char)*p;
        if (c != '\0' && c < 32) {
            return false;
        }
        if (*p == '/' || *p == '\\' || *p == '\0') {
            size_t seg_len = (size_t)(p - seg_start);
            if (seg_len == 2 && seg_start[0] == '.' && seg_start[1] == '.') {
                return false;
            }
            if (*p == '\0') break;
            seg_start = p + 1;
        }
    }
    return true;
}

static bool mkdir_recursive(const char* file_path, char* err_msg, size_t err_size) {
    char tmp[MAX_PATH_LEN];
    int written = snprintf(tmp, sizeof(tmp), "%s", file_path);
    if (written < 0 || (size_t)written >= sizeof(tmp)) {
        snprintf(err_msg, err_size, "Directory path too long");
        return false;
    }

    char* last_slash = NULL;
    for (char* p = tmp; *p; p++) {
        if (*p == '\\' || *p == '/') {
            *p = PATH_SEP;
            last_slash = p;
        }
    }
    if (!last_slash) return true;
    *last_slash = '\0';

    char* start = tmp + 1;
#ifdef _WIN32
    // Skip drive prefix like "C:\" so we don't try to _wmkdir("C:")
    if (isalpha((unsigned char)tmp[0]) && tmp[1] == ':' && tmp[2] == PATH_SEP) {
        start = tmp + 3;
    }
#endif

    for (char* p = start; *p; p++) {
        if (*p == PATH_SEP) {
            *p = '\0';
            if (MKDIR(tmp) != 0 && errno != EEXIST) {
                snprintf(err_msg, err_size, "Failed creating directory %.256s: %s", tmp, strerror(errno));
                return false;
            }
            *p = PATH_SEP;
        }
    }
    if (tmp[0] != '\0' && MKDIR(tmp) != 0 && errno != EEXIST) {
        snprintf(err_msg, err_size, "Failed creating directory %.256s: %s", tmp, strerror(errno));
        return false;
    }
    return true;
}

static bool build_output_dir(const char* archive_path, const char* output_arg,
                             char* out_dir, size_t out_size) {
    if (output_arg && (output_arg[0] == '/' || output_arg[0] == '\\' ||
        (strlen(output_arg) > 1 && output_arg[1] == ':'))) {
        if (strlen(output_arg) >= out_size) return false;
        snprintf(out_dir, out_size, "%s", output_arg);
        return true;
    }

    char base_dir[MAX_PATH_LEN];
    int written = snprintf(base_dir, sizeof(base_dir), "%s", archive_path);
    if (written < 0 || (size_t)written >= sizeof(base_dir)) return false;

    char* last_sep = strrchr(base_dir, '\\');
    char* last_fsep = strrchr(base_dir, '/');
    if (last_fsep && (!last_sep || last_fsep > last_sep)) {
        last_sep = last_fsep;
    }

    if (last_sep) {
        *last_sep = '\0';
    } else {
        snprintf(base_dir, sizeof(base_dir), ".");
    }

    if (!output_arg || output_arg[0] == '\0' || strcmp(output_arg, ".") == 0) {
        if (strlen(base_dir) >= out_size) return false;
        snprintf(out_dir, out_size, "%s", base_dir);
        return true;
    }

    return join_paths(out_dir, out_size, base_dir, output_arg);
}

static bool create_project_file(const char* rgss_data_file, const char* out_dir,
                                char* err_msg, size_t err_size) {
    const char* dot = strrchr(rgss_data_file, '.');
    if (!dot) {
        snprintf(err_msg, err_size, "Couldn't determine RPG Maker version from filename");
        return false;
    }

    char ext[16] = {0};
    for (size_t i = 0; dot[i] && i < sizeof(ext) - 1; i++) {
        ext[i] = (char)tolower((unsigned char)dot[i]);
    }

    const char* proj_name = NULL;
    const char* proj_content = NULL;

    if (strcmp(ext, ".rgssad") == 0) {
        proj_name = "Game.rxproj";
        proj_content = "RPGXP 1.02";
    } else if (strcmp(ext, ".rgss2a") == 0) {
        proj_name = "Game.rvproj";
        proj_content = "RPGVX 1.02";
    } else if (strcmp(ext, ".rgss3a") == 0) {
        proj_name = "Game.rvproj2";
        proj_content = "RPGVXAce 1.00";
    } else {
        snprintf(err_msg, err_size, "Couldn't determine RPG Maker version from extension %s", ext);
        return false;
    }

    char full_path[MAX_PATH_LEN];
    if (!join_paths(full_path, sizeof(full_path), out_dir, proj_name)) {
        snprintf(err_msg, err_size, "Project file path too long");
        return false;
    }

    if (!mkdir_recursive(full_path, err_msg, err_size)) {
        return false;
    }

    FILE* f = fopen_utf8(full_path, "wb");
    if (!f) {
        snprintf(err_msg, err_size, "Failed creating %.256s: %s", proj_name, strerror(errno));
        return false;
    }

    size_t len = strlen(proj_content);
    bool ok = (fwrite(proj_content, 1, len, f) == len);
    if (fclose(f) != 0) ok = false;

    if (!ok) {
        snprintf(err_msg, err_size, "Failed writing %.256s: %s", proj_name, strerror(errno));
        return false;
    }
    return true;
}

static void print_dashes(int count) {
    for (int i = 0; i < count; i++) {
        putchar('-');
    }
}

static void dump_info(const RgssArchive* archive) {
    int term_w = get_terminal_width();
    int num_w = count_digits(archive->file_count > 0 ? archive->file_count - 1 : 0);
    if (num_w < 3) num_w = 3;
    int size_w = 9;

    bool compact = (term_w < 58);
    int fixed_w = compact ? (num_w + size_w + 2) : (num_w + 8 + size_w + 8 + 4);
    int name_w = term_w - fixed_w;
    if (name_w < 14) name_w = 14;
    if (name_w > 64) name_w = 64;

    if (compact) {
        printf("%s%-*s%s|%s%-*s%s|%s%*s%s\n",
               g_colors.bold, num_w, "Num", g_colors.muted,
               g_colors.bold, name_w, "Name", g_colors.muted,
               g_colors.bold, size_w, "Size", g_colors.reset);
        printf("%s", g_colors.muted);
        print_dashes(num_w); putchar('|');
        print_dashes(name_w); putchar('|');
        print_dashes(size_w);
        printf("%s\n", g_colors.reset);
    } else {
        printf("%s%-*s%s|%s%-8s%s|%s%-*s%s|%s%*s%s|%s%-8s%s\n",
               g_colors.bold, num_w, "Num", g_colors.muted,
               g_colors.bold, "Offset", g_colors.muted,
               g_colors.bold, name_w, "Name", g_colors.muted,
               g_colors.bold, size_w, "Size", g_colors.muted,
               g_colors.bold, "Key", g_colors.reset);
        printf("%s", g_colors.muted);
        print_dashes(num_w); putchar('|');
        print_dashes(8); putchar('|');
        print_dashes(name_w); putchar('|');
        print_dashes(size_w); putchar('|');
        print_dashes(8);
        printf("%s\n", g_colors.reset);
    }

    uint64_t total_bytes = 0;
    for (size_t i = 0; i < archive->file_count; i++) {
        const RgssFilePointer* ptr = &archive->files[i];
        total_bytes += ptr->size;

        char clip_name[256];
        char name_highlight[512];

        str_right_ellipsis(ptr->name, (size_t)name_w, clip_name, sizeof(clip_name));
        rgss_format_highlighted_name(clip_name, name_w, name_highlight, sizeof(name_highlight));

        if (compact) {
            printf("%s%*zu%s|%s%s|%s%*u%s\n",
                   g_colors.muted, num_w, i, g_colors.muted,
                   name_highlight, g_colors.muted,
                   g_colors.warn, size_w, ptr->size, g_colors.reset);
        } else {
            printf("%s%*zu%s|%s%08llX%s|%s%s|%s%*u%s|%s%08X%s\n",
                   g_colors.muted, num_w, i, g_colors.muted,
                   g_colors.accent, (unsigned long long)ptr->offset, g_colors.muted,
                   name_highlight, g_colors.muted,
                   g_colors.warn, size_w, ptr->size, g_colors.muted,
                   g_colors.ok, ptr->key, g_colors.reset);
        }
    }

    printf("%s", g_colors.muted);
    if (compact) {
        print_dashes(num_w); putchar('|');
        print_dashes(name_w); putchar('|');
        print_dashes(size_w);
    } else {
        print_dashes(num_w); putchar('|');
        print_dashes(8); putchar('|');
        print_dashes(name_w); putchar('|');
        print_dashes(size_w); putchar('|');
        print_dashes(8);
    }
    printf("%s\n", g_colors.reset);

    char human_size[32];
    format_human_size(total_bytes, human_size, sizeof(human_size));
    printf("%sTotal:%s %s%zu%s files %s|%s %s%s%s %s(%llu bytes) | RGSS v%d%s\n",
           g_colors.bold, g_colors.reset,
           g_colors.ok, archive->file_count, g_colors.reset,
           g_colors.muted, g_colors.reset,
           g_colors.warn, human_size, g_colors.reset,
           g_colors.muted, (unsigned long long)total_bytes, archive->version, g_colors.reset);
}

static bool extract_files(const RgssArchive* archive, const char* out_dir, bool suppress,
                          char* err_msg, size_t err_size) {
    size_t file_count = archive->file_count;
    int digits = count_digits(file_count);

    printf("%s----------------------------------------%s\n", g_colors.muted, g_colors.reset);
    printf("%sExtract%s %s%zu%s files %s(RGSS v%d)%s\n",
           g_colors.bold, g_colors.reset,
           g_colors.ok, file_count, g_colors.reset,
           g_colors.muted, archive->version, g_colors.reset);
    printf("%sOutput%s  %s%s%s\n",
           g_colors.bold, g_colors.reset,
           g_colors.dir, out_dir, g_colors.reset);
    printf("%s----------------------------------------%s\n", g_colors.muted, g_colors.reset);

    for (size_t i = 0; i < file_count; i++) {
        const RgssFilePointer* ptr = &archive->files[i];

        if (!is_safe_rel_path(ptr->name)) {
            snprintf(err_msg, err_size, "Unsafe path traversal detected in entry: %.256s", ptr->name);
            return false;
        }

        char rel_path[MAX_PATH_LEN];
        int rel_written = snprintf(rel_path, sizeof(rel_path), "%s", ptr->name);
        if (rel_written < 0 || (size_t)rel_written >= sizeof(rel_path)) {
            snprintf(err_msg, err_size, "Entry path too long: %.256s", ptr->name);
            return false;
        }
        for (char* p = rel_path; *p; p++) {
            if (*p == '\\' || *p == '/') *p = PATH_SEP;
        }

        char target_path[MAX_PATH_LEN];
        if (!join_paths(target_path, sizeof(target_path), out_dir, rel_path)) {
            snprintf(err_msg, err_size, "Output path too long for entry: %.256s", ptr->name);
            return false;
        }

        if (!suppress) {
            bool exists = FILE_EXISTS(target_path);
            char name_highlight[MAX_PATH_LEN + 64];
            rgss_format_highlighted_name(ptr->name, 0, name_highlight, sizeof(name_highlight));

            if (exists) {
                printf("%s[%*zu/%zu] Overwrite:%s %s\n",
                       g_colors.warn, digits, i + 1, file_count, g_colors.reset, name_highlight);
            } else {
                printf("%s[%*zu/%zu] Create   :%s %s\n",
                       g_colors.ok, digits, i + 1, file_count, g_colors.reset, name_highlight);
            }
        }

        if (!mkdir_recursive(target_path, err_msg, err_size)) {
            return false;
        }

        if (!rgss_extract_file_to_disk(archive, ptr, target_path, err_msg, err_size)) {
            return false;
        }
    }

    return true;
}

static void print_version(void) {
    printf("%srgssdecrypter%s %sv%s%s %s(C11 Native RGSS1/2/3 Tool)%s\n",
           g_colors.bold, g_colors.reset,
           g_colors.ok, APP_VERSION, g_colors.reset,
           g_colors.muted, g_colors.reset);
}

static void print_usage(const char* prog_name) {
    printf("%sUsage:%s\n", g_colors.bold, g_colors.reset);
    printf("  %s%s%s %s[options]%s %s<archive.rgssad|rgss2a|rgss3a>%s\n",
           g_colors.file, prog_name, g_colors.reset,
           g_colors.muted, g_colors.reset,
           g_colors.accent, g_colors.reset);
    printf("  %s%s%s %s--pack%s %s<source_dir> <output.rgssad|rgss2a|rgss3a>%s\n\n",
           g_colors.file, prog_name, g_colors.reset,
           g_colors.ok, g_colors.reset,
           g_colors.accent, g_colors.reset);

    printf("%sUnpack Options:%s\n", g_colors.bold, g_colors.reset);
    printf("  %s-o, --output%s %s<dir>%s    Output directory relative to archive\n",
           g_colors.ok, g_colors.reset, g_colors.accent, g_colors.reset);
    printf("                        %s(default: archive dir)%s\n",
           g_colors.muted, g_colors.reset);
    printf("  %s-i, --info%s            Dump archive file table without extracting\n",
           g_colors.ok, g_colors.reset);
    printf("  %s-s, --suppress%s        Suppress per-file output\n",
           g_colors.ok, g_colors.reset);
    printf("  %s-p, --project%s         Generate RPG Maker project file\n",
           g_colors.ok, g_colors.reset);
    printf("                        %s(Game.rxproj/rvproj/rvproj2)%s\n\n",
           g_colors.muted, g_colors.reset);

    printf("%sRepack Options:%s\n", g_colors.bold, g_colors.reset);
    printf("  %s--pack%s   %s<dir>%s        Pack directory into specified RGSS archive\n",
           g_colors.ok, g_colors.reset, g_colors.accent, g_colors.reset);
    printf("  %s--repack%s %s<dir>%s        An alias of %s--pack%s command option\n\n",
           g_colors.ok, g_colors.reset, g_colors.accent, g_colors.reset,
           g_colors.ok, g_colors.reset);

    printf("%sGeneral:%s\n", g_colors.bold, g_colors.reset);
    printf("  %s-v, --version%s         Show version information\n",
           g_colors.ok, g_colors.reset);
    printf("  %s-h, --help%s            Show this help message\n",
           g_colors.ok, g_colors.reset);
}

static int run_app(int argc, char* argv[]) {
    rgss_init_colors();

    ProgramArguments args = {
        .rgss_archive = NULL,
        .output_dir = NULL,
        .pack_source_dir = NULL,
        .pack_mode = false,
        .info_dump = false,
        .suppress_output = false,
        .create_project_file = false
    };

    bool end_of_opts = false;
    for (int i = 1; i < argc; i++) {
        if (!end_of_opts && strcmp(argv[i], "--") == 0) {
            end_of_opts = true;
            continue;
        }

        if (!end_of_opts && argv[i][0] == '-') {
            if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
                print_usage(argv[0]);
                return 0;
            } else if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--version") == 0) {
                print_version();
                return 0;
            } else if (strcmp(argv[i], "-i") == 0 || strcmp(argv[i], "--info") == 0) {
                args.info_dump = true;
            } else if (strcmp(argv[i], "-s") == 0 || strcmp(argv[i], "--suppress") == 0) {
                args.suppress_output = true;
            } else if (strcmp(argv[i], "-p") == 0 || strcmp(argv[i], "--project") == 0 || strcmp(argv[i], "--proj") == 0) {
                args.create_project_file = true;
            } else if (strcmp(argv[i], "-o") == 0 || strcmp(argv[i], "--output") == 0) {
                if (i + 1 >= argc) {
                    fprintf(stderr, "%sOption %s requires a directory argument.%s\n",
                            g_colors.err_stderr, argv[i], g_colors.reset_stderr);
                    return 1;
                }
                args.output_dir = argv[++i];
            } else if (strcmp(argv[i], "--pack") == 0 || strcmp(argv[i], "--repack") == 0) {
                if (i + 1 >= argc) {
                    fprintf(stderr, "%sOption %s requires a source directory argument.%s\n",
                            g_colors.err_stderr, argv[i], g_colors.reset_stderr);
                    return 1;
                }
                args.pack_mode = true;
                args.pack_source_dir = argv[++i];
            } else {
                fprintf(stderr, "%sUnknown option: %s%s\n",
                        g_colors.err_stderr, argv[i], g_colors.reset_stderr);
                print_usage(argv[0]);
                return 1;
            }
        } else {
            if (args.rgss_archive != NULL) {
                fprintf(stderr, "%sUnexpected extra positional argument: %s%s\n",
                        g_colors.err_stderr, argv[i], g_colors.reset_stderr);
                print_usage(argv[0]);
                return 1;
            }
            args.rgss_archive = argv[i];
        }
    }

    char err_msg[512] = {0};

    if (args.pack_mode) {
        if (args.info_dump || args.create_project_file || args.output_dir != NULL) {
            fprintf(stderr, "%sError: --pack/--repack cannot be combined with -i, -p, or -o.%s\n",
                    g_colors.err_stderr, g_colors.reset_stderr);
            return 1;
        }
        if (!args.pack_source_dir || !args.rgss_archive) {
            fprintf(stderr, "%sError: --pack/--repack requires both <source_dir> and <output_archive>.%s\n",
                    g_colors.err_stderr, g_colors.reset_stderr);
            print_usage(argv[0]);
            return 1;
        }
        if (!rgss_archive_pack(args.pack_source_dir, args.rgss_archive, args.suppress_output,
                               err_msg, sizeof(err_msg))) {
            fprintf(stderr, "%sError packing archive: %s%s\n",
                    g_colors.err_stderr, err_msg, g_colors.reset_stderr);
            return 1;
        }
        return 0;
    }

    if (!args.rgss_archive || args.rgss_archive[0] == '\0') {
        print_usage(argv[0]);
        return 1;
    }

    int ver = rgss_get_version(args.rgss_archive);
    if (ver == -1) {
        fprintf(stderr, "%sInvalid RGSSAD Archive%s\n", g_colors.err_stderr, g_colors.reset_stderr);
        return 1;
    } else if (ver != 1 && ver != 3) {
        fprintf(stderr, "%sUnknown RGSSAD Version (%d)%s\n",
                g_colors.err_stderr, ver, g_colors.reset_stderr);
        return 1;
    }

    RgssArchive archive = {0};
    if (!rgss_archive_open(&archive, args.rgss_archive, ver, err_msg, sizeof(err_msg))) {
        fprintf(stderr, "%sError reading the archive: %s%s\n",
                g_colors.err_stderr, err_msg, g_colors.reset_stderr);
        return 1;
    }

    char out_dir[MAX_PATH_LEN];
    if (!build_output_dir(args.rgss_archive, args.output_dir, out_dir, sizeof(out_dir))) {
        fprintf(stderr, "%sError: Output directory path is too long%s\n",
                g_colors.err_stderr, g_colors.reset_stderr);
        rgss_archive_free(&archive);
        return 1;
    }

    int exit_code = 0;
    if (args.info_dump) {
        dump_info(&archive);
    } else {
        if (!extract_files(&archive, out_dir, args.suppress_output, err_msg, sizeof(err_msg))) {
            fprintf(stderr, "%sError extracting files: %s%s\n",
                    g_colors.err_stderr, err_msg, g_colors.reset_stderr);
            exit_code = 1;
        } else if (args.create_project_file) {
            if (!create_project_file(args.rgss_archive, out_dir, err_msg, sizeof(err_msg))) {
                fprintf(stderr, "%sError creating project file: %s%s\n",
                        g_colors.err_stderr, err_msg, g_colors.reset_stderr);
                exit_code = 1;
            }
        }
    }

    rgss_archive_free(&archive);
    return exit_code;
}

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    int wargc = 0;
    wchar_t** wargv = CommandLineToArgvW(GetCommandLineW(), &wargc);
    if (wargv && wargc > 0) {
        char** u8_argv = (char**)calloc((size_t)wargc + 1, sizeof(char*));
        if (u8_argv) {
            bool ok = true;
            for (int i = 0; i < wargc; i++) {
                u8_argv[i] = wide_to_utf8_local(wargv[i]);
                if (!u8_argv[i]) {
                    ok = false;
                    break;
                }
            }
            if (ok) {
                int ret = run_app(wargc, u8_argv);
                for (int i = 0; i < wargc; i++) free(u8_argv[i]);
                free(u8_argv);
                LocalFree(wargv);
                return ret;
            }
            for (int i = 0; i < wargc; i++) free(u8_argv[i]);
            free(u8_argv);
        }
        LocalFree(wargv);
    }
#endif
    return run_app(argc, argv);
}

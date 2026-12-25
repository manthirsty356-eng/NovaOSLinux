/*
 * filebrowser.h - directory listing + file-type classification for
 * novadesk's "Files" screen. Pure POSIX (opendir/stat), no GUI code.
 */
#ifndef NOVA_FILEBROWSER_H
#define NOVA_FILEBROWSER_H

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define FB_MAX_ENTRIES 512
#define FB_PAGE_SIZE   10

typedef enum { FB_DIR, FB_EXEC, FB_IMAGE, FB_OTHER } FbEntryKind;

typedef struct {
    char name[256];
    FbEntryKind kind;
} FbEntry;

typedef struct {
    char cwd[1024];
    FbEntry entries[FB_MAX_ENTRIES];
    int count;
    int page;
} FileBrowser;

static inline int fb__has_image_ext(const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0;
    static const char *exts[] = {
        ".bmp", ".BMP", ".png", ".PNG", ".jpg", ".JPG",
        ".jpeg", ".JPEG", ".gif", ".GIF", NULL
    };
    for (int i = 0; exts[i]; i++) if (!strcmp(dot, exts[i])) return 1;
    return 0;
}

static inline int fb__is_bmp_ext(const char *name) {
    const char *dot = strrchr(name, '.');
    return dot && (!strcmp(dot, ".bmp") || !strcmp(dot, ".BMP"));
}

static inline int fb__cmp(const void *a, const void *b) {
    const FbEntry *ea = a, *eb = b;
    if ((ea->kind == FB_DIR) != (eb->kind == FB_DIR))
        return (ea->kind == FB_DIR) ? -1 : 1;
    return strcmp(ea->name, eb->name);
}

/* loads `path`'s contents (and always keeps ".." for navigating up,
 * even if the kernel's directory entries didn't include it, so the
 * browser never gets stuck below the chosen root) */
static inline void fb_load_dir(FileBrowser *fb, const char *path) {
    strncpy(fb->cwd, path, sizeof(fb->cwd) - 1);
    fb->cwd[sizeof(fb->cwd) - 1] = '\0';
    fb->count = 0;
    fb->page = 0;

    DIR *d = opendir(path);
    if (!d) return;

    struct dirent *de;
    while ((de = readdir(d)) != NULL && fb->count < FB_MAX_ENTRIES) {
        if (!strcmp(de->d_name, ".")) continue;
        char full[2048];
        snprintf(full, sizeof(full), "%s/%s", path, de->d_name);
        struct stat st;
        if (lstat(full, &st) != 0) continue;
        FbEntry *e = &fb->entries[fb->count];
        snprintf(e->name, sizeof(e->name), "%s", de->d_name);
        if (S_ISDIR(st.st_mode)) e->kind = FB_DIR;
        else if (st.st_mode & (S_IXUSR | S_IXGRP | S_IXOTH)) e->kind = FB_EXEC;
        else if (fb__has_image_ext(de->d_name)) e->kind = FB_IMAGE;
        else e->kind = FB_OTHER;
        fb->count++;
    }
    closedir(d);
    qsort(fb->entries, fb->count, sizeof(FbEntry), fb__cmp);
}

static inline void fb_full_path(const FileBrowser *fb, int idx, char *out, size_t n) {
    snprintf(out, n, "%s/%s", fb->cwd, fb->entries[idx].name);
}

static inline void fb_enter(FileBrowser *fb, int idx) {
    if (!strcmp(fb->entries[idx].name, "..")) {
        char parent[1024];
        strncpy(parent, fb->cwd, sizeof(parent) - 1);
        parent[sizeof(parent) - 1] = '\0';
        char *slash = strrchr(parent, '/');
        if (slash && slash != parent) *slash = '\0';
        else if (slash) slash[1] = '\0';
        fb_load_dir(fb, parent);
        return;
    }
    char full[2048];
    fb_full_path(fb, idx, full, sizeof(full));
    fb_load_dir(fb, full);
}

#endif

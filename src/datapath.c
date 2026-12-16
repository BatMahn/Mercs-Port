/* datapath.c - see datapath.h. POSIX (Linux, macOS). */
#include "datapath.h"

#include <dirent.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <unistd.h>
#ifdef _WIN32
#include <windows.h>
#endif

#define ISO_SECTOR 2048

typedef struct {
    int      is_iso;
    char     path[1024];   /* folder, or image file */
    uint32_t iso_lba;      /* ISO: extent of the root (or subdir) directory */
    uint32_t iso_size;
} dp_root;

static dp_root g_roots[DP_MAX_ROOTS];
static int     g_root_count;
static int     g_env_added;
static char    g_write_root[1024];

/* ---- path helpers -------------------------------------------------------- */

/* Split the next component off a DOS path. Returns 0 at end, -1 on a bad or
 * escaping component, 1 when comp holds a component. */
static int next_component(const char **pp, char *comp, size_t complen)
{
    const char *p = *pp;
    size_t len;
    for (;;) {
        while (*p == '\\' || *p == '/') p++;
        if (!*p) { *pp = p; return 0; }
        len = strcspn(p, "\\/");
        if (len >= complen) return -1;
        memcpy(comp, p, len);
        comp[len] = '\0';
        p += len;
        if (strcmp(comp, ".") == 0) continue;
        if (strcmp(comp, "..") == 0) return -1; /* never escape the root */
        *pp = p;
        return 1;
    }
}

static const char *skip_drive(const char *p)
{
    return (p[0] && p[1] == ':') ? p + 2 : p;
}

/* ---- folder roots -------------------------------------------------------- */

static int match_entry(const char *dir, const char *want, char *found, size_t foundlen)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    int ok = -1;
    if (!d) return -1;
    while ((e = readdir(d)) != NULL) {
        if (strcasecmp(e->d_name, want) == 0 && strlen(e->d_name) < foundlen) {
            strcpy(found, e->d_name);
            ok = 0;
            if (strcmp(e->d_name, want) == 0) break; /* exact case wins */
        }
    }
    closedir(d);
    return ok;
}

static int resolve_in_dir(const char *root, const char *dos_path, char *out, size_t outlen)
{
    char cur[2048], comp[256], hit[256];
    const char *p = skip_drive(dos_path);
    int r;

    if (strlen(root) >= sizeof cur) return -1;
    strcpy(cur, root);
    while ((r = next_component(&p, comp, sizeof comp)) == 1) {
        if (match_entry(cur, comp, hit, sizeof hit) != 0) return -1;
        if (strlen(cur) + 1 + strlen(hit) >= sizeof cur) return -1;
        strcat(cur, "/");
        strcat(cur, hit);
    }
    if (r < 0 || strlen(cur) >= outlen) return -1;
    strcpy(out, cur);
    return 0;
}

/* ---- ISO 9660 roots ------------------------------------------------------ */

static uint32_t rd32(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Strip the ISO file version and a trailing dot on extensionless names. */
static size_t iso_name_length(const unsigned char *name, size_t len)
{
    size_t n = 0;
    while (n < len && name[n] != ';') n++;
    if (n > 0 && name[n - 1] == '.') n--;
    return n;
}

static int iso_primary(const unsigned char pvd[ISO_SECTOR])
{
    return pvd[0] == 1 && memcmp(pvd + 1, "CD001", 5) == 0 && pvd[6] == 1;
}

/* Find want in the directory at (lba, size). Fills the entry's extent. */
static int iso_find(FILE *f, uint32_t lba, uint32_t size, const char *want,
                    uint32_t *out_lba, uint32_t *out_size, int *is_dir)
{
    unsigned char sec[ISO_SECTOR];
    uint32_t done;
    for (done = 0; done < size; done += ISO_SECTOR) {
        size_t off = 0;
        if (fseek(f, (long)(lba + done / ISO_SECTOR) * ISO_SECTOR, SEEK_SET) != 0) return -1;
        if (fread(sec, 1, ISO_SECTOR, f) != ISO_SECTOR) return -1;
        while (off < ISO_SECTOR) {
            unsigned rl = sec[off];
            if (rl == 0) break;                         /* rest of sector is padding */
            if (rl < 34 || off + rl > ISO_SECTOR) return -1;
            {
                unsigned nl = sec[off + 32];
                if (33u + nl <= rl && iso_name_length(sec + off + 33, nl) == strlen(want) &&
                    strncasecmp((const char *)sec + off + 33, want, strlen(want)) == 0) {
                    *out_lba = rd32(sec + off + 2);
                    *out_size = rd32(sec + off + 10);
                    *is_dir = (sec[off + 25] & 2) != 0;
                    return 0;
                }
            }
            off += rl;
        }
    }
    return -1;
}

/* Walk dos_path from the root directory. */
static int iso_lookup(FILE *f, uint32_t lba, uint32_t size, const char *dos_path,
                      uint32_t *out_lba, uint32_t *out_size, int *is_dir)
{
    char comp[256];
    const char *p = skip_drive(dos_path);
    int r, dir = 1;
    while ((r = next_component(&p, comp, sizeof comp)) == 1) {
        if (!dir) return -1;
        if (iso_find(f, lba, size, comp, &lba, &size, &dir) != 0) return -1;
    }
    if (r < 0) return -1;
    *out_lba = lba;
    *out_size = size;
    *is_dir = dir;
    return 0;
}

int dp_add_iso_root(const char *iso_path, const char *subdir)
{
    unsigned char pvd[ISO_SECTOR];
    dp_root *r;
    FILE *f;
    int dir = 0, ok;

    if (!iso_path || !*iso_path || g_root_count >= DP_MAX_ROOTS) return -1;
    if (strlen(iso_path) >= sizeof g_roots[0].path) return -1;
    f = fopen(iso_path, "rb");
    if (!f) return -1;
    r = &g_roots[g_root_count];
    ok = fseek(f, 16L * ISO_SECTOR, SEEK_SET) == 0 &&
         fread(pvd, 1, ISO_SECTOR, f) == ISO_SECTOR && iso_primary(pvd);
    if (ok) {
        r->iso_lba = rd32(pvd + 156 + 2);    /* root directory record */
        r->iso_size = rd32(pvd + 156 + 10);
        if (subdir && *subdir)
            ok = iso_lookup(f, r->iso_lba, r->iso_size, subdir, &r->iso_lba, &r->iso_size, &dir) == 0 && dir;
    }
    fclose(f);
    if (!ok) return -1;
    r->is_iso = 1;
    strcpy(r->path, iso_path);
    g_root_count++;
    return 0;
}

/* Import the primary ISO tree. The retail CD uses single-extent files and
 * 2048-byte sectors. Ignore Rock Ridge metadata, including links. */
typedef struct {
    FILE *image;
    uint64_t size, remaining, start;
    int sector_size;
} iso_import;

/* The file system sees only the 2048 user-data bytes in each MODE1 sector. */
static int iso_import_read(iso_import *import, uint64_t offset, unsigned char *out, size_t size)
{
    if (offset > import->size || size > import->size - offset) return -1;
    if (import->sector_size == ISO_SECTOR)
        return fseek(import->image, (long)(import->start + offset), SEEK_SET) == 0 &&
               fread(out, 1, size, import->image) == size ? 0 : -1;
    while (size) {
        size_t within = (size_t)(offset % ISO_SECTOR);
        uint64_t raw = import->start + offset / ISO_SECTOR * 2352 + 16 + within;
        size_t count = ISO_SECTOR - within;
        if (count > size) count = size;
        if (fseek(import->image, (long)raw, SEEK_SET) != 0 ||
            fread(out, 1, count, import->image) != count) return -1;
        offset += count;
        size -= count;
        out += count;
    }
    return 0;
}

static int iso_import_name(const unsigned char *raw, size_t len, char name[256])
{
    size_t n = iso_name_length(raw, len), i;
    const char *reserved[] = {"CON", "PRN", "AUX", "NUL", "COM", "LPT"};
    if (!n || raw[0] == '.' || raw[n - 1] == ' ' || raw[n - 1] == '.') return -1;
    for (i = 0; i < n; i++)
        if (raw[i] < 32 || raw[i] > 126 || strchr("/\\:*?\"<>|", raw[i])) return -1;
    memcpy(name, raw, n);
    name[n] = 0;
    n = strcspn(name, ". ");
    for (i = 0; i < sizeof reserved / sizeof reserved[0]; i++) {
        if (strncasecmp(name, reserved[i], 3) != 0) continue;
        if (i < 4 ? n == 3 : n == 4 && name[3] >= '0' && name[3] <= '9') return -1;
    }
    return 0;
}

static int iso_import_file(iso_import *import, uint64_t offset, uint32_t size, const char *path)
{
    unsigned char buf[32768];
    FILE *output;
    int fd, ok = 1;
    fd = open(path, O_WRONLY | O_CREAT | O_EXCL
#ifdef _WIN32
              | O_BINARY
#endif
              , 0600);
    if (fd < 0) return -1;
    output = fdopen(fd, "wb");
    if (!output) { close(fd); return -1; }
    while (size) {
        size_t n = size < sizeof buf ? size : sizeof buf;
        if (iso_import_read(import, offset, buf, n) != 0 || fwrite(buf, 1, n, output) != n) { ok = 0; break; }
        size -= (uint32_t)n;
        offset += n;
    }
    if (fclose(output) != 0) ok = 0;
    return ok ? 0 : -1;
}

static int iso_import_dir(iso_import *import, const unsigned char *record, const char *dir, int depth)
{
    unsigned char sector[ISO_SECTOR];
    uint64_t offset = (uint64_t)rd32(record + 2) * ISO_SECTOR;
    uint32_t remaining = rd32(record + 10);
    if (depth > 16 || !remaining || remaining % ISO_SECTOR) return -1;
    while (remaining) {
        size_t pos = 0;
        if (ISO_SECTOR > import->remaining ||
            iso_import_read(import, offset, sector, sizeof sector) != 0) return -1;
        offset += ISO_SECTOR;
        remaining -= ISO_SECTOR;
        import->remaining -= ISO_SECTOR;
        while (pos < sizeof sector && sector[pos]) {
            const unsigned char *entry = sector + pos;
            unsigned length = *entry, name_length;
            uint64_t start;
            uint32_t size;
            char name[256], path[1024];
            int n;
            if (length < 34 || length > sizeof sector - pos) return -1;
            pos += length;
            name_length = entry[32];
            if (!name_length || name_length + 33 > length) return -1;
            if (name_length == 1 && entry[33] <= 1) continue; /* current and parent directory */
            if (entry[1] || entry[26] || entry[27] || (entry[25] & 0x80) ||
                iso_import_name(entry + 33, name_length, name) != 0) return -1;
            n = snprintf(path, sizeof path, "%s/%s", dir, name);
            if (n < 0 || (size_t)n >= sizeof path) return -1;
            start = (uint64_t)rd32(entry + 2) * ISO_SECTOR;
            size = rd32(entry + 10);
            /* Some retail entries use a sentinel LBA for empty files. */
            if (size && (start > import->size || size > import->size - start)) return -1;
            if (entry[25] & 2) {
                if (mkdir(path, 0700) != 0 || iso_import_dir(import, entry, path, depth + 1) != 0) return -1;
            } else {
                if (size > import->remaining || iso_import_file(import, start, size, path) != 0) return -1;
                import->remaining -= size;
            }
        }
    }
    return 0;
}

int dp_extract_iso_track(const char *image, long first_sector, long sectors,
                         int sector_size, const char *empty_directory)
{
    unsigned char pvd[ISO_SECTOR];
    iso_import import = {0};
    long image_size;
    int rc = -1;

    if ((sector_size != ISO_SECTOR && sector_size != 2352) || first_sector < 0 || sectors < 0)
        return -1;
    import.image = fopen(image, "rb");
    if (!import.image) return -1;
    if (fseek(import.image, 0, SEEK_END) != 0 || (image_size = ftell(import.image)) <= 0) goto done;
    if (first_sector > image_size / sector_size) goto done;
    import.start = (uint64_t)first_sector * (uint64_t)sector_size;
    import.sector_size = sector_size;
    if (!sectors) sectors = image_size / sector_size - first_sector;
    if (sectors > image_size / sector_size - first_sector) goto done;
    import.size = (uint64_t)sectors * ISO_SECTOR;
    import.remaining = import.size;
    if (iso_import_read(&import, 16 * ISO_SECTOR, pvd, sizeof pvd) == 0 && iso_primary(pvd) &&
        pvd[128] == 0 && pvd[129] == 8 && pvd[156] >= 34 && pvd[157] == 0 && (pvd[181] & 2))
        rc = iso_import_dir(&import, pvd + 156, empty_directory, 0);
done:
    fclose(import.image);
    return rc;
}

int dp_extract_iso(const char *iso_path, const char *empty_directory)
{
    return dp_extract_iso_track(iso_path, 0, 0, ISO_SECTOR, empty_directory);
}

/* ---- public API ---------------------------------------------------------- */

int dp_add_root(const char *dir)
{
    struct stat st;
    size_t n;
    dp_root *r;
    if (!dir || !*dir || g_root_count >= DP_MAX_ROOTS) return -1;
    if (stat(dir, &st) != 0 || !S_ISDIR(st.st_mode)) return -1;
    n = strlen(dir);
    if (n >= sizeof g_roots[0].path) return -1;
    r = &g_roots[g_root_count];
    memset(r, 0, sizeof *r);
    memcpy(r->path, dir, n + 1);
    while (n > 1 && r->path[n - 1] == '/') r->path[--n] = '\0';
    g_root_count++;
    return 0;
}

void dp_clear_roots(void) { g_root_count = 0; g_env_added = 0; g_write_root[0] = 0; }

int dp_set_write_root(const char *dir)
{
    struct stat st;
    char path[sizeof g_write_root];
    size_t n;
    g_write_root[0] = 0;
    if (!dir || !*dir) return 0;
    n = strlen(dir);
    if (n >= sizeof path) { errno = ENAMETOOLONG; return -1; }
    memcpy(path, dir, n + 1);
    /* lstat("link/") and lstat("link/.") follow the link. Remove these
     * spelling variants before inspecting the root itself, while permitting
     * platform aliases in its ancestors (for example macOS /tmp). */
    for (;;) {
        while (n > 1 && (path[n - 1] == '/'
#ifdef _WIN32
                        || path[n - 1] == '\\'
#endif
              )) {
#ifdef _WIN32
            if (n == 3 && path[1] == ':') break;
#endif
            path[--n] = 0;
        }
        if (n > 1 && path[n - 1] == '.' && (path[n - 2] == '/'
#ifdef _WIN32
                                                         || path[n - 2] == '\\'
#endif
              )) { path[--n] = 0; continue; }
        break;
    }
#ifdef _WIN32
    {
        DWORD a = GetFileAttributesA(path);
        if (a == INVALID_FILE_ATTRIBUTES) { errno = ENOENT; return -1; }
        if (a & FILE_ATTRIBUTE_REPARSE_POINT) { errno = ELOOP; return -1; }
        if (!(a & FILE_ATTRIBUTE_DIRECTORY)) { errno = ENOTDIR; return -1; }
    }
#else
    if (lstat(path, &st) != 0) return -1;
    if (S_ISLNK(st.st_mode)) { errno = ELOOP; return -1; }
#endif
    if (stat(path, &st) != 0 || !S_ISDIR(st.st_mode)) { errno = ENOTDIR; return -1; }
    strcpy(g_write_root, path);
    return 0;
}

void dp_add_roots_from_env(void)
{
    if (g_env_added) return;   /* idempotent until dp_clear_roots */
    g_env_added = 1;
    const char *img = getenv("MERCS_CD_IMAGE");
    const char *cd = getenv("MERCS_CD_DIR");
    dp_add_root(getenv("MERCS_INSTALL_DIR"));
    dp_set_write_root(getenv("MERCS_INSTALL_DIR"));
    if (cd) {
        char sub[1100];
        /* (the folder as spelt on disk: "Mercs" in a copy made on Windows, where case never mattered) */
        if (resolve_in_dir(cd, "MERCS", sub, sizeof sub) != 0) snprintf(sub, sizeof sub, "%s/MERCS", cd);
        dp_add_root(sub);      /* game files live in \\MERCS on the disc */
        dp_add_root(cd);
    }
    if (img) {
        dp_add_iso_root(img, "MERCS");
        dp_add_iso_root(img, NULL);
    }
}

int dp_resolve(const char *dos_path, char *out, size_t outlen)
{
    int i;
    for (i = 0; i < g_root_count; i++)
        if (!g_roots[i].is_iso && resolve_in_dir(g_roots[i].path, dos_path, out, outlen) == 0) return 0;
    return -1;
}

int dp_resolve_in(const char *root, const char *dos_path, char *out, size_t outlen)
{
    return root && *root ? resolve_in_dir(root, dos_path, out, outlen) : -1;
}

int dp_read_file(const char *dos_path, unsigned char **data, size_t *len)
{
    int i;
    *data = NULL;
    *len = 0;
    for (i = 0; i < g_root_count; i++) {
        const dp_root *r = &g_roots[i];
        unsigned char *buf;
        size_t n;
        FILE *f;

        if (r->is_iso) {
            uint32_t lba, size;
            int dir;
            f = fopen(r->path, "rb");
            if (!f) continue;
            if (iso_lookup(f, r->iso_lba, r->iso_size, dos_path, &lba, &size, &dir) != 0 || dir ||
                fseek(f, (long)lba * ISO_SECTOR, SEEK_SET) != 0) {
                fclose(f);
                continue;
            }
            n = size;
        } else {
            char path[2048];
            struct stat st;
            if (resolve_in_dir(r->path, dos_path, path, sizeof path) != 0) continue;
            if (stat(path, &st) != 0 || S_ISDIR(st.st_mode)) continue;
            f = fopen(path, "rb");
            if (!f) continue;
            n = (size_t)st.st_size;
        }
        buf = malloc(n ? n : 1);
        if (!buf || fread(buf, 1, n, f) != n) { free(buf); fclose(f); return -1; }
        fclose(f);
        *data = buf;
        *len = n;
        return 0;
    }
    return -1;
}

FILE *dp_fopen(const char *dos_path, const char *mode)
{
    char path[2048];
    const char *q;
    char comp[256], hit[256];
    int rc, components = 0;
    struct stat st;
    if (!dos_path || !mode || !*mode) { errno = EINVAL; return NULL; }
    if (mode[0] != 'w' && mode[0] != 'a' && !strchr(mode, '+')) {
        return dp_resolve(dos_path, path, sizeof path) == 0 ? fopen(path, mode) : NULL;
    }
    /* Mercs-game/cd is an immutable fallback. A matching CD file must never
     * become the target of a write merely because install/ lacks a copy. */
    if (!g_write_root[0]) { errno = EROFS; return NULL; }
    q = skip_drive(dos_path);
    while ((rc = next_component(&q, comp, sizeof comp)) == 1) components++;
    if (rc < 0 || !components) { errno = EINVAL; return NULL; }
    strcpy(path, g_write_root);
    q = skip_drive(dos_path);
    while ((rc = next_component(&q, comp, sizeof comp)) == 1) {
        const char *name = match_entry(path, comp, hit, sizeof hit) == 0 ? hit : comp;
        if (strlen(path) + 1 + strlen(name) >= sizeof path) { errno = ENAMETOOLONG; return NULL; }
        strcat(path, "/"); strcat(path, name);
#ifdef _WIN32
        {
            DWORD a = GetFileAttributesA(path);
            if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_REPARSE_POINT)) { errno = ELOOP; return NULL; }
        }
#else
        if (lstat(path, &st) == 0 && S_ISLNK(st.st_mode)) { errno = ELOOP; return NULL; }
#endif
        if (--components && mkdir(path, 0755) != 0 && errno != EEXIST) return NULL;
    }
    /* r+ and append preserve fallback contents by copying into the overlay.
     * A truncating write intentionally starts a fresh overlay file. */
    if (mode[0] != 'w' && stat(path, &st) != 0) {
        unsigned char *data = NULL;
        size_t len = 0;
        if (dp_read_file(dos_path, &data, &len) == 0) {
            FILE *copy = fopen(path, "wb");
            int ok = copy && fwrite(data, 1, len, copy) == len;
            free(data);
            if (copy && fclose(copy) != 0) ok = 0;
            if (!ok) return NULL;
        } else if (mode[0] == 'r') { errno = ENOENT; return NULL; }
    }
    return fopen(path, mode);
}

/* Read mixed-mode CD data and audio while preserving the cue track numbers. */
#include "cdrip.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#define RAW 2352
#define FRAMES_PER_SECTOR 588
#define MAX_TRACKS 99

typedef struct {
    int  number;
    int  audio;
    int  raw;            /* data track stored as 2352-byte sectors */
    char file[1024];
    long start;          /* sector index within file */
    long end;            /* exclusive */
    int file_id;
} track;

struct cdrip_disc {
    track tracks[MAX_TRACKS];
    int count, data, audio;
};
static const unsigned char SYNC[12] = {0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0};

static void build_scrambler(unsigned char scrambler[RAW - 12])
{
    unsigned reg = 1;
    int i, bit;
    for (i = 0; i < RAW - 12; i++) {
        unsigned char b = 0;
        for (bit = 0; bit < 8; bit++) {
            unsigned fb;
            b = (unsigned char)(b | ((reg & 1u) << bit));
            fb = (reg & 1u) ^ ((reg >> 1) & 1u);
            reg = (reg >> 1) | (fb << 14);
        }
        scrambler[i] = b;
    }
}

static int file_sectors(const char *path, int sector_size, long *sectors)
{
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < sector_size ||
        st.st_size % sector_size || st.st_size > LONG_MAX) return -1;
    *sectors = (long)st.st_size / sector_size;
    return 0;
}

static int cue_file(const char *cue, char *line, char out[1024])
{
    char *name = line + strspn(line, " \t"), *end, type[16];
    const char *slash = strrchr(cue, '/');
    size_t len;
    int n;
#ifdef _WIN32
    const char *backslash = strrchr(cue, '\\');
    if (backslash && (!slash || backslash > slash)) slash = backslash;
#endif
    if (*name == '"') {
        name++;
        end = strchr(name, '"');
    } else end = name + strcspn(name, " \t\r\n");
    if (!end || !*end || end == name || sscanf(end + 1, "%15s", type) != 1 ||
        strcasecmp(type, "BINARY") != 0) return -1;
    *end = 0;
    len = slash ? (size_t)(slash - cue + 1) : 0;
    if (name[0] == '/' || name[0] == '\\' || (isalpha((unsigned char)name[0]) && name[1] == ':')) len = 0;
    n = snprintf(out, 1024, "%.*s%s", (int)len, cue, name);
#ifndef _WIN32
    /* CUE files written by Windows often use backslashes in relative paths. */
    for (char *p = out + len; n >= 0 && n < 1024 && *p; p++)
        if (*p == '\\') *p = '/';
#endif
    return n >= 0 && n < 1024 ? 0 : -1;
}

static int finish_cue(cdrip_disc *disc)
{
    long sectors = 0;
    int i;
    for (i = 0; i < disc->count; i++) {
        track *t = &disc->tracks[i];
        int sz = t->audio || t->raw ? RAW : 2048;
        if (i == 0 || t->file_id != disc->tracks[i - 1].file_id) {
            if (file_sectors(t->file, sz, &sectors) != 0) return -1;
        } else if (sz != (disc->tracks[i - 1].audio || disc->tracks[i - 1].raw ? RAW : 2048)) return -1;
        t->end = i + 1 < disc->count && disc->tracks[i + 1].file_id == t->file_id ?
                 disc->tracks[i + 1].start : sectors;
        if (t->start < 0 || t->end <= t->start || t->end > sectors) return -1;
    }
    return disc->data >= 0 ? 0 : -1;
}

static int parse_cue(FILE *f, const char *cue, cdrip_disc *disc)
{
    char line[2048], file[1024] = "";
    int file_id = 0, file_has_track = 0;
    track *current = NULL;
    while (fgets(line, sizeof line, f)) {
        char *p = line, command[16];
        int used;
        if (!strchr(line, '\n') && !feof(f)) return -1;
        if ((unsigned char)p[0] == 0xef && (unsigned char)p[1] == 0xbb &&
            (unsigned char)p[2] == 0xbf) p += 3;
        if (sscanf(p, "%15s%n", command, &used) != 1) continue;
        p += used;
        if (!strcasecmp(command, "FILE")) {
            if ((file_id && !file_has_track) || cue_file(cue, p, file) != 0) return -1;
            file_id++;
            file_has_track = 0;
            current = NULL;
        } else if (!strcasecmp(command, "TRACK")) {
            int number;
            char mode[20];
            if (!file_id || disc->count == MAX_TRACKS || sscanf(p, "%2d %19s", &number, mode) != 2 ||
                number < 1 || (disc->count && number <= disc->tracks[disc->count - 1].number)) return -1;
            current = &disc->tracks[disc->count];
            current->number = number;
            current->file_id = file_id;
            current->audio = !strcasecmp(mode, "AUDIO");
            current->raw = !strcasecmp(mode, "MODE1/2352");
            if (current->audio) disc->audio++;
            else {
                if (disc->data >= 0 || (!current->raw && strcasecmp(mode, "MODE1/2048"))) return -1;
                disc->data = disc->count;
            }
            strcpy(current->file, file);
            current->start = -1;
            disc->count++;
            file_has_track = 1;
        } else if (!strcasecmp(command, "INDEX")) {
            int index, m, sec, frame;
            if (!current || sscanf(p, "%2d %5d:%2d:%2d", &index, &m, &sec, &frame) != 4) return -1;
            if (index != 1) continue;
            if (current->start >= 0 || m < 0 ||
                sec < 0 || sec >= 60 || frame < 0 || frame >= 75) return -1;
            current->start = (long)m * 4500 + sec * 75 + frame;
        }
    }
    if (ferror(f) || !file_has_track) return -1;
    return finish_cue(disc);
}

cdrip_disc *cdrip_open(const char *cue)
{
    FILE *f = fopen(cue, "r");
    cdrip_disc *disc;
    if (!f) return NULL;
    disc = calloc(1, sizeof *disc);
    if (disc) {
        disc->data = -1;
        if (parse_cue(f, cue, disc) != 0) { free(disc); disc = NULL; }
    }
    fclose(f);
    return disc;
}

int cdrip_audio_tracks(const cdrip_disc *disc)
{
    return disc->audio;
}

void cdrip_close(cdrip_disc *disc)
{
    free(disc);
}

static int write_iso(const track *t, const char *out)
{
    unsigned char sec[RAW];
    int sz = t->raw ? RAW : 2048;
    long i;
    FILE *in = fopen(t->file, "rb"), *o = fopen(out, "wb");
    if (!in || !o) { perror("iso"); if (in) fclose(in); if (o) fclose(o); return -1; }
    int ok = fseek(in, t->start * sz, SEEK_SET) == 0;
    for (i = t->start; ok && i < t->end; i++)
        ok = fread(sec, 1, (size_t)sz, in) == (size_t)sz &&
             fwrite(t->raw ? sec + 16 : sec, 1, 2048, o) == 2048;
    if (!ok) fprintf(stderr, "Cannot copy sector %ld from %s to %s: %s\n",
                     i ? i - 1 : i, t->file, out, strerror(errno));
    fclose(in);
    if (fclose(o) != 0) { perror(out); return -1; }
    if (!ok) return -1;
    printf("track %02d  data   %6ld sectors -> %s\n", t->number, t->end - t->start, out);
    printf("          for an exact TOC set MW2_CDA_DATA_SECTORS=%ld\n", t->end - t->start - 150);
    return 0;
}

static void put16(FILE *f, unsigned v) { fputc((int)(v & 255), f); fputc((int)((v >> 8) & 255), f); }
static void put32(FILE *f, unsigned long v) { put16(f, (unsigned)(v & 0xffff)); put16(f, (unsigned)(v >> 16)); }

static int clamp16(long v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : (int)v; }

static int cmp_long(const void *a, const void *b)
{
    long x = *(const long *)a, y = *(const long *)b;
    return (x > y) - (x < y);
}

static long median_of(long *w, int n)
{
    qsort(w, (size_t)n, sizeof *w, cmp_long);
    return w[n / 2];
}

/* Conceal clicks in v[0..n) (one channel, stride 2): a sample is bad when it
 * sits far from the median of its 7 neighbours, relative to the local level of
 * such deviations. Bad samples (widened by one on each side) are replaced by
 * linear interpolation. Three passes. Returns samples changed. */
static long conceal(short *pcm, long n, int c)
{
    long *v = malloc((size_t)n * sizeof *v), *res = malloc((size_t)n * sizeof *res);
    unsigned char *bad = malloc((size_t)n);
    long w[33], changed = 0, i;
    int pass, k;

    if (!v || !res || !bad) { free(v); free(res); free(bad); return 0; }
    for (i = 0; i < n; i++) v[i] = pcm[i * 2 + c];
    for (pass = 0; pass < 3; pass++) {
        for (i = 0; i < n; i++) {
            for (k = -3; k <= 3; k++) {
                long j = i + k < 0 ? 0 : i + k >= n ? n - 1 : i + k;
                w[k + 3] = v[j];
            }
            res[i] = labs(v[i] - median_of(w, 7));
        }
        memset(bad, 0, (size_t)n);
        for (i = 0; i < n; i++) {
            long lvl, thr;
            for (k = -16; k <= 16; k++) {
                long j = i + k < 0 ? 0 : i + k >= n ? n - 1 : i + k;
                w[k + 16] = res[j];
            }
            lvl = median_of(w, 33);
            thr = 6 * lvl > 1200 ? 6 * lvl : 1200;
            if (res[i] > thr) {
                bad[i] = 1;
                if (i > 0) bad[i - 1] = 1;
                if (i + 1 < n) bad[i + 1] = 1;
            }
        }
        for (i = 0; i < n;) {
            long a, b;
            if (!bad[i]) { i++; continue; }
            a = i;
            while (i < n && bad[i]) i++;
            b = i; /* bad run [a, b) */
            for (k = 0; a + k < b; k++) {
                long left = a > 0 ? v[a - 1] : (b < n ? v[b] : 0);
                long right = b < n ? v[b] : left;
                long nv = left + (right - left) * (k + 1) / (b - a + 1);
                if (nv != v[a + k]) changed++;
                v[a + k] = nv;
            }
        }
    }
    for (i = 0; i < n; i++) pcm[i * 2 + c] = (short)clamp16(v[i]);
    free(v); free(res); free(bad);
    return changed;
}

static int write_wav(const track *t, const char *out)
{
    unsigned char sec[RAW], scrambler[RAW - 12];
    long n = t->end - t->start, i, damaged = 0, changed = 0;
    short *pcm;
    unsigned char *dmg;
    FILE *in, *o;
    int k, c, ok;

    if ((uint64_t)n * RAW > UINT32_MAX - 36 || (uint64_t)n * RAW > SIZE_MAX) return -1;
    pcm = malloc((size_t)n * RAW);
    dmg = calloc((size_t)n, 1);
    in = fopen(t->file, "rb");
    if (!pcm || !dmg || !in || fseek(in, t->start * RAW, SEEK_SET) != 0) {
        free(pcm); free(dmg); if (in) fclose(in); return -1;
    }
    build_scrambler(scrambler);
    for (i = 0; i < n; i++) {
        short *p = pcm + i * FRAMES_PER_SECTOR * 2;
        if (fread(sec, 1, RAW, in) != RAW) {
            fclose(in); free(pcm); free(dmg); return -1;
        }
        if (memcmp(sec, SYNC, 12) == 0) {
            dmg[i] = 1;
            damaged++;
            for (k = 12; k < RAW; k++) sec[k] ^= scrambler[k - 12];
        }
        for (k = 0; k < FRAMES_PER_SECTOR * 2; k++) p[k] = (short)(sec[k * 2] | (sec[k * 2 + 1] << 8));
        if (dmg[i]) {
            /* frames 0-2 were overwritten by the sync pattern: bridge from the previous sector */
            for (c = 0; c < 2; c++) {
                long a = i ? p[-2 + c] : 0, b = p[3 * 2 + c];
                for (k = 0; k < 3; k++) p[k * 2 + c] = (short)(a + (b - a) * (k + 1) / 4);
            }
        }
    }
    fclose(in);

    /* click concealment over each contiguous run of damaged sectors (+1 sector margin) */
    for (i = 0; i < n;) {
        long a, b;
        if (!dmg[i]) { i++; continue; }
        a = i;
        while (i < n && dmg[i]) i++;
        b = i;
        if (a > 0) a--;
        if (b < n) b++;
        for (c = 0; c < 2; c++)
            changed += conceal(pcm + a * FRAMES_PER_SECTOR * 2, (b - a) * FRAMES_PER_SECTOR, c);
    }

    o = fopen(out, "wb");
    if (!o) { perror(out); free(pcm); free(dmg); return -1; }
    fwrite("RIFF", 1, 4, o); put32(o, 36 + (unsigned long)n * RAW);
    fwrite("WAVEfmt ", 1, 8, o); put32(o, 16); put16(o, 1); put16(o, 2);
    put32(o, 44100); put32(o, 44100 * 4); put16(o, 4); put16(o, 16);
    fwrite("data", 1, 4, o); put32(o, (unsigned long)n * RAW);
    for (i = 0; i < n * FRAMES_PER_SECTOR * 2; i++) put16(o, (unsigned)(unsigned short)pcm[i]);
    ok = !ferror(o);
    if (fclose(o) != 0) ok = 0;
    free(pcm);
    free(dmg);
    if (!ok) return -1;

    printf("track %02d  audio  %6.1f s", t->number, (double)n / 75.0);
    if (damaged)
        printf("  REPAIRED %ld damaged sectors (first %.1f s); %ld samples reconstructed",
               damaged, (double)damaged / 75.0, changed);
    printf("\n");
    return 0;
}

const char *cdrip_data_track(const cdrip_disc *disc, long *first, long *sectors, int *sector_size)
{
    const track *t = &disc->tracks[disc->data];
    *first = t->start;
    *sectors = t->end - t->start;
    *sector_size = t->raw ? RAW : 2048;
    return t->file;
}

int cdrip_data(const cdrip_disc *disc, const char *iso)
{
    return write_iso(&disc->tracks[disc->data], iso);
}

int cdrip_music(const cdrip_disc *disc, const char *directory)
{
    int i;
    for (i = 0; i < disc->count; i++) {
        const track *t = &disc->tracks[i];
        char path[2048];
        int n;
        if (!t->audio) continue;
        n = snprintf(path, sizeof path, "%s/Track%02d.wav", directory, t->number);
        if (n < 0 || (size_t)n >= sizeof path || write_wav(t, path) != 0) return -1;
    }
    return 0;
}

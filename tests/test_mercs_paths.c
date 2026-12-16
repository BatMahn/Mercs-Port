/* Integration checks for the actual supplied game roots and isolated writes.
 * Usage: test_mercs_paths MERCS_GAME MW2_GAME GBL_GAME EMPTY_TEST_DIRECTORY */
#include "portcfg.h"
#include "datapath.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
static void check(int ok, const char *name) { if (!ok) { fprintf(stderr, "FAIL: %s\n", name); failures++; } }
static void write_text(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    if (!f || fputs(text, f) == EOF || fclose(f) != 0) { perror(path); exit(2); }
}
static int is_text(const char *path, const char *want)
{
    char b[256]; size_t n; FILE *f = fopen(path, "rb");
    if (!f) return 0;
    n = fread(b, 1, sizeof b, f); fclose(f);
    return n == strlen(want) && memcmp(b, want, n) == 0;
}
static void write_overlay(const char *path, const char *mode, const char *text)
{
    FILE *f = dp_fopen(path, mode);
    check(f != NULL, path);
    if (f) { check(fputs(text, f) != EOF, "overlay write"); check(fclose(f) == 0, "overlay close"); }
}

static size_t iso_record(unsigned char *p, uint32_t lba, uint32_t size,
                         int directory, const char *name, size_t length)
{
    size_t record_length = 33 + length + (length % 2 == 0);
    unsigned int i;
    p[0] = (unsigned char)record_length;
    for (i = 0; i < 4; i++) {
        p[2 + i] = p[9 - i] = (unsigned char)(lba >> (i * 8));
        p[10 + i] = p[17 - i] = (unsigned char)(size >> (i * 8));
    }
    p[25] = directory ? 2 : 0;
    p[28] = p[31] = 1;
    p[32] = (unsigned char)length;
    memcpy(p + 33, name, length);
    return record_length;
}

static void check_iso_extraction(const char *test_root)
{
    enum { sector = 2048, root_sector = 18, file_sector = 19 };
    unsigned char image[20 * sector] = {0}, *pvd = image + 16 * sector;
    unsigned char *record = image + root_sector * sector;
    char iso[2048], dest[2048], path[2080];
    FILE *file;
    int wrote;

    memcpy(pvd, "\1CD001\1", 7);
    pvd[129] = pvd[130] = 8;
    iso_record(pvd + 156, root_sector, sector, 1, "\0", 1);
    record += iso_record(record, root_sector, sector, 1, "\0", 1);
    record += iso_record(record, root_sector, sector, 1, "\1", 1);
    record += iso_record(record, UINT32_C(0xfffffff0), 0, 0, "EMPTY.;1", 8);
    iso_record(record, file_sector, 5, 0, "HELLO.TXT;1", 11);
    memcpy(image + file_sector * sector, "hello", 5);
    snprintf(iso, sizeof iso, "%s/test.iso", test_root);
    snprintf(dest, sizeof dest, "%s/iso-extract", test_root);
    file = fopen(iso, "wb");
    if (!file) { check(0, "ISO fixture opens"); return; }
    wrote = fwrite(image, sizeof image, 1, file) == 1;
    if (fclose(file) != 0 || !wrote || mkdir(dest, 0755) != 0) {
        check(0, "ISO extraction fixture created"); return;
    }
    check(dp_extract_iso(iso, dest) == 0, "ISO with a retail-style zero-byte sentinel extracts");
    snprintf(path, sizeof path, "%s/HELLO.TXT", dest);
    check(is_text(path, "hello"), "ISO file contents and normalized name");
    snprintf(path, sizeof path, "%s/EMPTY", dest);
    check(is_text(path, ""), "ISO zero-byte file is present");
    check(dp_extract_iso(iso, dest) != 0, "ISO extraction does not overwrite existing files");

    {
        unsigned char raw[2352] = {0};
        char bin[2048];
        size_t i;
        snprintf(bin, sizeof bin, "%s/test.bin", test_root);
        snprintf(dest, sizeof dest, "%s/bin-extract", test_root);
        file = fopen(bin, "wb");
        if (!file) { check(0, "raw track fixture opens"); return; }
        wrote = fwrite(raw, sizeof raw, 1, file) == 1; /* data track starts at sector 1 */
        for (i = 0; wrote && i < sizeof image / sector; i++) {
            memcpy(raw + 16, image + i * sector, sector);
            wrote = fwrite(raw, sizeof raw, 1, file) == 1;
        }
        if (fclose(file) != 0 || !wrote || mkdir(dest, 0755) != 0) {
            check(0, "raw track fixture created"); return;
        }
        check(dp_extract_iso_track(bin, 1, sizeof image / sector, sizeof raw, dest) == 0,
              "raw MODE1 data track extracts at a nonzero offset");
        snprintf(path, sizeof path, "%s/HELLO.TXT", dest);
        check(is_text(path, "hello"), "raw sector framing is absent from extracted files");
    }

    memcpy(record + 33, "../EVIL.TXT", 11);
    file = fopen(iso, "wb");
    if (!file) { check(0, "invalid ISO fixture opens"); return; }
    wrote = fwrite(image, sizeof image, 1, file) == 1;
    snprintf(dest, sizeof dest, "%s/iso-invalid", test_root);
    if (fclose(file) != 0 || !wrote || mkdir(dest, 0755) != 0) {
        check(0, "invalid ISO extraction fixture created"); return;
    }
    check(dp_extract_iso(iso, dest) != 0, "ISO traversal entry rejected");
    snprintf(path, sizeof path, "%s/EVIL.TXT", test_root);
    check(access(path, F_OK) != 0, "ISO traversal cannot write outside destination");
}

int main(int argc, char **argv)
{
    char install[2048], cd[2048], source[2048], target[2048], cfg[2048];
    portcfg c;
    FILE *f;
    if (argc != 5) return 2;
    check_iso_extraction(argv[4]);
    check(portcfg_is_game_dir(argv[1]), "Mercenaries product/data accepted");
    check(!portcfg_is_game_dir(argv[2]), "original MW2 folder refused");
    check(!portcfg_is_game_dir(argv[3]), "GBL folder refused");
    portcfg_defaults(&c);
    check(portcfg_resolve(&c, NULL, argv[1]) == 0, "Mercs folder resolves");
    check(strstr(c.cd, "/cd") != NULL && strstr(c.install, "/install") != NULL, "folder convention retained");
    check(c.renderer == PORTCFG_ED_DOS, "retail default is explicit");
    check(portcfg_resolve(&c, NULL, argv[2]) != 0, "bad explicit folder does not silently reuse remembered Mercs");
    snprintf(install, sizeof install, "%s/install", argv[4]);
    snprintf(cd, sizeof cd, "%s/cd", argv[4]);
    check(mkdir(install, 0755) == 0 && mkdir(cd, 0755) == 0, "test overlay created");
    check(!portcfg_is_game_dir(argv[4]), "empty install/cd directories are insufficient identity");
    snprintf(cfg, sizeof cfg, "%s/mercs.cfg", argv[4]);
    setenv("MW2_CONFIG", "/unchanged/mw2.cfg", 1);
    setenv("MERCS_CONFIG", cfg, 1);
    check(strcmp(portcfg_file(), cfg) == 0, "own configuration namespace");
    portcfg_defaults(&c);
    check(portcfg_resolve(&c, NULL, argv[1]) == 0 && portcfg_save(NULL, &c) == 0, "separate config written");
    f = fopen(cfg, "ab");
    if (!f || fprintf(f, "music=%s\ninstall=%s/custom-install\n", argv[4], argv[4]) < 0 ||
        fclose(f) != 0) {
        perror(cfg);
        return 2;
    }
    memset(&c, 0, sizeof c);
    check(portcfg_load(NULL, &c) == 0 && portcfg_is_game_dir(c.game), "separate config roundtrip");
    check(portcfg_resolve(&c, NULL, argv[1]) == 0 && strcmp(c.music, argv[4]) == 0,
          "explicitly reopening the same game retains its music override");
#ifndef _WIN32
    snprintf(target, sizeof target, "%s/game-alias", argv[4]);
    check(symlink(c.game, target) == 0 && portcfg_same_game(c.game, target), "game folder aliases identify one game");
    check(portcfg_resolve(&c, NULL, target) == 0 && strcmp(c.music, argv[4]) == 0,
          "launching through a game folder alias retains its music override");
#endif
    /* The launcher selects the edition's writable install in memory. */
    strcpy(c.install, "temporary-overlay-directory");
    c.aa = 2;
    check(portcfg_save(NULL, &c) == 0 && portcfg_load(NULL, &c) == 0 &&
          c.aa == 2 && strcmp(c.music, argv[4]) == 0 && strstr(c.install, "/custom-install"),
          "saving graphics options preserves explicit paths and omits the live overlay");

    snprintf(source, sizeof source, "%s/cd/SETTINGS.CFG", argv[4]);
    write_text(source, "original");
    dp_clear_roots(); dp_add_root(install); dp_add_root(cd);
    f = dp_fopen("settings.cfg", "rb"); check(f != NULL, "case-insensitive CD reads"); if (f) fclose(f);
    check(dp_fopen("settings.cfg", "wb") == NULL, "read roots alone never authorize writes");
    check(dp_set_write_root(install) == 0, "explicit writable overlay");
    write_overlay("settings.cfg", "wb", "changed");
    snprintf(target, sizeof target, "%s/install/settings.cfg", argv[4]);
    check(is_text(source, "original") && is_text(target, "changed"), "truncating write preserves original CD file");
    snprintf(source, sizeof source, "%s/cd/APPEND.CFG", argv[4]); write_text(source, "base");
    write_overlay("append.cfg", "ab", "+append");
    snprintf(target, sizeof target, "%s/install/append.cfg", argv[4]);
    check(is_text(source, "base") && is_text(target, "base+append"), "append copies fallback into overlay");
    snprintf(source, sizeof source, "%s/cd/UPDATE.CFG", argv[4]); write_text(source, "base");
    write_overlay("update.cfg", "r+b", "B");
    snprintf(target, sizeof target, "%s/install/update.cfg", argv[4]);
    check(is_text(source, "base") && is_text(target, "Base"), "r+ copies fallback into overlay");
    write_overlay("C:\\MEK\\Custom.MEK", "wb", "custom");
    snprintf(target, sizeof target, "%s/install/MEK/Custom.MEK", argv[4]);
    check(is_text(target, "custom"), "DOS paths and new subdirectories remain inside overlay");
    check(dp_fopen("../outside.cfg", "wb") == NULL, "parent traversal rejected");
#ifndef _WIN32
    snprintf(target, sizeof target, "%s/install/escape", argv[4]);
    check(symlink(cd, target) == 0, "symlink test prepared");
    check(dp_fopen("escape/SETTINGS.CFG", "wb") == NULL, "overlay symlink cannot redirect a write into CD");
#endif
    dp_clear_roots(); dp_add_root(cd);
    check(dp_fopen("SETTINGS.CFG", "wb") == NULL, "clearing roots also clears writable state");
#ifndef _WIN32
    {   /* a game folder copied from Windows, where case never mattered: "CD" holding "Mercs" (GitHub: Fedora refused a
         * folder that worked on Windows - "The requested DOS data is missing or invalid") */
        char mixed[2048], mixed_cd[2056], from[2048], to[2080], models[2048], tex[2048], kind[64], sky[2048], fog[2048];
        const char *const parts[] = {"PRODUCT.INI", "MERCS"};
        int k, have;
        snprintf(mixed, sizeof mixed, "%s/mixed", argv[4]);
        snprintf(mixed_cd, sizeof mixed_cd, "%s/CD", mixed);
        check(mkdir(mixed, 0755) == 0 && mkdir(mixed_cd, 0755) == 0, "mixed-case folder created");
        for (k = 0; k < 2; k++) {
            snprintf(from, sizeof from, "%s/cd/%s", argv[1], parts[k]);
            snprintf(to, sizeof to, "%s/%s", mixed_cd, k ? "Mercs" : "Product.ini");
            check(symlink(from, to) == 0, "mixed-case entry linked");
        }
        check(portcfg_is_game_dir(mixed), "mixed-case game folder accepted");
        check(portcfg_resolve(&c, NULL, mixed) == 0, "mixed-case game folder resolves");
        check(strcmp(c.music, argv[4]) != 0, "switching game folders re-resolves the music path");
        have = portcfg_edition(&c, PORTCFG_ED_DOS, models, tex, kind, sky, fog) == 0;
        check(have && strstr(models, "/CD/Mercs/") != NULL, "DOS archive found through CD/Mercs");
        dp_clear_roots(); setenv("MERCS_CD_DIR", c.cd, 1); setenv("MERCS_INSTALL_DIR", install, 1); dp_add_roots_from_env();
        check(dp_resolve("GAMEKEY.MAP", from, sizeof from) == 0 && strstr(from, "/CD/Mercs/") != NULL, "game files found through CD/Mercs");
        unsetenv("MERCS_CD_DIR"); unsetenv("MERCS_INSTALL_DIR"); dp_clear_roots();
    }
#endif
    printf("test_mercs_paths: %s (%d failures)\n", failures ? "FAILED" : "ok", failures);
    return failures != 0;
}

#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#endif

#include "mercspicker.h"
#include "wincompat.h"
#include "datapath.h"
#include "cdrip.h"
#include "prj.h"
#include "shelldb.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/wait.h>
#endif
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

#ifdef __linux__
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/syscall.h>
#endif
#define APP_TITLE "MechWarrior 2: Mercenaries"

static int path_copy(char *out, size_t n, const char *path)
{
    size_t k = path ? strlen(path) : 0;
    if (!out || !n || !k || k >= n) { errno = k >= n ? ENAMETOOLONG : EINVAL; return -1; }
    memcpy(out, path, k + 1);
    return 0;
}

int mercs_executable_path(const char *argv0, char *out, size_t n)
{
    char *absolute;
    if (!out || !n) { errno = EINVAL; return -1; }
    out[0] = 0;
#ifdef _WIN32
    mw2_exe_path(out, n);
    if (out[0]) return 0;
#elif defined(__APPLE__)
    {
        uint32_t size = 0;
        char *raw;
        (void)_NSGetExecutablePath(NULL, &size);
        if (size && (raw = malloc(size))) {
            if (_NSGetExecutablePath(raw, &size) == 0) {
                absolute = realpath(raw, NULL);
                if (absolute) {
                    int rc = path_copy(out, n, absolute);
                    free(absolute); free(raw); return rc;
                }
            }
            free(raw);
        }
    }
#elif defined(__linux__)
    {
        ssize_t k = readlink("/proc/self/exe", out, n - 1);
        if (k > 0 && (size_t)k < n - 1) { out[k] = 0; return 0; }
        out[0] = 0;
    }
#endif
    if (argv0 && (strchr(argv0, '/') || strchr(argv0, '\\')) && (absolute = realpath(argv0, NULL))) {
        int rc = path_copy(out, n, absolute);
        free(absolute); return rc;
    }
    if (argv0 && argv0[0]) {
        const char *base = SDL_GetBasePath();
        if (base) {
            const char *name = strrchr(argv0, '/');
            char *joined;
            size_t size;
            name = name ? name + 1 : argv0;
            size = strlen(base) + strlen(name) + 1;
            joined = malloc(size);
            if (joined) {
                snprintf(joined, size, "%s%s", base, name);
                absolute = realpath(joined, NULL);
                free(joined);
                if (absolute) {
                    int rc = path_copy(out, n, absolute);
                    free(absolute);  return rc;
                }
            }
            
        }
    }
    errno = ENOENT;
    return -1;
}

int mercs_gui_error(const char *message)
{
    fprintf(stderr, "%s: %s\n", APP_TITLE, message);
    return SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, APP_TITLE, message, NULL) ? 0 : -1;
}

#ifndef _WIN32
/* 1 selected, 0 cancelled, -1 command unavailable/no display/invalid output. */
static int run_picker(const char *cmd, char *out, size_t n)
{
    char line[PORTCFG_PATH], discard[256];
    int status, too_long = 0;
    size_t k;
    FILE *pipe = popen(cmd, "r");
    if (!pipe) return -1;
    if (!fgets(line, sizeof line, pipe)) line[0] = 0;
    else if (!strchr(line, '\n') && !feof(pipe)) too_long = 1;
    while (fgets(discard, sizeof discard, pipe)) {}   /* drain before waiting */
    status = pclose(pipe);
    if (status == -1 || !WIFEXITED(status) || WEXITSTATUS(status) == 127 || WEXITSTATUS(status) == 255) return -1;
    if (WEXITSTATUS(status) != 0) return 0;
    if (too_long) { errno = ENAMETOOLONG; return -1; }
    line[strcspn(line, "\r\n")] = 0;
    for (k = strlen(line); k > 1 && line[k - 1] == '/'; k--) line[k - 1] = 0;
    if (!line[0]) return 0;
    return path_copy(out, n, line) == 0 ? 1 : -1;
}
#endif


typedef struct {
    SDL_AtomicInt done;
    int result;
    char path[PORTCFG_PATH];
} setup_selection;

static void SDLCALL selected_path(void *userdata, const char *const *files, int filter)
{
    setup_selection *selection = userdata;
    (void)filter;
    selection->result = -1;
    if (files && !files[0]) selection->result = 0;
    else if (files) {
#ifdef _WIN32
        wchar_t wide[PORTCFG_PATH];
        BOOL substituted = FALSE;
        /* The rest of the port opens game data with the Windows ANSI APIs. */
        if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, files[0], -1, wide, PORTCFG_PATH) &&
            WideCharToMultiByte(CP_ACP, GetACP() == CP_UTF8 ? 0 : WC_NO_BEST_FIT_CHARS,
                                wide, -1, selection->path, PORTCFG_PATH,
                                NULL, GetACP() == CP_UTF8 ? NULL : &substituted) && !substituted)
            selection->result = 1;
#else
        if (path_copy(selection->path, sizeof selection->path, files[0]) == 0)
            selection->result = 1;
#endif
    }
    SDL_SetAtomicInt(&selection->done, 1);
}

static int pick_path(SDL_FileDialogType type, const char *title, char out[PORTCFG_PATH])
{
    static const SDL_DialogFileFilter disc_filter = {"Disc images (*.cue, *.iso)", "cue;CUE;iso;ISO"};
    SDL_PropertiesID props = SDL_CreateProperties();
    setup_selection selection = {0};
    if (!props) return -1;
    SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_TITLE_STRING, title);
    if (type == SDL_FILEDIALOG_OPENFILE) {
        SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, (void *)&disc_filter);
        SDL_SetNumberProperty(props, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, 1);
    }
    SDL_ShowFileDialogWithProperties(type, selected_path, &selection, props);
    while (!SDL_GetAtomicInt(&selection.done)) {
        SDL_PumpEvents();
        SDL_Delay(10);
    }
    SDL_DestroyProperties(props);
    if (selection.result == 1) path_copy(out, PORTCFG_PATH, selection.path);
#ifdef __linux__
    if (selection.result < 0) {
        /* The title and options are fixed program strings. Picker output is
         * used as a path and never interpolated into a command. */
        char command[384];
        const char *mode = type == SDL_FILEDIALOG_OPENFILE ?
            "--getopenfilename . '*.cue *.iso *.CUE *.ISO|Disc images'" : "--getexistingdirectory .";
        int n = snprintf(command, sizeof command, "kdialog %s --title '%s' 2>/dev/null", mode, title);
        if (n >= 0 && (size_t)n < sizeof command) return run_picker(command, out, PORTCFG_PATH);
    }
#endif
    return selection.result;
}

static int destination_has_entry(const char *path, const char *name)
{
    DIR *dir = opendir(path);
    struct dirent *entry;
    int found = 0;
    if (!dir) return -1;
    errno = 0;
    while ((entry = readdir(dir)) != NULL)
        if (SDL_strcasecmp(entry->d_name, name) == 0) { found = 1; break; }
    if (!entry && errno) found = -1;
    closedir(dir);
    return found;
}

/* Only used in the new private staging directory. ISO entries cannot create
 * symlinks, so cleanup removes only the extracted files and folders. */
static int remove_import_dir(const char *path)
{
    DIR *dir = opendir(path);
    struct dirent *entry;
    int ok = 1;
    if (!dir) return -1;
    while ((entry = readdir(dir)) != NULL) {
        char child[PORTCFG_PATH];
        int n, directory;
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) continue;
        n = snprintf(child, sizeof child, "%s/%s", path, entry->d_name);
        if (n < 0 || (size_t)n >= sizeof child) { ok = 0; continue; }
#ifdef _WIN32
        DWORD flags = GetFileAttributesA(child);
        if (flags == INVALID_FILE_ATTRIBUTES || (flags & FILE_ATTRIBUTE_REPARSE_POINT)) { ok = 0; continue; }
        directory = (flags & FILE_ATTRIBUTE_DIRECTORY) != 0;
#else
        struct stat st;
        if (lstat(child, &st) != 0) { ok = 0; continue; }
        directory = S_ISDIR(st.st_mode);
#endif
        if ((directory ? remove_import_dir(child) : remove(child)) != 0) ok = 0;
    }
    closedir(dir);
    return ok ? rmdir(path) : -1;
}

static int publish_cd(const char *from, const char *to)
{
#ifdef _WIN32
    return MoveFileA(from, to) ? 0 : -1;
#elif defined(__APPLE__)
    return renamex_np(from, to, RENAME_EXCL);
#else
    return syscall(SYS_renameat2, AT_FDCWD, from, AT_FDCWD, to, RENAME_NOREPLACE) == 0 ? 0 : -1;
#endif
}

static int validate_import(const char *stage, const char *cd)
{
    char file[PORTCFG_PATH], error[256];
    shelldb database = {0};
    prj_archive *archive;
    int valid;
    if (!portcfg_is_game_dir(stage) || dp_resolve_in(cd, "MERCS/MW2.PRJ", file, sizeof file) != 0)
        return 0;
    archive = prj_open(file, error, sizeof error);
    if (!archive) return 0;
    valid = prj_find_type(archive, "BWD") >= 0 && prj_find_type(archive, "MEK") >= 0;
    prj_close(archive);
    if (!valid || (dp_resolve_in(cd, "MERCS/DATABASE.MW2", file, sizeof file) != 0 &&
                   dp_resolve_in(cd, "DATABASE.MW2", file, sizeof file) != 0)) return 0;
    valid = shelldb_open(file, &database) == 0 && database.count == 120;
    shelldb_close(&database);
    return valid;
}

typedef struct {
    const char *image, *destination, *error;
    const cdrip_disc *cue;
    int rip_music, music_failed;
    SDL_AtomicInt done;
} setup_import;

static int extract_disc(const setup_import *job, const char *path)
{
    long first, sectors;
    int sector_size;
    const char *image;
    if (!job->cue) return dp_extract_iso(job->image, path);
    image = cdrip_data_track(job->cue, &first, &sectors, &sector_size);
    return dp_extract_iso_track(image, first, sectors, sector_size, path);
}

static const char *import_disc(setup_import *job)
{
    const char *destination = job->destination;
    char staged_music[PORTCFG_PATH], music[PORTCFG_PATH];
    char stage[PORTCFG_PATH], staged_cd[PORTCFG_PATH], cd[PORTCFG_PATH];
    const char *error = NULL;
    int exists;
    int a = snprintf(stage, sizeof stage, "%s/.mercs-import-%llx", destination,
                     (unsigned long long)SDL_GetPerformanceCounter());
    int b = snprintf(staged_cd, sizeof staged_cd, "%s/cd", stage);
    int c = snprintf(cd, sizeof cd, "%s/cd", destination);
    if (a < 0 || (size_t)a >= sizeof stage || b < 0 || (size_t)b >= sizeof staged_cd ||
        c < 0 || (size_t)c >= sizeof cd) return "The destination path is too long. Choose a folder with a shorter path.";
    exists = destination_has_entry(destination, "cd");
    if (exists < 0)
        return "The destination could not be read. Choose a writable folder.";
    if (exists) return "This folder already contains a cd entry. Choose a different destination, or use the existing game folder.";
    if (mkdir(stage, 0700) != 0) return "The destination could not be written. Choose a writable folder.";
    if (mkdir(staged_cd, 0700) != 0 || extract_disc(job, staged_cd) != 0)
        error = "The disc image could not be extracted. Check the image and the destination's free space.";
    if (!error && !validate_import(stage, staged_cd))
        error = "The image does not contain complete Mercenaries game data. Choose a retail or dedicated 3dfx Mercenaries disc image.";
    if (!error && publish_cd(staged_cd, cd) != 0)
        error = "The extracted files could not be moved into the selected folder. Check that the destination is writable and has no cd entry.";
    if (!error && job->rip_music) {
        int n = snprintf(staged_music, sizeof staged_music, "%s/music", stage);
        int m = snprintf(music, sizeof music, "%s/music", destination);
        if (n < 0 || (size_t)n >= sizeof staged_music || m < 0 || (size_t)m >= sizeof music ||
            destination_has_entry(destination, "music") != 0 || mkdir(staged_music, 0700) != 0 ||
            cdrip_music(job->cue, staged_music) != 0 || publish_cd(staged_music, music) != 0)
            job->music_failed = 1;
    }
    if (remove_import_dir(stage) != 0)
        fprintf(stderr, "Could not clean up temporary import directory: %s\n", stage);
    return error;
}

static int SDLCALL import_worker(void *userdata)
{
    setup_import *job = userdata;
    job->error = import_disc(job);
    SDL_SetAtomicInt(&job->done, 1);
    return 0;
}

static void import_with_status(setup_import *job)
{
    SDL_Window *window = SDL_CreateWindow("Importing Mercenaries disc…", 400, 88, 0);
    SDL_Renderer *renderer = window ? SDL_CreateRenderer(window, "software") : NULL;
    SDL_Thread *thread = SDL_CreateThread(import_worker, "Mercenaries disc import", job);
    if (thread) {
        while (!SDL_GetAtomicInt(&job->done)) {
            SDL_PumpEvents();
            if (renderer) {
                SDL_SetRenderDrawColor(renderer, 20, 23, 28, 255);
                SDL_RenderClear(renderer);
                SDL_SetRenderDrawColor(renderer, 243, 244, 246, 255);
                SDL_RenderDebugText(renderer, 20, 38, job->rip_music ? "Importing game files and music..." : "Copying and checking the disc files...");
                SDL_RenderPresent(renderer);
            }
            SDL_Delay(16);
        }
        SDL_WaitThread(thread, NULL);
    } else job->error = import_disc(job);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_FlushEvents(SDL_EVENT_QUIT, SDL_EVENT_QUIT);
}

static int setup_action(void)
{
    static const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Choose Game Folder"},
        {0, 2, "Import Disc Image"},
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Quit"}
    };
    const SDL_MessageBoxData dialog = {
        SDL_MESSAGEBOX_INFORMATION, NULL, "Set Up Mercenaries",
        "Choose your existing game folder, or import a Mercenaries disc image.\n"
        "Select the .cue for a BIN/CUE set, or select a data .iso.",
        SDL_arraysize(buttons), buttons, NULL
    };
    int button;
    if (!SDL_ShowMessageBox(&dialog, &button)) return -1;
    return button > 0 ? button : 0;
}

static int ask_for_music(int tracks)
{
    static const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Rip Music"},
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Skip Music"}
    };
    char message[192];
    const SDL_MessageBoxData dialog = {
        SDL_MESSAGEBOX_INFORMATION, NULL, "Import CD Music", message,
        SDL_arraysize(buttons), buttons, NULL
    };
    int button;
    snprintf(message, sizeof message,
             "This disc image contains %d audio track%s. Copy the music into the game folder as WAV files?",
             tracks, tracks == 1 ? "" : "s");
    return SDL_ShowMessageBox(&dialog, &button) && button == 1;
}

static int setup_game(portcfg *cfg, const char *exe_dir)
{
    char selected[PORTCFG_PATH], image[PORTCFG_PATH], message[PORTCFG_PATH + 160];
    for (;;) {
        portcfg chosen = *cfg;
        const char *error = NULL;
        int action = setup_action(), rc;
        if (action <= 0) return action;
        if (action == 1)
            rc = pick_path(SDL_FILEDIALOG_OPENFOLDER, "Select the Mercenaries game folder", selected);
        else {
            setup_import job = {.image = image, .destination = selected};
            cdrip_disc *cue = NULL;
            const char *extension;
            rc = pick_path(SDL_FILEDIALOG_OPENFILE, "Select a Mercenaries disc image", image);
            extension = rc == 1 ? strrchr(image, '.') : NULL;
            if (extension && !SDL_strcasecmp(extension, ".cue")) {
                cue = cdrip_open(image);
                if (!cue) error = "The cue sheet could not be read. Keep the BIN files it references with the cue sheet and check that they form a complete MODE1 disc image.";
            }
            if (rc == 1 && !error)
                rc = pick_path(SDL_FILEDIALOG_OPENFOLDER, "Choose or create the folder that will hold the game", selected);
            if (rc == 1 && !error) {
                job.cue = cue;
                if (cue && cdrip_audio_tracks(cue) && destination_has_entry(selected, "music") == 0)
                    job.rip_music = ask_for_music(cdrip_audio_tracks(cue));
                import_with_status(&job);
                error = job.error;
                if (job.music_failed)
                    mercs_gui_error("The game data was imported. The music could not be saved. Check available space and the destination's music folder.");
            }
            cdrip_close(cue);
        }
        if (rc < 0) return -1;
        if (!rc) continue;
        if (!error) {
            if (portcfg_resolve(&chosen, exe_dir, selected) == 0) {
                *cfg = chosen;
                return 1;
            }
            snprintf(message, sizeof message, "%s is not a Mercenaries game folder.\n\n"
                "Choose the folder containing cd/PRODUCT.INI and cd/MERCS/MW2.PRJ, or its parent if it is named Mercs-game.",
                selected);
            error = message;
        }
        if (mercs_gui_error(error) != 0) return -1;
    }
}

int mercs_pick_game_folder(portcfg *cfg, const char *exe_dir)
{
    int rc;
    if (!cfg) { errno = EINVAL; return -1; }
#ifndef _WIN32
    /* The existing GUI integration tests supply a stand-in folder chooser. */
    {
        const char *override = getenv("MERCS_PICKER");
        if (override) {
            char selected[PORTCFG_PATH];
            rc = run_picker(override, selected, sizeof selected);
            return rc == 1 && portcfg_resolve(cfg, exe_dir, selected) != 0 ? -1 : rc;
        }
    }
#endif
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) return -1;
    rc = setup_game(cfg, exe_dir);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    return rc;
}

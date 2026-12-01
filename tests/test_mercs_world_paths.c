/* Exercise the world path scheduler with the original SOL1 hangar lasers. */
#include "mech3d.h"

#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    static const struct { int ticks, x, z; } samples[] = {
        {72, 3000, -3000},     /* end of the second segment */
        {216, 3000, 3000},     /* closing segment ends at the first waypoint */
        {272, 3444, -1667},    /* a delayed update reaches the second segment */
        {774, -3500, -1500},   /* an update misses more than one circuit */
        {846, 0, 3000},        /* continue from the wrapped phase */
    };
    mech3d world = {0};
    prj_archive *archive;
    world3d_paths *paths = NULL;
    mech3d_part *laser = NULL;
    char error[256];
    int failed = 0;

    if (argc != 2) return 2;
    archive = prj_open(argv[1], error, sizeof error);
    if (!archive) {
        fprintf(stderr, "%s\n", error);
        return 2;
    }
    if (world3d_mission(archive, "SOL1SCN1", 1, &world) >= 0)
        paths = world3d_paths_load(archive, "SOL1SCN1", &world);
    for (int i = 0; paths && i < world.part_count; i++) {
        mech3d_part *part = &world.parts[i];
        if (part->moving && part->obj_index == 0 && !strcmp(part->rec, "SOL1ARE3")) {
            laser = part;
            break;
        }
    }
    if (!laser) {
        fputs("FAIL: SOL1ARE3 looping hangar laser is missing\n", stderr);
        failed = 1;
    }
    /* Each update is more than the filter's 54.3-tick time constant, so
     * the visible position snaps to the interpolated path target. */
    for (size_t i = 0; laser && i < sizeof samples / sizeof samples[0]; i++) {
        world3d_paths_step(paths, &world, (float)samples[i].ticks);
        if (laser->pos[0] != samples[i].x || laser->pos[1] != 11000 ||
            laser->pos[2] != samples[i].z || !laser->moving) {
            fprintf(stderr, "FAIL: SOL1 laser at tick %d: (%d, %d, %d), expected (%d, 11000, %d)\n",
                    samples[i].ticks, laser->pos[0], laser->pos[1], laser->pos[2],
                    samples[i].x, samples[i].z);
            failed = 1;
        }
    }
    world3d_paths_free(paths);
    mech3d_free(&world);
    prj_close(archive);
    if (!failed) puts("PASS: SOL1 hangar laser follows its loop after delayed updates.");
    return failed;
}

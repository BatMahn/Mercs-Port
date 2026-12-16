/* cdrip disc.cue OUTDIR: extract the data ISO and numbered WAV tracks. */
#include "cdrip.h"

#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>

int main(int argc, char **argv)
{
    char iso[2048], music[2048];
    cdrip_disc *disc;
    int a, b, rc;

    if (argc != 3) { fprintf(stderr, "usage: %s disc.cue OUTDIR\n", argv[0]); return 2; }
    a = snprintf(iso, sizeof iso, "%s/mw2cd.iso", argv[2]);
    b = snprintf(music, sizeof music, "%s/music", argv[2]);
    if (a < 0 || (size_t)a >= sizeof iso || b < 0 || (size_t)b >= sizeof music) return 1;
    disc = cdrip_open(argv[1]);
    if (!disc) {
        fprintf(stderr, "Cannot read the cue sheet and its referenced BINARY files: %s\n", argv[1]);
        return 1;
    }
    rc = (mkdir(argv[2], 0755) != 0 && errno != EEXIST) ||
         (mkdir(music, 0755) != 0 && errno != EEXIST) ||
         cdrip_data(disc, iso) != 0 || cdrip_music(disc, music) != 0;
    cdrip_close(disc);
    return rc;
}

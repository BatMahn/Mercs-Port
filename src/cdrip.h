#ifndef MERCS_CDRIP_H
#define MERCS_CDRIP_H

typedef struct cdrip_disc cdrip_disc;

/* MODE1 data and CD-DA audio from BINARY files referenced by the cue sheet.
 * The caller supplies the output ISO path and an existing music directory. */
cdrip_disc *cdrip_open(const char *cue);
int cdrip_audio_tracks(const cdrip_disc *disc);
int cdrip_data(const cdrip_disc *disc, const char *iso);
const char *cdrip_data_track(const cdrip_disc *disc, long *first, long *sectors, int *sector_size);
int cdrip_music(const cdrip_disc *disc, const char *directory);
void cdrip_close(cdrip_disc *disc);

#endif

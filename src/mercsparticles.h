/* Mercenaries palette particles. DOS MW2.EXE and dedicated 3dfx MERCSW;
 * Titanium's separate particle.PID path is not represented here. */
#ifndef MERCS_PARTICLES_H
#define MERCS_PARTICLES_H
#include <stddef.h>
#include <stdint.h>

#define MERCS_PARTICLE_EMITTERS 1000
#define MERCS_PARTICLE_POINTS 64
#define MERCS_PARTICLE_PRIMITIVES (MERCS_PARTICLE_EMITTERS * MERCS_PARTICLE_POINTS)
#define MERCS_WEATHER_CELLS 9
enum { MERCS_PARTICLES_DOS, MERCS_PARTICLES_3DFX };
enum {
    MERCS_PARTICLE_MISSILE = 1, MERCS_PARTICLE_DEBRIS, MERCS_PARTICLE_BALLISTIC,
    MERCS_PARTICLE_RAIN, MERCS_PARTICLE_SAND
};
typedef struct {
    int32_t pos[3], velocity[3], offset[MERCS_PARTICLE_POINTS][3], born;
    int32_t drift[3];   /* velocity variation of an individual weather emitter */
    int kind;
    uint8_t color, weather_cell;
} mercs_particle_emitter;
typedef struct {
    int32_t origin[3], spread[3], velocity[3];
    float rate, carry;
    int active;
    uint8_t palette[32];
} mercs_weather_cell;
typedef struct {
    mercs_weather_cell cells[MERCS_WEATHER_CELLS];
    int kind;
} mercs_weather;
typedef struct {
    mercs_particle_emitter emitter[MERCS_PARTICLE_EMITTERS];
    uint16_t active[MERCS_PARTICLE_EMITTERS], available[MERCS_PARTICLE_EMITTERS];
    uint16_t random_table[127];
    int count, free_count, edition, enabled, random_index;
    int32_t last_tick;
    mercs_weather weather;
    int (*random_value)(void *user, int limit); /* optional mission RNG or test stream */
    void *random_user;
} mercs_particles;
typedef struct { float pos[3], end[3]; uint8_t color, rain; int line; } mercs_particle_primitive;

void mercs_particles_init(mercs_particles *p, int edition, uint32_t seed);
void mercs_particles_enable(mercs_particles *p, int enabled);
/* Integer cm, once per original producer event. Smoke trails are
 * range-culled. Ballistic vectors are velocities, smoke vectors are moves. */
int mercs_particles_emit(mercs_particles *p, int kind, const int32_t origin[3],
                         const int32_t delta[3], int32_t now,
                         const int32_t eye[3], int32_t far_distance);
/* Once per simulation frame with a nonzero clock delta, never a redraw.
 * The originals advance drift once per frame, not once per 182-Hz tick. */
void mercs_particles_step(mercs_particles *p, int32_t now);
/* DOS WTHR record and its once-per-frame producer, after existing particles
 * have advanced. Positions and far distance are in world cm. */
void mercs_weather_load(mercs_weather *weather, const unsigned char *data, size_t size);
void mercs_particles_emit_weather(mercs_particles *p, const int32_t eye[3], int32_t far_distance, int ticks);
/* Original draw callbacks make a preliminary depth query using (0,0,pos.z).
 * Supply its camera Z in quarter cm; actual primitives retain full world xyz.
 * A missing callback selects near density (useful for non-viewer tests). */
int mercs_particles_collect(const mercs_particles *p,
                            int32_t (*depth_for_z)(void *user, int32_t z), void *user,
                            mercs_particle_primitive *out, int capacity);
int mercs_particles_collect_weather(const mercs_particles *p,
                                    float (*depth_for_point)(void *user, const float point[3]), void *user,
                                    int32_t far_distance, mercs_particle_primitive *out, int capacity);
#endif

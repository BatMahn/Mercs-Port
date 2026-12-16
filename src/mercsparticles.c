#include "mercsparticles.h"
#include <limits.h>
#include <string.h>

/* Behavioral authority: DOS 298f0/29684/29724,29ce0/29b10/29bb0,2a0d4/29f38/29fa4;
 * dedicated 3dfx 10042080/10041c50/10041cf0,100427a0/10042730/10042350.
 * See tests/fixtures/particles for instruction-derived fixtures and boundaries. */
static int32_t asr(int32_t x, unsigned bits)
{
    /* Define arithmetic right shift for negative values on every C compiler. */
    return x >= 0 ? x >> bits : (int32_t)(-((-(int64_t)x + ((1u << bits) - 1u)) >> bits));
}
static int32_t add32(int32_t a, int32_t b) { return (int32_t)((uint32_t)a + (uint32_t)b); }
static int32_t read32(const unsigned char *p)
{
    return (int32_t)((uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24);
}

static int random_n(mercs_particles *p, int n)
{
    int v;
    if (p->random_value) return p->random_value(p->random_user, n);
    v = p->random_table[p->random_index++];
    if (p->random_index == 127) p->random_index = 0;
    return v % n;
}
static void empty(mercs_particles *p)
{
    int i;
    p->count = 0; p->free_count = MERCS_PARTICLE_EMITTERS;
    for (i = 0; i < MERCS_PARTICLE_EMITTERS; ++i) p->available[i] = (uint16_t)i;
    for (i = 0; i < MERCS_WEATHER_CELLS; ++i) p->weather.cells[i].active = 0;
}
void mercs_particles_init(mercs_particles *p, int edition, uint32_t seed)
{
    int i;
    memset(p, 0, sizeof *p);
    p->edition = edition == MERCS_PARTICLES_3DFX ? edition : MERCS_PARTICLES_DOS;
    p->enabled = 1;
    empty(p);
    /* Keep a local table for standalone and dedicated 3Dfx particles.
     * DOS missions install their shared 0x5c764 stream after initialization. */
    for (i = 0; i < 127; ++i) {
        seed = p->edition == MERCS_PARTICLES_DOS ? seed * 1103515245u + 12345u : seed * 214013u + 2531011u;
        p->random_table[i] = (uint16_t)((seed >> 16) & 0x7fffu);
    }
}
void mercs_particles_enable(mercs_particles *p, int enabled)
{
    if (!enabled && p->count) empty(p);
    p->enabled = enabled != 0;
}
static int beyond_view(const int32_t origin[3], const int32_t eye[3], int32_t far_distance)
{
    int i; int64_t a[3], largest, sum;
    if (!eye || far_distance <= 0) return 0;
    for (i = 0; i < 3; ++i) { a[i] = (int64_t)origin[i] - eye[i]; if (a[i] < 0) a[i] = -a[i]; }
    largest = a[0] > a[1] ? a[0] : a[1]; if (a[2] > largest) largest = a[2];
    sum = a[0] + a[1] + a[2];
    return (3 * largest + sum) / 4 > far_distance;
}

void mercs_weather_load(mercs_weather *weather, const unsigned char *data, size_t size)
{
    /* DOS 0x16148 establishes nine camera-relative cells, then applies the
     * flagged per-cell records at 0x15f5c. Retail files use the common header. */
    const size_t header = 0xb4, cell_size = 0xf4;
    if (!weather || !data || size < header) return;
    const int32_t type = read32(data);
    if (type != 1 && type != 2) return;
    const uint32_t flags = (uint32_t)read32(data + 4);
    for (int i = 0; i < MERCS_WEATHER_CELLS; ++i)
        if ((flags & (0x10000u << i)) && size < header + (size_t)(i + 1) * cell_size) return;

    weather->kind = type == 2 ? MERCS_PARTICLE_SAND : MERCS_PARTICLE_RAIN;
    const int32_t density = flags & 4 ? read32(data + 0xb0) : 14;
    for (int i = 0; i < MERCS_WEATHER_CELLS; ++i) {
        mercs_weather_cell *cell = &weather->cells[i];
        cell->origin[0] = (i % 3 - 1) * 16384;
        cell->origin[1] = 10000;
        cell->origin[2] = (i / 3 - 1) * 16384;
        cell->spread[0] = cell->spread[2] = 20000;
        cell->spread[1] = 0;
        cell->velocity[0] = cell->velocity[2] = 0;
        cell->velocity[1] = type == 2 ? -5000 : -10000;
        cell->rate = (float)density * (1.0f / 182.0f);
        cell->carry = 0;
        if (flags & 8)
            for (int axis = 0; axis < 3; ++axis) cell->velocity[axis] = read32(data + 0xa4 + axis * 4);
        for (int shade = 0; shade < 32; ++shade)
            cell->palette[shade] = flags & 1 ? (uint8_t)read32(data + 8 + shade * 4) :
                (uint8_t)(shade < 16 ? 254 - shade / 2 : 239 - (shade - 16) / 2);
        if (flags & (0x10000u << i)) {
            const unsigned char *override = data + header + (size_t)i * cell_size;
            const uint32_t mask = (uint32_t)read32(override + 4);
            for (int axis = 0; axis < 3; ++axis) {
                if (mask & 2) cell->origin[axis] = read32(override + 0xc + axis * 4);
                if (mask & 0x40) cell->velocity[axis] = read32(override + 0xac + axis * 4);
                if (mask & 0x200) cell->spread[axis] = read32(override + 0xe4 + axis * 4);
            }
            if (mask & 4)
                for (int shade = 0; shade < 32; ++shade)
                    cell->palette[shade] = (uint8_t)read32(override + 0x18 + shade * 4);
        }
    }
}

void mercs_particles_emit_weather(mercs_particles *p, const int32_t eye[3], int32_t far_distance, int ticks)
{
    if (!p || !p->enabled || !p->weather.kind || ticks <= 0) return;
    for (int i = 0; i < MERCS_WEATHER_CELLS; ++i) {
        mercs_weather_cell *cell = &p->weather.cells[i];
        const double due = (double)ticks * cell->rate + cell->carry;
        if (!(due >= 1.0)) {
            cell->carry = (float)due;
            continue;
        }
        /* The converter can see the extended-precision sum, then the
         * accumulator subtracts from its stored float (DOS 0x15d85). */
        const int emissions = due < 65536.0 ? (int)due : 65536;
        cell->carry = due < 65536.0 ? (float)due - (float)emissions : 0.0f;
        for (int n = 0; n < emissions; ++n) {
            int32_t origin[3];
            for (int axis = 0; axis < 3; ++axis) {
                const int bound = cell->spread[axis];
                const int shift = bound > 0 ? random_n(p, bound) - bound / 2 : 0;
                origin[axis] = add32(cell->origin[axis], shift);
                if (axis != 1) origin[axis] = add32(eye[axis], origin[axis]);
            }
            if (cell->active >= 45 || p->free_count <= 0 || p->count + 1 >= MERCS_PARTICLE_EMITTERS ||
                beyond_view(origin, eye, far_distance)) continue;
            const int slot = p->available[--p->free_count];
            mercs_particle_emitter *e = &p->emitter[slot];
            e->kind = p->weather.kind;
            e->weather_cell = (uint8_t)i;
            memcpy(e->pos, origin, sizeof e->pos);
            memcpy(e->velocity, cell->velocity, sizeof e->velocity);
            /* Both original producers pass the X velocity twice
             * (0x15e36/0x15e44 and 0x15eee/0x15efc). */
            e->velocity[2] = e->velocity[0];
            memset(e->drift, 0, sizeof e->drift);
            if (e->kind == MERCS_PARTICLE_SAND) {
                e->drift[0] = random_n(p, 500) - 250;
                e->drift[2] = random_n(p, 500) - 250;
            }
            static const int jitter[3] = {10, 50, 10};
            int32_t step[3], offset[3];
            for (int axis = 0; axis < 3; ++axis) offset[axis] = step[axis] = asr(e->velocity[axis], 4);
            for (int point = 0; point < 32; ++point)
                for (int axis = 0; axis < 3; ++axis) {
                    offset[axis] = add32(offset[axis], step[axis]);
                    e->offset[point][axis] = add32(offset[axis], random_n(p, jitter[axis]) - jitter[axis] / 2);
                }
            ++cell->active;
            p->active[p->count++] = (uint16_t)slot;
        }
    }
}

int mercs_particles_emit(mercs_particles *p, int kind, const int32_t origin[3],
                         const int32_t delta[3], int32_t now,
                         const int32_t eye[3], int32_t far_distance)
{
    mercs_particle_emitter *e;
    int slot, i, j, n; int32_t step[3], offset[3];
    const int debris = kind == MERCS_PARTICLE_DEBRIS;
    if (!p || !p->enabled || !origin || !delta ||
        (kind != MERCS_PARTICLE_MISSILE && kind != MERCS_PARTICLE_BALLISTIC &&
         !(debris && p->edition == MERCS_PARTICLES_DOS)) ||
        p->count + 1 >= MERCS_PARTICLE_EMITTERS || p->free_count <= 0) return -1;
    if (kind != MERCS_PARTICLE_BALLISTIC && beyond_view(origin, eye, far_distance)) return -1;
    slot = p->available[--p->free_count];
    e = &p->emitter[slot];
    /* Deliberately retain uninitialized-by-this-producer slots on reuse. In
     * 3dfx, ballistic producer initializes40 entries; shared draw reads64. */
    e->kind = kind; e->born = now;
    memcpy(e->pos, origin, sizeof e->pos);
    n = debris ? 16 : kind == MERCS_PARTICLE_MISSILE ? (p->edition == MERCS_PARTICLES_DOS ? 16 : 64)
                                                    : (p->edition == MERCS_PARTICLES_DOS ? 10 : 40);
    for (j = 0; j < 3; ++j) {
        e->velocity[j] = debris ? delta[j] / 2 : asr(delta[j], kind == MERCS_PARTICLE_MISSILE ? 3 : 4);
        offset[j] = step[j] = kind == MERCS_PARTICLE_MISSILE ? asr(delta[j], 4) : delta[j] / n;
    }
    for (i = 0; i < n; ++i) {
        for (j = 0; j < 3; ++j) offset[j] = add32(offset[j], step[j]);
        for (j = 0; j < 3; ++j) {
            const int bound = j == 1 ? 50 : debris ? 4 : 10;
            e->offset[i][j] = add32(offset[j], kind == MERCS_PARTICLE_BALLISTIC ? 0 : random_n(p, bound) - bound / 2);
        }
    }
    p->active[p->count++] = (uint16_t)slot;
    return slot;
}
void mercs_particles_step(mercs_particles *p, int32_t now)
{
    int i = 0;
    if (!p || !p->enabled) return;
    const int64_t delta = (int64_t)now - p->last_tick;
    p->last_tick = now;
    while (i < p->count) {
        int slot = p->active[i], j;
        mercs_particle_emitter *e = &p->emitter[slot];
        const int weather = e->kind == MERCS_PARTICLE_SAND || e->kind == MERCS_PARTICLE_RAIN;
        int64_t age = (int64_t)now - e->born;
        int life = e->kind == MERCS_PARTICLE_MISSILE ? (p->edition == MERCS_PARTICLES_DOS ? 92 : 91) : 46;
        if (weather ? e->pos[1] <= 0 : age < 0 || age >= life) {
            if (weather) --p->weather.cells[e->weather_cell].active;
            p->available[p->free_count++] = (uint16_t)slot;
            memmove(p->active + i, p->active + i + 1, (size_t)(--p->count - i) * sizeof *p->active);
            continue;
        }
        if (weather) {
            /* 0x163fc and 0x1686c retire below ground on the next
             * callback. Continuing emitters draw one downward jitter. */
            if (delta > 0) {
                int gust = random_n(p, 10);
                for (j = 0; j < 3; ++j) {
                    const int32_t velocity = add32(e->velocity[j], j == 1 ? -gust : e->drift[j]);
                    const int32_t move = (int32_t)((uint32_t)velocity * (uint32_t)delta) / 182;
                    e->pos[j] = add32(e->pos[j], move);
                }
            }
        } else for (j = 0; j < 3; ++j) e->pos[j] = add32(e->pos[j], e->velocity[j]);
        if (e->kind == MERCS_PARTICLE_MISSILE) {
            /* Float constants loaded by the originals, evaluated without an
             * intermediate float store, then truncate toward zero. */
            double scale = p->edition == MERCS_PARTICLES_DOS ? (double)(1.0f / 91.0f) : (double)(1.0f / 90.0f);
            int c = (int)((double)age * scale * 17.0);
            e->pos[1] = add32(e->pos[1], random_n(p, 10));
            e->color = (uint8_t)(c < 2 ? 21 : 64 - c / 2);
        } else if (e->kind == MERCS_PARTICLE_DEBRIS) {
            int shade = (int)((double)age * (double)(1.0f / 45.0f) * 7.0);
            e->pos[1] = add32(e->pos[1], random_n(p, 10));
            e->color = (uint8_t)(222 - shade);
        } else if (!weather) e->color = 3;
        ++i;
    }
}
int mercs_particles_collect(const mercs_particles *p,
                            int32_t (*depth_for_z)(void *user, int32_t z), void *user,
                            mercs_particle_primitive *out, int capacity)
{
    int i, count = 0;
    if (!p || !p->enabled || !out || capacity <= 0) return 0;
    for (i = 0; i < p->count; ++i) {
        const mercs_particle_emitter *e = &p->emitter[p->active[i]];
        if (e->kind == MERCS_PARTICLE_SAND || e->kind == MERCS_PARTICLE_RAIN) continue;
        int32_t depth = depth_for_z ? depth_for_z(user, e->pos[2]) : 0;
        int j, k, n = p->edition == MERCS_PARTICLES_3DFX ? 64 : e->kind == MERCS_PARTICLE_BALLISTIC ? 10 : 16;
        int stride = e->kind != MERCS_PARTICLE_MISSILE && depth > 10000 ? 2 : 1;
        int line = e->kind == MERCS_PARTICLE_MISSILE && depth <= 20000;
        for (j = 0; j < n && count < capacity; j += stride) {
            mercs_particle_primitive *v = &out[count++];
            v->line = line; v->color = e->color; v->rain = 0;
            for (k = 0; k < 3; ++k) {
                int32_t c = add32(e->pos[k], e->offset[j][k]);
                v->pos[k] = (float)c;
                v->end[k] = (float)add32(c, line ? e->velocity[k] / 10 : 0);
            }
        }
    }
    return count;
}

int mercs_particles_collect_weather(const mercs_particles *p,
                                    float (*depth_for_point)(void *user, const float point[3]), void *user,
                                    int32_t far_distance, mercs_particle_primitive *out, int capacity)
{
    int count = 0;
    if (!p || !p->enabled || !p->weather.kind || !out || capacity <= 0) return 0;
    for (int i = 0; i < p->count && count < capacity; ++i) {
        const mercs_particle_emitter *e = &p->emitter[p->active[i]];
        if (e->kind != p->weather.kind) continue;
        const int rain = e->kind == MERCS_PARTICLE_RAIN;
        /* Rain draws two streaks using the next darker/brighter colour of
         * the original framebuffer. Sand draws one depth-tinted streak. */
        for (int point = 0; point < (rain ? 2 : 1) && count < capacity; ++point) {
            mercs_particle_primitive *v = &out[count];
            v->line = 1;
            v->rain = rain ? (uint8_t)(point + 1) : 0;
            for (int axis = 0; axis < 3; ++axis) {
                const int32_t start = add32(e->pos[axis], e->offset[point][axis]);
                const int32_t length = asr(rain ? e->velocity[axis] : e->drift[axis], rain ? 4 : 2);
                v->pos[axis] = (float)start;
                v->end[axis] = (float)add32(start, length);
            }
            const float depth = depth_for_point ? depth_for_point(user, v->pos) : 1.0f;
            if (!(depth > 0.0f)) continue;
            const float shade = far_distance > 0 ? depth * 32.0f / (float)far_distance : 0.0f;
            const int index = shade >= 31.0f ? 31 : (int)shade;
            v->color = p->weather.cells[e->weather_cell].palette[index];
            ++count;
        }
    }
    return count;
}

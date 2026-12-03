/* Test the observer at real simulator launch/move sites, with the renderer
 * disabled. The fixture kernel is separately compared to original code. */
#include <assert.h>
#include <stdio.h>
#include "mercsparticles.h"
#include "../src/msim.c"

typedef struct {
    msim *sim;
    mercs_particles particles;
    int calls, kind;
    float origin[3], delta[3];
} particle_capture;
static particle_capture cap;
static void particle_event(void *user, int kind, const float origin[3], const float delta[3])
{
    particle_capture *c = user;
    int j; int32_t p[3], d[3];
    c->calls++; c->kind = kind;
    memcpy(c->origin, origin, sizeof c->origin);
    memcpy(c->delta, delta, sizeof c->delta);
    for (j = 0; j < 3; ++j) { p[j] = (int32_t)origin[j]; d[j] = (int32_t)delta[j]; }
    mercs_particles_emit(&c->particles, kind, p, d, sim_ticks(c->sim), NULL, 0);
}
static void same_sim(msim *on, const msim *off)
{
    on->on_particle = NULL; on->shot_user = NULL;
    assert(!memcmp(on, off, sizeof *on));
    on->on_particle = particle_event; on->shot_user = &cap;
}

static void dos_mission_particles(void)
{
    const float from[3] = {0, 8000, 0}, to[3] = {0, 8000, 10000};
    msim *s = calloc(1, sizeof *s);
    assert(s);
    s->dos_particles = malloc(sizeof *s->dos_particles);
    assert(s->dos_particles);
    msim_dos_int = 1;
    fx_set_timing(1);
    combat_set_weapon_profile(COMBAT_PROFILE_DOS);
    ai_dos_rng_seed(&s->dos_rng, 93);
    mercs_particles_init(s->dos_particles, MERCS_PARTICLES_DOS, 1);
    s->dos_particles->random_value = dos_particle_random;
    s->dos_particles->random_user = s;
    assert(spawn_shot_h(s, 36, -1, from, to, 0, -2) && s->dos_rng.index == 1);
    s->now = 33;
    s->fx_delta_ticks = 6;
    projectiles_step(s, 6);
    assert(s->dos_rng.index == 49 && s->dos_particles->count == 1);
    mercs_particles_step(s->dos_particles, 6);
    assert(s->dos_rng.index == 50);
    s->dos_particle_far = 100;
    projectiles_step(s, 6);
    assert(s->dos_rng.index == 50 && s->dos_particles->count == 1);

    /* A DOS impact starts four smoke-producing pieces. Their launch uses
     * six Gaussian samples each, then each debris callback consumes 48
     * ordinary draws before the particle age step. */
    s->dos_particle_far = 150000;
    s->planet.gravity_g = 1;
    spawn_debris(s, 4, from);
    assert(s->dos_rng.gaussian_index == 24 && s->dos_rng.index == 50);
    debris_step(s, 6);
    assert(s->dos_rng.index == (50 + 4 * 48) % 127 && s->dos_particles->count == 5);
    mercs_particles_step(s->dos_particles, 6);
    assert(s->dos_rng.index == (50 + 4 * 48 + 5) % 127);
    for (int i = 1; i < 5; ++i)
        assert(s->dos_particles->emitter[s->dos_particles->active[i]].color == 222);

    /* BET4, first active chunk at tick 20902. */
    msim_debris chunk = {.p = {3227, 10002, -16581}, .v = {577407 / 65536.0f,
                        68923 / 65536.0f, -92484 / 65536.0f}, .moving = 1};
    dos_chunk_step(s, &chunk, 33);
    assert(chunk.p[0] == 3518 && chunk.p[1] == 10020 && chunk.p[2] == -16628);
    assert(chunk.v[1] == 4903 / 65536.0f);
    assert(s->dos_particles->count == 6);

    /* The model remains in use when its motion slot is released. */
    assert(s->debris[1].dos_motion_slot == 2);
    s->debris[1].moving = 0;
    spawn_debris(s, 1, from);
    assert(s->debris_count == 5 && s->debris[4].dos_motion_slot == 2);
    assert(s->debris[1].dos_chunk_slot == 1 && s->debris[4].dos_chunk_slot == 4);

    /* Expiry hides the model while its motion continues. A new impact
     * reuses the same authored object and its still-occupied motion slot. */
    s->debris[0].until = 1;
    dos_expire_chunks(s, 1);
    assert(s->debris[0].moving && s->debris[0].until == 0);
    spawn_debris(s, 1, to);
    assert(s->debris_count == 5 && s->debris[0].dos_motion_slot == 1);
    assert(s->debris[0].until == 1820 && s->debris[0].p[2] == to[2]);

    /* The first smoke event in the paired BET4 replay is close enough
     * from the posed eye. Measuring from the body culls it for a frame. */
    const float edge[3] = {7326, 7852, -6521}, move[3] = {-843, 441, -2380};
    s->player[2] = -152900;
    s->player_centre_h = 513;
    projectile_particle(s, MERCS_PARTICLE_MISSILE, edge, move);
    assert(s->dos_particles->count == 6);
    s->pl_mech_ok = s->pl_mech.eye_ok = 1;
    s->pl_mech.eye_pos[1] = 875;
    s->pl_mech.eye_pos[2] = 50;
    projectile_particle(s, MERCS_PARTICLE_MISSILE, edge, move);
    assert(s->dos_particles->count == 7);
    msim_free(s);
    free(s);
    msim_dos_int = 0;
    fx_set_timing(0);
    combat_set_weapon_profile(COMBAT_PROFILE_RETAIL);
}

int main(void)
{
    msim *on = calloc(1, sizeof *on), *off = calloc(1, sizeof *off);
    const float from[3] = {1000, 2000, 3000}, to[3] = {-9000, 2000, 3000};
    int w, j, launch_events = 0, move_events = 0;
    assert(on && off);
    for (w = 0; w < SIM_WEAPON_COUNT; ++w) {
        float before[3];
        int kind = combat_weapon_kind(w), missile = kind == 3 || kind == 4 || kind == 9 || kind == 10 || kind == 12;
        memset(on, 0, sizeof *on); memset(off, 0, sizeof *off);
        on->player_unit.destroyed = off->player_unit.destroyed = 1; /* no unrelated player fire */
        on->rng = off->rng = 12345;
        on->planet.gravity_g = off->planet.gravity_g = 1;
        memset(&cap, 0, sizeof cap); cap.sim = on;
        mercs_particles_init(&cap.particles, MERCS_PARTICLES_DOS, 1);
        on->on_particle = particle_event; on->shot_user = &cap;
        spawn_shot_h(on, w, -1, from, to, 0, -2);
        spawn_shot_h(off, w, -1, from, to, 0, -2);
        same_sim(on, off);
        assert(on->shot_count == 1 && cap.calls == (kind == 5));
        if (kind == 5) {
            /* Table speed is cm per 182-Hz tick. For the axis-aligned launch,
             * the original producer is at from + 2*velocity, with NO dt. */
            assert(cap.kind == MERCS_PARTICLE_BALLISTIC);
            assert(cap.delta[0] == -combat_weapon_speed(w));
            assert(cap.delta[1] == 0 && cap.delta[2] == 0);
            assert(cap.origin[0] == from[0] - 2 * combat_weapon_speed(w));
            assert(cap.origin[1] == from[1] && cap.origin[2] == from[2]);
            if (w == 43) assert(cap.origin[0] == 400 && cap.delta[0] == -300);
            ++launch_events;
        }
        before[0] = on->shots[0].x; before[1] = on->shots[0].y; before[2] = on->shots[0].z;
        cap.calls = 0;
        combat_step(on, 0.033f); combat_step(off, 0.033f);
        mercs_particles_step(&cap.particles, 6);
        same_sim(on, off);
        assert(on->shot_count == 1 && cap.calls == missile);
        if (missile) {
            float after[3] = {on->shots[0].x, on->shots[0].y, on->shots[0].z};
            assert(cap.kind == MERCS_PARTICLE_MISSILE);
            for (j = 0; j < 3; ++j) {
                assert(cap.origin[j] == before[j]);
                assert(cap.delta[j] == after[j] - before[j]);
            }
            assert(cap.delta[0] < -combat_weapon_speed(w)); /* the full frame, not one tick */
            ++move_events;
        }
        cap.calls = 0; on->shots[0].life = off->shots[0].life = 0;
        combat_step(on, 0.033f); combat_step(off, 0.033f);
        same_sim(on, off);
        assert(!on->shot_count && !cap.calls); /* an expired missile emits nothing */
    }
    for (w = 0; w < 8; ++w) {
        const int intervals[] = {1, 2, 5, 16, 33, 34, 100, 333};
        int ms = intervals[w], total = 0;
        off->now = 0;
        for (j = 0; j < 1000; ++j) {
            total += msim_fx_ticks_for_step(off, ms);
            off->now += ms;
            assert(total == sim_ticks(off));
        }
    }
    printf("PASS: all 66 weapon observers, %d ballistic launches, %d missile frame moves; entire simulator/RNG state unchanged; 8000 accumulated-clock steps\n", launch_events, move_events);
    dos_mission_particles();
    puts("PASS: DOS missile and debris smoke use shared draws, integer motion and the posed eye");
    free(on); free(off);
    return 0;
}

/* GPS -> world_actor -> msim's regular ai_view -> linked ai_step.
 * Observe the real caller without replacing its view construction or AI.
 * Two authored scenes, with controlled combat/mind/RNG preconditions; this
 * is a data-transport test, not an uninterrupted mission-playthrough test.
 */
#include "msim.h"
static void observe_ai_step(const ai_library *, ai_mind *, const ai_view *, float);
static void observe_missile_warning(ai_mind *, const ai_view *, int,
                                    int (*)(void *, int), void *);
#define ai_step observe_ai_step
#define ai_missile_warning observe_missile_warning
#include "../src/msim.c"
#undef ai_step
#undef ai_missile_warning
#include <assert.h>
#include "../tests/fixtures/ai-validation/mercs_ai_transport_cases.h"

static msim *observed_sim;
static int observed_actor, step_calls, missile_calls;
static ai_view delivered, missile_delivered;
static int input_state, result_forced, result_queue;
static unsigned result_rng;

static void observe_ai_step(const ai_library *lib, ai_mind *m,
                            const ai_view *view, float dt)
{
    int selected = observed_sim && m == &observed_sim->minds[observed_actor];
    if (selected) { delivered = *view; input_state = m->state; step_calls++; }
    ai_step(lib, m, view, dt); /* actual linked implementation, unchanged view */
    if (selected) {
        result_forced = m->forced_man;
        result_queue = m->queue5;
        result_rng = m->rng;
    }
}

static void observe_missile_warning(ai_mind *m, const ai_view *view, int level,
                                    int (*side)(void *, int), void *ctx)
{
    if (observed_sim && m == &observed_sim->minds[observed_actor]) {
        missile_delivered = *view;
        missile_calls++;
    }
    ai_missile_warning(m, view, level, side, ctx);
}

static int find_actor(const world_actor *actors, int count,
                       const mercs_ai_transport_fixture *f)
{
    int i, matching = 0;
    for (i = 0; i < count; i++)
        if (actors[i].table == f->table && strcmp(actors[i].name, f->name) == 0 &&
            strcasecmp(actors[i].skel, f->skeleton) == 0 && matching++ == f->ordinal)
            return i;
    return -1;
}

static void verify_authored_fields(prj_archive *archive, const bwd_mission *mission,
                                   const world_actor *actor,
                                   const mercs_ai_transport_fixture *f)
{
    int r, k, found = 0, matching = 0, class_found = 0, n;
    prj_record skeleton;
    bwd_chunk *chunks;
    for (r = 0; r < mission->record_count; r++) {
        const bwd_record *record = &mission->records[r];
        if (strcasecmp(record->name, f->record) != 0) continue;
        assert(!record->external); /* this is the authored archive entry */
        for (k = 0; k < record->chunk_count; k++) {
            const bwd_chunk *chunk = &record->chunks[k];
            bwd_gps gps;
            if (strcmp(chunk->tag, "GPS") || bwd_gps_decode(chunk, &gps)) continue;
            if (gps.table != f->table || strcmp(gps.name, f->name) ||
                strcasecmp(gps.skeleton, f->skeleton)) continue;
            if (matching++ != f->ordinal) continue;
            assert(gps.control == 2 && !gps.is_player);
            assert(chunk->size >= 20);
            /* Direct raw bytes cross-check the decoder as well as loader. */
            assert((unsigned)f->raw == (unsigned)(chunk->data[18] | chunk->data[19] << 8));
            assert((uint16_t)gps.attributes[5] == (unsigned)f->raw);
            assert(actor->ai_gps5 == (uint8_t)gps.attributes[5]);
            assert(actor->ai_level == gps.pilot_level && gps.pilot_level == f->level);
            assert(strcasecmp(actor->loadout, gps.loadout) == 0);
            found++;
        }
    }
    assert(found == 1);
    /* A skeleton class is different from the GPS objective-class word. */
    assert(prj_read_named(archive, "BWD", f->skeleton, &skeleton) == PRJ_OK);
    n = bwd_chunks(skeleton.data, skeleton.size, NULL, 0);
    assert(n > 0);
    chunks = calloc((size_t)n, sizeof *chunks); assert(chunks);
    assert(bwd_chunks(skeleton.data, skeleton.size, chunks, n) == n);
    for (k = 0; k < n; k++) if (strcmp(chunks[k].tag, "GP") == 0 && chunks[k].size >= 4) {
        int cls = (int16_t)(chunks[k].data[2] | chunks[k].data[3] << 8);
        assert(actor->unit_class == cls && cls == f->unit_class);
        class_found++;
    }
    assert(class_found == 1);
    free(chunks); prj_record_free(&skeleton);
}

static void run_fixture(prj_archive *archive, const mercs_ai_transport_fixture *f)
{
    world_actor *actors = NULL;
    bwd_mission mission;
    msim *sim = calloc(1, sizeof *sim);
    int count = 0, selected, i, k, target = -1;
    ai_mind *mind;
    assert(sim);
    assert(bwd_mission_load(archive, f->scene, &mission) == 0);
    assert(world3d_actors(archive, f->scene, &actors, &count) == 0);
    assert(count == (strcmp(f->scene, "MCC1SCN1") == 0 ? 8 : 7));
    selected = find_actor(actors, count, f); assert(selected >= 0);
    verify_authored_fields(archive, &mission, &actors[selected], f);
    assert(msim_init(sim, archive, f->scene, actors, count) == 0);
    if (!(sim->ai_ok && sim->minds && sim->units && sim->armed[selected]))
        fprintf(stderr, "%s/%s: ai_ok=%d, selected=%d, loadout=%s, armed=%d\n",
                f->scene, f->name, sim->ai_ok, selected, actors[selected].loadout, sim->armed[selected]);
    assert(sim->ai_ok && sim->minds && sim->units && sim->armed[selected]);
    assert(sim->units[selected].weapon_count > 0 && actors[selected].speed > 0);

    /* Isolate the reaction from mission orders and AIT transitions. Keep
     * the loaded actor's trait, level, class, speed, name, model and position.
     * Other combatants remain real loaded targets but do not run AI/fire.
     */
    memset(&sim->ai, 0, sizeof sim->ai);
    sim->logic.table_count = 0;
    sim->player_online_at = 0;
    for (i = 0; i < count; i++) {
        sim->seen_node[i] = -1;
        sim->online_at[i] = 0;
        sim->powered_down[i] = i != selected;
        sim->units[i].heat = 0;
        sim->units[i].jets = 0;
        sim->units[i].no_jump = 1;
        sim->units[i].ai_trigger = 0;
        for (k = 0; k < sim->units[i].weapon_count; k++) sim->units[i].weapons[k].state = -1;
        if (i != selected && actors[i].friendly != actors[selected].friendly && sim->armed[i])
            target = i;
    }
    assert(target >= 0);
    mind = &sim->minds[selected];
    ai_init(mind, AIP_DEFLT);
    mind->progs[1] = -1;
    mind->state = AI_ATTACK;
    mind->target = 1;
    mind->tgt = target;
    mind->man = mind->prev_man = 0;
    mind->forced_man = -1;
    mind->man_limit = 1000000;
    ai_set_fire_delay(mind, msim_dos_int, 0, 1000000);
    mind->rng = f->seed;

    observed_sim = sim; observed_actor = selected;
    step_calls = missile_calls = 0;
    memset(&delivered, 0, sizeof delivered);
    msim_step(sim, 50);
    assert(step_calls == 1 && input_state == AI_ATTACK);
    assert(delivered.has_enemy && delivered.moving && delivered.out_of_weapons);
    assert(!delivered.can_jump && delivered.heat == 0);
    assert(delivered.pilot_level == f->level && delivered.unit_class == f->unit_class);
    assert(delivered.charge_flee_threshold == f->threshold);
    assert(result_forced == f->forced && result_queue == f->queue && result_rng == f->final_rng);
    /* The transport fields remain the authored fields after the actual step. */
    assert(actors[selected].ai_gps5 == f->raw && actors[selected].ai_level == f->level);
    assert(actors[selected].unit_class == f->unit_class);

    /* Exercise the separate missile-warning view construction too. This
     * checks transport only; the exhausted-weapons consumer is regular AI.
     */
    missile_warning(sim, selected, 1);
    assert(missile_calls == 1);
    assert(missile_delivered.pilot_level == f->level);
    assert(missile_delivered.unit_class == f->unit_class);
    assert(missile_delivered.charge_flee_threshold == f->threshold);
    printf("PASS: %s/%s[%d] %s: raw=%u class=%d level=%d threshold=%d roll=%d forced=%d rng=%u; regular+missile views\n",
           f->scene, f->record, f->ordinal, f->name, (unsigned)actors[selected].ai_gps5,
           delivered.unit_class, delivered.pilot_level, delivered.charge_flee_threshold,
           f->roll, result_forced, result_rng);
    observed_sim = NULL;
    msim_free(sim); free(sim);
    for (i = 0; i < count; i++) mech3d_free(&actors[i].mech);
    free(actors); bwd_mission_free(&mission);
}

static void original_tra1_leg_turn(void)
{
    /* Consecutive DOS movement frames from TRA1's Catapult, sampled at
     * 0x31981 after the servo update and before the object yaw is written. */
    static const struct { int ticks, demand, rate, yaw; } frames[] = {
        {29, -4240974, -2277560, -4950430},
        {30, -4343400, -3425248, -5515031},
        {31, -4405101, -3987756, -6194264},
        {32, -4433950, -4252167, -6941897},
        {32, -4433950, -4359890, -7708471},
        {31, -4433950, -4402405, -8458331}
    };
    int32_t rate = 0;
    float yaw = -4587523 / 65536.0f;
    assert(dos_ai_leg_demand(-819.2f, 0.0f) == 0);
    assert(dos_ai_leg_demand(-819.2f, 26.5f * 1820000.0f / 65536.0f) == frames[0].demand);
    for (size_t i = 0; i < sizeof frames / sizeof frames[0]; i++) {
        yaw = dos_ai_leg_step(&rate, frames[i].demand, yaw, frames[i].ticks);
        assert(rate == frames[i].rate);
        assert(lrintf(yaw * 65536.0f) == frames[i].yaw);
    }
    puts("PASS: six consecutive DOS TRA1 Catapult turn rates and headings");
}

static void original_gra1_travel(void)
{
    /* GRA1 Crab frames at DOS 0x312a1. The velocities are 16.16
     * cm per tick and the attempted displacements are signed whole cm. */
    static const struct { int ticks, vx0, vz0, vx1, vz1, dx, dz; } frames[] = {
        {61,      0,  228480,      0,  228480,   0, 212},
        {49,      0,  228480,  86926,  211281,  32, 164},
        {44,  86926,  211281, 146546,  174981,  78, 129},
        {23, 223856,   24749, 231262,   -2621,  79,   3},
        {22, 231262,       0, 242174,  -26136,  79,  -5},
        {31, 440535, -214956, 337181, -164550, 183, -90},
    };
    const float units = 182.0f / 65536.0f;
    for (size_t i = 0; i < sizeof frames / sizeof frames[0]; i++) {
        assert(floorf(dos_ai_travel(frames[i].vx0 * units, frames[i].vx1 * units, frames[i].ticks)) == frames[i].dx);
        assert(floorf(dos_ai_travel(frames[i].vz0 * units, frames[i].vz1 * units, frames[i].ticks)) == frames[i].dz);
    }
    puts("PASS: six original DOS GRA1 movement segments");
}

static void original_gra1_aim_servos(void)
{
    /* Consecutive GRA1 Crab frames after startup on OmarDell, from the
     * DOS controller at 0x30cf6 and 0x30d06. Pitch in DOS is down-positive. */
    static const struct { int ticks, twist, pitch; } frames[] = {
        {13, 703459, 69333}, {12, 1275361, 110222}, {13, 1826713, 139752},
        {13, 2312307, 158619}, {12, 2707088, 169746}, {14, 3116960, 178400}
    };
    float twist = 0.0f, pitch = 0.0f;
    for (size_t i = 0; i < sizeof frames / sizeof frames[0]; i++) {
        twist = msim_dos_aim_servo(twist, 90.0f, frames[i].ticks, 109);
        pitch = msim_dos_aim_servo(pitch, -192000 / 65536.0f, frames[i].ticks, 36);
        assert(lrintf(twist * 65536.0f) == frames[i].twist);
        assert(lrintf(-pitch * 65536.0f) == frames[i].pitch);
    }
    puts("PASS: six original DOS GRA1 torso and pitch servo frames");
}

static void original_player_aim_servos(void)
{
    /* DOS GRA1 player holds Period and keypad 8, then releases them.
     * Both axes keep moving after release with the last demands. */
    static const struct { int ticks, yaw_in, pitch_in, yaw, pitch; } frames[] = {
        {13, 30240, 40320, 10920, 14560},
        {14, 88560, 118080, 41113, 54817},
        {13, 177120, 236160, 90226, 120301},
        {14, 293760, 391680, 169378, 225837},
        {13, 440640, 587520, 267333, 356444},
        {14, 615600, 820800, 402770, 537026},
        {15, 820800, 1094400, 576949, 769265},
        {15, 1058400, 1411200, 777553, 1036737},
        {15, 1328400, 1771200, 1007072, 1342763},
        {16, 1328400, 1771200, 1149884, 1533179},
        {16, 1328400, 1771200, 1229224, 1638966},
    };
    float yaw = 0.0f, pitch = 0.0f;
    for (size_t i = 0; i < sizeof frames / sizeof frames[0]; i++) {
        yaw = msim_dos_aim_servo(yaw, frames[i].yaw_in / 65536.0f, frames[i].ticks, 36);
        pitch = msim_dos_aim_servo(pitch, -frames[i].pitch_in / 65536.0f, frames[i].ticks, 36);
        assert(lrintf(yaw * 65536.0f) == frames[i].yaw);
        assert(lrintf(-pitch * 65536.0f) == frames[i].pitch);
    }
    puts("PASS: eleven original DOS player torso and pitch servo frames");
}

static void gra1_fire_profile(prj_archive *archive)
{
    const int old_dos = msim_dos_int, old_ai_dos = ai_dos_int;
    for (int dos = 0; dos <= 1; dos++) {
        world_actor *actors = NULL;
        int count, crab = -1;
        msim *sim = calloc(1, sizeof *sim);
        msim_dos_int = ai_dos_int = dos;
        assert(sim && world3d_actors(archive, "GRA1SCN1", &actors, &count) == 0);
        for (int i = 0; i < count; i++) if (!strcmp(actors[i].skel, "CRAB")) crab = i;
        assert(crab >= 0 && actors[crab].ai_gps6 == 0);
        assert(msim_init(sim, archive, "GRA1SCN1", actors, count) == 0);
        assert(sim->units[crab].hold_fire_above == (dos ? 48.0f : 65.0f));
        if (dos) {
            /* Original GRA1 at tick 457, firing elevation -267418 in Q16. */
            sim->player[0] = 0;
            sim->player[2] = -50000;
            sim->player_unit.y = 513 - sim->player_centre_h;
            sim->units[crab].y = 5102 - sim->centre_h[crab];
            sim->online_at[crab] = 66;
            observed_sim = sim;
            observed_actor = crab;
            step_calls = 0;
            msim_step(sim, 33);
            observed_sim = NULL;
            assert(step_calls == 1 && delivered.has_enemy && delivered.enemy_is_player);
            assert(fabsf(delivered.enemy_elev - (-267418 / 65536.0f)) < 0.0001f);
            ai_mind *mind = &sim->minds[crab];
            assert(mind->twist == 0.0f && mind->pitch == 0.0f);
            assert(mind->twist_demand == 0.0f && mind->pitch_demand == 0.0f);
            msim_step(sim, 33);
            assert(mind->twist == 0.0f && mind->pitch == 0.0f);
            assert(mind->twist_demand > 90.0f);
            msim_step(sim, 33);
            assert(mind->twist > 0.0f && mind->twist < 90.0f);
            assert(actors[crab].mech.twist == mind->twist);
        }
        msim_free(sim);
        free(sim);
        world3d_free_actors(actors, count);
    }
    msim_dos_int = old_dos;
    ai_dos_int = old_ai_dos;
    puts("PASS: GRA1 Crab uses DOS heat, firing elevation and startup aim order");
}

static void replay_tra1_instructor(prj_archive *archive)
{
    /* Original DOS player checkpoints through Nav Delta. Replay the player's
     * position to isolate the instructor from player-autopilot differences. */
    static const struct { int tick, x, y, z; float yaw; } player[] = {
        {227,   -60000,  513, 165000, 129.99995f},
        {9474,  -13460,  846, 158267, 197.22887f},
        {13090, -23697, 2914, 136879, 211.69617f},
        {13152, -23904, 3106, 136530, 227.56583f},
        {20040, -68763, 3037, 138589, 274.28307f},
        {21798, -78900, 2194, 139381, 274.77911f},
        {23550, -89449, 4614, 140076, 243.90668f},
        {25257, -95411, 1666, 145378, 330.51027f},
        {26971, -100863, 6110, 155029, 330.74426f},
        {28675, -106334, 5089, 164727, 331.06313f},
        {30419, -111874, 3135, 174697, 331.55681f},
        {32135, -117168, 2558, 184575, 359.81114f},
        {32185, -117272, 2537, 184878, 14.19894f}
    };
    static const struct { int tick, x, z, order; float tolerance; } instructor_check[] = {
        {20040, -77716, 140280, 4, 4000.0f},
        {30420, -110569, 173961, 3, 3000.0f},
        {32160, -116187, 183550, 2, 3000.0f}
    };
    const size_t last = sizeof player / sizeof player[0] - 1;
    size_t segment = 0, check = 0;
    mech3d world = {0};
    world_actor *actors;
    msim *sim = calloc(1, sizeof *sim);
    int count, instructor = -1;
    const int old_msim_dos = msim_dos_int, old_ai_dos = ai_dos_int;

    assert(sim);
    combat_set_weapon_profile(COMBAT_PROFILE_DOS);
    msim_dos_int = ai_dos_int = 1;
    assert(world3d_actors(archive, "TRA1SCN1", &actors, &count) == 0);
    for (int i = 0; i < count; i++)
        if (!strcmp(actors[i].group, "TRA1USR1")) instructor = i;
    assert(instructor >= 0 && msim_init(sim, archive, "TRA1SCN1", actors, count) == 0);
    sim->dos_end = 1;
    assert(world3d_mission(archive, "TRA1SCN1", 1, &world) > 0);
    msim_set_world(sim, &world);

    const size_t checks = sizeof instructor_check / sizeof instructor_check[0];
    for (int tick = 0; tick <= player[last].tick && check < checks; tick += 6) {
        while (segment + 1 < last && player[segment + 1].tick <= tick) segment++;
        size_t next = segment + 1;
        float fraction = tick >= player[segment].tick ?
            (float)(tick - player[segment].tick) / (player[next].tick - player[segment].tick) : 0;
        sim->player[0] = player[segment].x + (player[next].x - player[segment].x) * fraction;
        sim->player[2] = player[segment].z + (player[next].z - player[segment].z) * fraction;
        sim->player_unit.y = player[segment].y + (player[next].y - player[segment].y) * fraction - sim->player_centre_h;
        sim->player_facing = player[segment].yaw;
        msim_step(sim, (tick + 6) * 1000 / 182 - tick * 1000 / 182);
        if (tick == instructor_check[check].tick) {
            const int32_t *pos = actors[instructor].mech.origin;
            float error = hypotf((float)pos[0] - instructor_check[check].x,
                                 (float)pos[2] - instructor_check[check].z);
            int order = sim->logic.current[1];
            if (error >= instructor_check[check].tolerance || order != instructor_check[check].order)
                fprintf(stderr, "TRA1 Catapult at tick %d: (%d, %d), %.1f m from DOS, order %d\n",
                        tick, pos[0], pos[2], (double)error / 100, order);
            assert(error < instructor_check[check].tolerance && order == instructor_check[check].order);
            check++;
        }
    }
    assert(check == checks);

    msim_free(sim);
    free(sim);
    world3d_free_actors(actors, count);
    mech3d_free(&world);
    msim_dos_int = old_msim_dos;
    ai_dos_int = old_ai_dos;
    puts("PASS: TRA1 Catapult route with original DOS player checkpoints");
}

static void dos_ai_startup_contact(prj_archive *archive)
{
    const int old_msim_dos = msim_dos_int;
    msim_dos_int = 1;
    for (int online = 0; online <= 1; online++) {
        world_actor *actors;
        msim *sim = calloc(1, sizeof *sim);
        int count, instructor = -1;
        assert(sim && world3d_actors(archive, "TRA1SCN1", &actors, &count) == 0);
        for (int i = 0; i < count; i++)
            if (!strcmp(actors[i].group, "TRA1USR1")) instructor = i;
        assert(instructor >= 0 && msim_init(sim, archive, "TRA1SCN1", actors, count) == 0);
        sim->logic.table_count = 0;
        sim->online_at[instructor] = online ? 0.0f : 1000.0f;
        sim->powered_down[instructor] = 0;

        int32_t *pos = actors[instructor].mech.origin;
        const int spawn_x = pos[0], spawn_z = pos[2];
        sim->player[0] = (float)spawn_x;
        sim->player[2] = (float)spawn_z - 200.0f;
        sim->player_unit.y = 5000.0f;
        float instructor_y = sim->player_unit.y + sim->player_centre_h - sim->centre_h[instructor] + 200.0f;
        sim->units[instructor].y = instructor_y;
        sim->units[instructor].vy = -10.0f;
        msim_step(sim, 50);
        if (online) {
            assert(pos[0] != spawn_x || pos[2] != spawn_z);
        } else {
            assert(pos[0] == spawn_x && pos[2] == spawn_z);
            assert(sim->units[instructor].y < instructor_y);
        }

        msim_free(sim);
        free(sim);
        world3d_free_actors(actors, count);
    }
    msim_dos_int = old_msim_dos;
    puts("PASS: airborne DOS Catapult checks contact after startup");
}

int main(int argc, char **argv)
{
    char error[256];
    prj_archive *archive;
    size_t i;
    if (argc != 3) {
        fprintf(stderr, "usage: %s MW2.PRJ game-data-root\n", argv[0]);
        return 2;
    }
    archive = prj_open(argv[1], error, sizeof error);
    if (!archive) { fprintf(stderr, "%s\n", error); return 1; }
    dp_clear_roots(); dp_add_root(argv[2]);
    original_tra1_leg_turn();
    original_gra1_travel();
    original_gra1_aim_servos();
    original_player_aim_servos();
    gra1_fire_profile(archive);
    for (i = 0; i < sizeof mercs_ai_transport_fixtures / sizeof mercs_ai_transport_fixtures[0]; i++)
        run_fixture(archive, &mercs_ai_transport_fixtures[i]);
    replay_tra1_instructor(archive);
    dos_ai_startup_contact(archive);
    prj_close(archive); dp_clear_roots();
    printf("PASS: %zu native GPS -> actor -> msim -> AI fixtures across 2 authored scenes; 8 missile-view captures\n", i);
    return 0;
}

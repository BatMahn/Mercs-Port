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
    assert(dos_ai_leg_demand(-819.2f, 0.0f, 0) == 0);
    assert(dos_ai_leg_demand(-819.2f, 26.5f * 1820000.0f / 65536.0f, 0) == frames[0].demand);
    /* Executed DOS 0x32684–0x3273d with GP class 8 at 80 km/h. */
    assert(dos_ai_leg_demand(-819.2f, 800000.0f * 182.0f / 65536.0f, 1) == -1638716);
    assert(dos_ai_leg_demand(32.3f, 800000.0f * 182.0f / 65536.0f, 1) == 64607);
    for (size_t i = 0; i < sizeof frames / sizeof frames[0]; i++) {
        yaw = msim_dos_leg_step(&rate, frames[i].demand, yaw, frames[i].ticks);
        assert(rate == frames[i].rate);
        assert(lrintf(yaw * 65536.0f) == frames[i].yaw);
    }
    puts("PASS: six consecutive DOS TRA1 Catapult turn rates and headings");
}

static void original_player_ground_control(void)
{
    /* GRA1 and BET1 player input at DOS 0x3273a. The controller
     * truncates the drive servo to whole km/h before applying cosine. */
    const float speed_scale = 182.0f / 65536.0f;
    assert(msim_dos_player_turn_demand(1.0f, 389128 * speed_scale, 0, 1) == 4647869);
    assert(msim_dos_player_turn_demand(-20447232.0f / 67108864.0f, 389129 * speed_scale, 0, 1) == -1416148);
    assert(msim_dos_player_turn_demand(46399488.0f / 67108864.0f, 428752 * speed_scale, 0, 1) == 3030590);
    assert(msim_dos_player_turn_demand(1.0f, 0.0f, 0, 1) == 90 * 65536);
    assert(msim_dos_player_turn_demand(1.0f, 0.0f, 1, 1) == 180 * 65536);
    assert(msim_dos_player_turn_demand(1.0f, 0.0f, 0, 0) == 0);

    /* The GRA1 move at tick 2919 still uses the heading from 2864. */
    int32_t velocity[2] = {0, 389184}, move[2];
    msim_dos_ground_motion(2426085, 389129, 55, velocity, move);
    assert(move[0] == 98 && move[1] == 293);
    assert(velocity[0] == 234245 && velocity[1] == 310699);
    puts("PASS: original GRA1 and BET1 player turn demands and GRA1 ground move");
}

static void original_mcc1_drive(void)
{
    /* OmarDell capture of the Commando at DOS 0x30d27, starting at
     * tick 1778. Throttle is relative to its 1024 idle value. */
    static const struct { int ticks, slow, throttle, speed; } frames[] = {
        {23, 0, 304,      0}, {22, 0, 409, 146950}, {23, 0, 452, 259757},
        {22, 1, 467, 283394}, {23, 1, 473, 305131}, {23, 1, 475, 322573},
        {23, 1, 476, 336007}, {23, 1, 476, 346245}
    };
    const float scale = 65536.0f / 182.0f;
    const float top = 791.0f * 1024.0f / scale;
    ai_mind m = {.throttle = 477.0f / 1024.0f};
    for (size_t i = 0; i < sizeof frames / sizeof frames[0]; ++i) {
        m.drive_slow = frames[i].slow;
        dos_ai_mech_drive(&m, top, 0, 1, frames[i].ticks);
        assert(lrintf(m.thr_servo * 1024.0f) == frames[i].throttle);
        assert(lrintf(m.spd_servo * scale) == frames[i].speed);
    }
    puts("PASS: eight original MCC1 Commando throttle and speed servo updates");
}

static void dos_gait_clock(void)
{
    msim *sim = calloc(1, sizeof *sim);
    world_actor actor = {.have_anim = 1};
    combat_unit unit = {0};
    ai_mind mind = {.dos_gait_throttle = 0.5f};
    anim_player player = {.on = 1, .cur = 0, .key = 0, .dur = 55, .left = 6, .len = 55};
    int armed = 0;
    const int old_dos = msim_dos_int;
    msim_dos_int = 1;
    assert(sim);
    actor.anim.key_count = 2;
    actor.anim.key_flags[1] = 0x800;
    sim->actor_count = 1;
    sim->actors = &actor;
    sim->units = &unit;
    sim->armed = &armed;
    sim->minds = &mind;
    sim->anim_pl = &player;
    /* 5 -> 37 ms crosses six ticks. Using 32 ms x 182 drops the step. */
    sim->now = 5;
    sim->fx_delta_ticks = msim_fx_ticks_for_step(sim, 32);
    pose_actors(sim, 0.032f);
    assert(player.key == 1 && unit.footstep_sound == MERCS_SOUND_FOOTSTEP_OTHER);
    free(sim);
    msim_dos_int = old_dos;
    puts("PASS: DOS gait publishes the footstep on the whole-tick boundary");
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

static void original_mcc3_patrol_sweep(void)
{
    /* MCC3 Sentinel's inputs after DOS 0x2e3f8 on OmarDell. */
    static const struct { int tick, throttle, twist, deadline; } frames[] = {
        {305, 0, -5, 369}, {348, 0, -5, 369}, {390, 0, -10, 454},
        {432, 0, -10, 454}, {475, 0, -15, 539}, {516, 0, -15, 539},
        {558, 0, -20, 622}, {952, 0, -45, 1016}, {993, 0, -45, 1016},
        {1035, 0, -50, 1099}, {1078, 0, -50, 1099}, {1121, 0, -45, 1185},
        {1771, 0, -10, 1791}, {1815, 0, -5, 1879}, {1859, 477, -5, 1879},
        {1903, 477, 0, 1935}, {1947, 477, 5, 1979}
    };
    const int old_dos = ai_dos_int;
    ai_library library = {0};
    ai_mind mind;
    ai_view view = {.unit_class = 1, .has_goal = 1, .goal_dist = 50000};
    ai_init(&mind, -1);
    mind.state = AI_GODIRECT;
    ai_dos_int = 1;
    for (size_t i = 0; i < sizeof frames / sizeof frames[0]; ++i) {
        if (i == 7) { mind.twist_demand = -40; mind.dos_sweep_at = 932; }
        if (i == 12) { mind.twist_demand = -10; mind.dos_sweep_at = 1791; }
        mind.throttle = frames[i].throttle / 1024.0f;
        view.now_tick = frames[i].tick;
        ai_step(&library, &mind, &view, 0.25f);
        assert(mind.twist_demand == frames[i].twist);
        assert(mind.dos_sweep_at == frames[i].deadline);
    }
    ai_dos_int = old_dos;
    puts("PASS: DOS MCC3 Sentinel torso sweep preserves the recorded direction and deadline");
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
            sim->units[crab].ground = sim->units[crab].y;
            sim->units[crab].dos_grounded = 1;
            sim->logic.current[actors[crab].table] = sim->seen_node[crab] = 1;
            sim->powered_down[crab] = 0;
            sim->minds[crab].state = AI_TARGET;
            sim->minds[crab].tgt = -1;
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
            assert(mind->twist_demand == 90.0f && mind->pitch_demand < 0.0f);
            msim_step(sim, 33);
            assert(mind->twist == 0.0f && mind->pitch == 0.0f);
            assert(mind->twist_demand == 90.0f && mind->pitch_demand < 0.0f);
            const float pitch_input = mind->pitch_demand;
            msim_step(sim, 33);
            assert(mind->twist == msim_dos_aim_servo(0, 90, sim->fx_delta_ticks, 109));
            assert(mind->pitch == msim_dos_aim_servo(0, pitch_input, sim->fx_delta_ticks, 36));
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

static void dos_landing_brake(void)
{
    /* Adjacent Q16 velocities and world heights sampled at DOS 0x38a84. */
    static const struct { int y, vy, fuel, thrust, held, expected; } cases[] = {
        {19999, -899860, 1, 1, 0, 1}, {19999, -899859, 1, 1, 0, 0},
        {19999, -793993, 1, 1, 1, 1}, {19999, -793992, 1, 1, 1, 0},
        {19999, -850000, 1, 1, 0, 0}, {19999, -850000, 1, 1, 1, 1},
        {20000, -899860, 1, 1, 0, 0}, {20000, 0, 1, 1, 1, 1},
        {19999, -899860, 0, 1, 0, 1}, {19999, -899860, -1, 1, 0, 0},
        {19999, -899860, 1, 0, 0, 0}
    };
    combat_unit u = {0};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        u.vy = cases[i].vy / 65536.0f;
        u.jet_ddy = (float)cases[i].thrust;
        u.jet_fuel = (float)cases[i].fuel;
        assert(dos_landing_jet(&u, (float)cases[i].y, cases[i].held) == cases[i].expected);
    }
    puts("PASS: DOS AI landing brake uses world height, retained input and exact Q16 thresholds");
}

static void dos_avoidance_cadence(void)
{
    /* DOS 0x38b38 at tick 4632 with an existing left-side obstacle.
     * Oracle collision work was intercepted, leaving geometry and timing. */
    msim *sim = calloc(1, sizeof *sim);
    world_actor actor = {.unit_class = 1};
    combat_unit unit = {0};
    ai_mind mind = {.dos_avoid_at = 4633, .dos_avoid_factor = 32768};
    float turn = 0;
    int side = 1;
    assert(sim);
    sim->actors = &actor;
    sim->units = &unit;
    sim->avoid_side = &side;
    sim->avoid_turn = &turn;
    sim->now = (4632 * 1000 + 181) / 182;
    dos_avoid_obstacles(sim, 0, &mind, 45, 300, 750.0f / 1024, 0);
    assert(mind.turn == 300 && mind.throttle == 750.0f / 1024 && mind.dos_avoid_at == 4633);
    mind.dos_avoid_at = 4632;
    mind.turn = 200;
    dos_avoid_obstacles(sim, 0, &mind, 45, 300, 750.0f / 1024, 0);
    assert(mind.turn == 200 && side == 1 && mind.dos_avoid_at == 4723);
    mind.dos_avoid_at = 4632;
    dos_avoid_obstacles(sim, 0, &mind, 0, 300, 750.0f / 1024, 1);
    assert(side == 1 && mind.dos_avoid_at == 4632);
    dos_avoid_obstacles(sim, 0, &mind, 0, 300, 750.0f / 1024, 0);
    assert(side == 0 && mind.dos_avoid_at == 4814);
    bwd_transform basis;
    float from[3], to[3];
    bwd_transform_identity(&basis);
    basis.m[9] = 10000; basis.m[10] = 1600; basis.m[11] = -20000;
    dos_avoid_probe_points(&basis, 2500, 1, -1, 501, from, to);
    assert(from[0] == 9500 && from[1] == 1600 && from[2] == -20000);
    assert(to[0] == 8750 && to[1] == 1600 && to[2] == -17500);
    free(sim);
    puts("PASS: DOS obstacle cadence and wall-probe endpoints match executed original cases");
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

static void startup_deadlines(void)
{
    const int old_dos = msim_dos_int;
    msim *sim = calloc(1, sizeof *sim);
    assert(sim);
    sim->now = 1003;
    sim->player_unit.shutdown = 1;
    /* A seed of zero makes the first roll zero. DOS 0x32bbd sets
     * the deadline to tick 182 + 1092 and 0x32c85 waits past it. */
    msim_dos_int = 1;
    assert(msim_player_restart(sim));
    assert(sim->player_online_at == 7006);
    assert(msim_ticks_at(7005) == 1274 && msim_ticks_at(7006) == 1275);

    sim->rng = 0;
    sim->player_unit.shutdown = 1;
    msim_dos_int = 0;
    assert(msim_player_restart(sim));
    assert(fabsf(sim->player_online_at - 6970.033f) < 0.001f);
    msim_dos_int = old_dos;
    free(sim);
    puts("PASS: DOS startup waits past the exact deadline and Windows keeps its original duration");
}

static void dos_combat_clock(prj_archive *archive)
{
    const int old_dos = msim_dos_int;
    msim *sim = calloc(1, sizeof *sim);
    world_actor *actors = NULL;
    int count;
    assert(sim && world3d_actors(archive, "GRA1SCN1", &actors, &count) == 0);
    combat_set_weapon_timing(1);
    msim_dos_int = 1;
    assert(msim_init(sim, archive, "GRA1SCN1", actors, count) == 0);
    assert(sim->dos_rng.index == 0 && sim->player_online_at == INFINITY);
    sim->now = 4;
    sim->player_unit.weapon_count = 1;
    sim->player_unit.weapons[0] = (combat_weapon){.weapon = 23, .state = CW_RECYCLE, .t = 90};
    msim_step(sim, 1);
    assert(sim->fx_delta_ticks == 0 && sim->player_unit.weapons[0].t == 90);
    assert(sim->player_unit.weapons[0].state == CW_RECYCLE);
    assert(sim->dos_rng.index == 2);   /* the player's delay and startup sound precede the first order pass */
    assert(sim->player_startup_sound_variant == sim->dos_rng.values[1] % 10);
    assert(isfinite(sim->player_online_at));
    for (int i = 0; i < count; i++) assert(sim->online_at[i] == INFINITY);
    sim->player_online_at = 0;
    msim_step(sim, 1);
    assert(sim->fx_delta_ticks == 1 && sim->player_unit.weapons[0].state == CW_READY);
    int resting = 0;
    for (int i = 0; i < count; i++) {
        if (sim->armed[i] && sim->powered_down[i]) {
            assert(sim->online_at[i] == INFINITY);
            resting++;
        } else if (sim->armed[i]) assert(isfinite(sim->online_at[i]));
    }
    assert(resting >= 2);
    /* A center-torso hit and the first leg loss both use the mission's
     * uniform table. The actual fall takes a separate signed draw. */
    ai_dos_rng_seed(&sim->dos_rng, 93);
    unsigned before = sim->dos_rng.index;
    combat_damage_at(&sim->player_unit, 1, 3, &sim->rng);
    assert(sim->dos_rng.index == (before + 1) % 127);
    while (sim->dos_rng.values[sim->dos_rng.index] % 100 < 95)
        (void)ai_dos_rng_roll(&sim->dos_rng, 100);
    before = sim->dos_rng.index;
    sim->units[0].slot_count[6] = 0;
    combat_destroy_location(&sim->units[0], 7, &sim->rng);
    assert(sim->units[0].immobile && sim->units[0].fall_active);
    assert(sim->dos_rng.index == (before + 1) % 127 && sim->dos_rng.gaussian_index == 1);
    msim_dos_int = old_dos;
    msim_free(sim);
    free(sim);
    world3d_free_actors(actors, count);
    puts("PASS: DOS weapon cycles follow whole mission ticks across short frames");
}

static void dos_startup_controller_order(prj_archive *archive)
{
    const int old_msim = msim_dos_int, old_ai = ai_dos_int;
    msim *sim = calloc(1, sizeof *sim);
    world_actor *actors = NULL;
    int count;
    assert(sim && world3d_actors(archive, "SPA3SCN1", &actors, &count) == 0);
    msim_dos_int = ai_dos_int = 1;
    assert(msim_init(sim, archive, "SPA3SCN1", actors, count) == 0);
    msim_step(sim, 6);
    assert(sim->dos_rng.index == 2 && count >= 3);
    msim_step(sim, 100);
    /* Original at 0x2c68f and 0x32bb8: each of the three lead units
     * draws its target-entry deadline and then its controller startup. */
    const int32_t now = msim_ticks_at(sim->now);
    for (int i = 0; i < 3; i++) {
        assert(actors[i].leader && (sim->minds[i].state == AI_TARGET || sim->minds[i].state == AI_ATTACK));
        const unsigned target = sim->dos_rng.values[2 + 2 * i] % 10;
        const unsigned startup = sim->dos_rng.values[3 + 2 * i] % 364;
        assert(sim->minds[i].dos_fire_at == now + (int32_t)target * 18);
        assert(sim->online_at[i] == dos_tick_deadline_ms(sim->now, 1093 + startup));
        assert(sim->minds[i].throttle == 0 && sim->minds[i].twist == 0 && sim->minds[i].pitch == 0);
        assert(!sim->units[i].ai_trigger);
    }
    assert(sim->dos_rng.index == 8);
    msim_free(sim);
    free(sim);
    world3d_free_actors(actors, count);
    msim_dos_int = old_msim;
    ai_dos_int = old_ai;
    puts("PASS: SPA3 alternates target assignment and startup draws in DOS unit-controller order");
}

static void dos_turret_startup(prj_archive *archive)
{
    const int old_dos = msim_dos_int, old_ai = ai_dos_int;
    /* MCC2 retail DOS, seed 93. The turret controller enters state 3 on
     * the first two callbacks. At tick 335 it sets all six deadlines in
     * unit order, with the mission AI still in state 11. */
    static const int frames[] = {235, 287, 335};
    static const int deadlines[] = {1431, 1612, 1528, 1750, 1769, 1769};
    world_actor *actors = NULL;
    mech3d world = {0};
    msim *sim = calloc(1, sizeof *sim);
    int count;
    msim_dos_int = ai_dos_int = 1;
    assert(sim && world3d_actors(archive, "MCC2SCN1", &actors, &count) == 0);
    assert(msim_init(sim, archive, "MCC2SCN1", actors, count) == 0);
    assert(world3d_mission(archive, "MCC2SCN1", 1, &world) > 0);
    ai_dos_rng_seed(&sim->dos_rng, 93);
    msim_set_world(sim, &world);
    sim->player_vertical = 1;
    assert(count == 11);
    for (size_t frame = 0; frame < sizeof frames / sizeof frames[0]; ++frame) {
        const int32_t at = (frames[frame] * 1000 + 181) / 182;
        msim_step(sim, at - sim->now);
        for (int i = 5; i < count; ++i) {
            assert(actors[i].unit_class == 3 && sim->units[i].offline);
            assert(sim->minds[i].state == AI_SHUTDOWN);
            if (frame < 2) assert(sim->online_at[i] == INFINITY);
            else assert(sim->online_at[i] == (float)(((deadlines[i - 5] + 1) * 1000 + 181) / 182));
        }
    }
    assert(sim->dos_rng.index == 16);
    while (msim_ticks_at(sim->now) <= 1772) {
        const int32_t previous_tick = msim_ticks_at(sim->now);
        msim_step(sim, 6);
        for (int i = 5; i < count; ++i) {
            assert(sim->units[i].offline == (previous_tick <= deadlines[i - 5]));
            assert(sim->minds[i].state == AI_SHUTDOWN && !sim->units[i].ai_trigger);
        }
    }
    msim_free(sim);
    free(sim);
    world3d_free_actors(actors, count);
    mech3d_free(&world);
    msim_dos_int = old_dos;
    ai_dos_int = old_ai;
    puts("PASS: MCC2 reproduces all six DOS turret startup deadlines under shutdown orders");
}

static void dos_patrol_first_drive(prj_archive *archive)
{
    /* MCC2 original, seed 93. The Trebuchet keeps full left steering at
     * reactor startup, and its first published throttle is 477 of 1024. */
    static const int frames[] = {
        230, 280, 327, 374, 420, 467, 512, 558, 604, 650, 696, 741, 786,
        831, 876, 921, 966, 1011, 1056, 1101, 1146, 1191, 1236, 1281,
        1326, 1371, 1416, 1462, 1508, 1554, 1600, 1646
    };
    const int old_dos = msim_dos_int, old_ai = ai_dos_int;
    world_actor *actors = NULL;
    mech3d world = {0};
    msim *sim = calloc(1, sizeof *sim);
    int count;
    msim_dos_int = ai_dos_int = 1;
    assert(sim && world3d_actors(archive, "MCC2SCN1", &actors, &count) == 0);
    assert(count > 0 && !strcmp(actors[0].skel, "TREBUCHE"));
    assert(msim_init(sim, archive, "MCC2SCN1", actors, count) == 0);
    assert(world3d_mission(archive, "MCC2SCN1", 1, &world) > 0);
    ai_dos_rng_seed(&sim->dos_rng, 93);
    msim_set_world(sim, &world);
    sim->player_vertical = 1;
    for (size_t frame = 0; frame < sizeof frames / sizeof frames[0]; ++frame) {
        const int tick = frames[frame];
        msim_step(sim, (tick * 1000 + 181) / 182 - sim->now);
        if (tick >= 1371) {
            assert(sim->minds[0].state == AI_GODIRECT && fabsf(sim->minds[0].turn + 819.2f) < 0.01f);
            assert(sim->minds[0].throttle == (tick < 1462 ? 0 : 477.0f / 1024.0f));
        }
    }
    assert(abs(actors[0].mech.origin[0] + 13018) <= 5 && abs(actors[0].mech.origin[2] - 33547) <= 5);
    msim_free(sim);
    free(sim);
    world3d_free_actors(actors, count);
    mech3d_free(&world);
    msim_dos_int = old_dos;
    ai_dos_int = old_ai;
    puts("PASS: MCC2 DOS patrol retains its turn input and starts moving at 477/1024 throttle");
}

static void dos_gunship_first_drive(prj_archive *archive)
{
    /* BIG1 seed 94, original gunship at (11100, 10758, 51000). These
     * frames straddle the first short ANIM key and the drive slowdown. */
    static const struct { int tick, x, y, z, heading, speed; } frames[] = {
        {6108, 11100, 10458, 51000, 0, 0},
        {6130, 11100, 10158, 51020, 0, 244855},
        {6153, 11100, 9858, 51090, -464039, 432820},
        {6176, 11094, 9558, 51205, -1101926, 473996},
        {6199, 11072, 9258, 51347, -1814544, 509762},
        {6222, 11026, 8958, 51503, -2550146, 538487}
    };
    const int old_dos = msim_dos_int;
    const int old_jet_clock = combat_jet_refill_dos;
    world_actor *actors = NULL;
    mech3d world = {0};
    msim *sim = calloc(1, sizeof *sim);
    int count;
    msim_dos_int = combat_jet_refill_dos = 1;
    assert(sim && world3d_actors(archive, "BIG1SCN1", &actors, &count) == 0);
    const int ship = 4;
    assert(count > ship && !strcmp(actors[ship].group, "BIG1ENS5") && actors[ship].anim.track_count == 1);
    assert(msim_init(sim, archive, "BIG1SCN1", actors, count) == 0);
    assert(world3d_mission(archive, "BIG1SCN1", 1, &world) > 0);
    msim_set_world(sim, &world);
    sim->now = (6085 * 1000 + 181) / 182;
    sim->online_at[ship] = 0;
    sim->powered_down[ship] = 0;
    sim->units[ship].y = sim->units[ship].ground = 758;
    sim->units[ship].dos_grounded = 1;
    sim->minds[ship].throttle = 477.0f / 1024.0f;
    sim->minds[ship].turn = -819.2f;
    for (size_t i = 0; i < sizeof frames / sizeof frames[0]; ++i) {
        const int32_t next = (frames[i].tick * 1000 + 181) / 182;
        const int32_t dt_ms = next - sim->now;
        sim->fx_delta_ticks = msim_fx_ticks_for_step(sim, dt_ms);
        sim->now = next;
        const float dt = dt_ms / 1000.0f;
        actor_motion_step(sim, ship, dt_ms, dt, NULL);
        pose_actors(sim, dt);
        assert(actors[ship].mech.origin[0] == frames[i].x && actors[ship].mech.origin[2] == frames[i].z);
        assert(sim->units[ship].y + sim->centre_h[ship] == frames[i].y);
        assert(lrintf(actors[ship].mech.heading * 65536.0f) == frames[i].heading);
        assert(lrintf(sim->minds[ship].spd_servo * (65536.0f / 182.0f)) == frames[i].speed);
    }
    assert(sim->minds[ship].drive_slow);
    msim_free(sim);
    free(sim);
    world3d_free_actors(actors, count);
    mech3d_free(&world);
    msim_dos_int = old_dos;
    combat_jet_refill_dos = old_jet_clock;
    puts("PASS: BIG1 gunship matches six DOS takeoff frames, including the two-key drive timing");
}

typedef struct { int count, sound, mirror; unsigned rate; } sound_sample;

static void record_rate_sound(void *user, int sound, const float pos[3], unsigned rate, int mirror)
{
    sound_sample *sample = user;
    assert(pos);
    sample->count++;
    sample->sound = sound;
    sample->mirror = mirror;
    sample->rate = rate;
}

static void dos_positional_sound_clock(void)
{
    const int old_dos = msim_dos_int;
    msim *sim = calloc(1, sizeof *sim);
    sound_sample sample = {0};
    assert(sim);
    msim_dos_int = 1;
    ai_dos_rng_seed(&sim->dos_rng, 93);
    sim->on_rate_sound = record_rate_sound;
    sim->shot_user = &sample;
    sim->sound_range_m = 100;
    sim->sound_listener_ok = 1;
    const float edge[3] = {10000, 0, 0};
    const float inside[3] = {9999, 0, 0};
    const float landing = -0x56276 / 65536.0f;
    const float hard = -0x10275e / 65536.0f;
    msim_landing_sound(sim, inside, landing);
    msim_landing_sound(sim, edge, hard);
    assert(sample.count == 0 && sim->dos_rng.index == 0);
    msim_landing_sound(sim, inside, hard);
    assert(sample.count == 1 && sample.sound == MERCS_SOUND_LANDING_SOFT);
    assert(sample.rate == sim->dos_rng.values[0] % 10 && sim->dos_rng.index == 1);
    msim_landing_sound(sim, inside, hard - 1.0f / 65536.0f);
    assert(sample.count == 2 && sample.sound == MERCS_SOUND_LANDING_HARD);
    assert(sample.rate == sim->dos_rng.values[1] % 10 && sim->dos_rng.index == 2);
    sim->player_unit.footstep_sound = MERCS_SOUND_FOOTSTEP_OTHER;
    dos_footstep(sim, -1);
    assert(sample.count == 3 && sample.sound == MERCS_SOUND_FOOTSTEP_OTHER && sample.mirror);
    assert(sample.rate == sim->dos_rng.values[2] % 10 && sim->dos_rng.index == 3);
    dos_footstep(sim, -1);
    assert(sample.count == 3 && sim->dos_rng.index == 3);
    sim->on_rate_sound = NULL;
    msim_landing_sound(sim, inside, hard);
    assert(sample.count == 3 && sim->dos_rng.index == 4);
    free(sim);
    msim_dos_int = old_dos;
    puts("PASS: DOS landing samples draw their rate after the original range and impact gates");
}

static void dos_weapon_sound_clock(void)
{
    /* Original SPA3 at tick 1831. The first laser's sample rate is
     * followed by SRM6 offset and sound, then SRM4 offset and sound. */
    const int old_dos = msim_dos_int;
    msim *sim = calloc(1, sizeof *sim);
    world_actor actor = {0};
    combat_unit unit = {0};
    msim_shot shot = {0};
    const float from[3] = {-10000, 0, 0}, target[3] = {0, 0, 0};
    assert(sim);
    msim_dos_int = 1;
    actor.mech.origin[0] = -10000;
    sim->actors = &actor;
    sim->units = &unit;
    sim->sound_range_m = 101;
    ai_dos_rng_seed(&sim->dos_rng, 93);
    sim->dos_rng.index = 7;
    weapon_shot_event(sim, 56, 0, 1, from);
    assert(sim->shot_sound_variant == 3 && sim->dos_rng.index == 8);
    for (int w = 39; w <= 40; ++w) {
        dos_projectile_launch(sim, &shot, 3, 70, from, target);
        weapon_shot_event(sim, w, 0, 1, from);
        assert(sim->shot_sound_variant == (w == 39 ? 6 : 5));
    }
    assert(sim->dos_rng.index == 12);
    weapon_shot_event(sim, 40, 0, 0, from);
    assert(sim->shot_sound_variant == -1 && sim->dos_rng.index == 12);
    sim->sound_range_m = 100;
    weapon_shot_event(sim, 56, 0, 1, from);
    assert(sim->shot_sound_variant == -1 && sim->dos_rng.index == 12);
    sim->player_cockpit = 1;
    weapon_shot_event(sim, 56, -1, 1, from);
    assert(sim->shot_sound_variant == 1 && sim->dos_rng.index == 13);
    /* The earlier 0x39452 draw runs on all accepted mount triggers,
     * including lasers and unguided SRMs, even with the player targeted. */
    actor.ai_level = 1;
    unit.weapon_count = 3;
    unit.ai_group_mask = 7;
    unit.ai_trigger = 1;
    unit.weapons[0] = (combat_weapon){.weapon = 56, .state = CW_READY};
    unit.weapons[1] = (combat_weapon){.weapon = 39, .state = CW_READY};
    unit.weapons[2] = (combat_weapon){.weapon = 40, .state = CW_READY};
    dos_triggered_weapons(sim, 0, combat_ai_trigger(&unit));
    assert(sim->dos_rng.index == 16 && sim->shot_count == 0);
    dos_triggered_weapons(sim, 0, combat_ai_trigger(&unit));
    assert(sim->dos_rng.index == 16);
    msim_dos_int = old_dos;
    free(sim);
}

static void dos_target_range(void)
{
    const int old_dos = msim_dos_int;
    /* First cached horizontal ranges for the three original SPA3 pilots. */
    static const int samples[][3] = {{10000, 0, 10000}, {24200, 12500, 27237}, {26600, -16900, 31514}};
    msim_dos_int = 1;
    for (size_t i = 0; i < sizeof samples / sizeof samples[0]; i++) {
        ai_view view = {.enemy_x = (float)samples[i][0], .enemy_z = (float)samples[i][1]};
        ai_enemy_geometry(&view);
        assert(view.enemy_dist == (float)samples[i][2]);
        view.enemy_x = -view.enemy_x;
        view.enemy_z = -view.enemy_z;
        ai_enemy_geometry(&view);
        assert(view.enemy_dist == (float)samples[i][2]);
    }
    msim_dos_int = old_dos;
    puts("PASS: SPA3 original fixed-point horizontal weapon range");
}

static void dos_initial_ground_cache(prj_archive *archive)
{
    const int old_dos = msim_dos_int;
    world_actor *actors = NULL;
    mech3d world = {0};
    msim *sim = calloc(1, sizeof *sim);
    int count;
    assert(sim && world3d_actors(archive, "SOL1SCN1", &actors, &count) == 0);
    msim_dos_int = 1;
    assert(msim_init(sim, archive, "SOL1SCN1", actors, count) == 0 &&
           world3d_mission(archive, "SOL1SCN1", 1, &world) > 0);
    msim_set_world(sim, &world);
    assert(count == 3);
    for (int i = 0; i < count; i++)
        assert(sim->units[i].y > sim->units[i].ground);
    sim->player_vertical = 1;
    /* Replay the 201-tick first DOS frame, including its load time.
     * Its four landings each preceded the player's two startup draws. */
    msim_step(sim, 1105);
    assert(sim->dos_rng.index == 6);
    assert(sim->player_startup_sound_variant == sim->dos_rng.values[5] % 10);
    for (int i = 0; i < count; i++)
        assert(sim->units[i].y == sim->units[i].ground && sim->units[i].landed_vy < -5.384f);
    msim_free(sim);
    free(sim);
    world3d_free_actors(actors, count);
    mech3d_free(&world);
    msim_dos_int = old_dos;
    puts("PASS: SOL1 original first frame lands all four units before reactor startup");
}

static void dos_airborne_ground_sample(prj_archive *archive)
{
    /* GRA1's western tank descends past the hillside at tick 687.
     * DOS 0x3171c sees the terrain from its new height, then the tank
     * reaches the ground and plays its landing sound on tick 756. */
    static const int ticks[] = {399, 482, 547, 615, 687, 756};
    static const int height[] = {5718, 4527, 3438, 2151, 624, 310};
    const int old_dos = msim_dos_int, old_ai = ai_dos_int, old_jets = combat_jet_refill_dos;
    world_actor *actors = NULL;
    mech3d world = {0};
    msim *sim = calloc(1, sizeof *sim);
    int count, tank = -1;

    msim_dos_int = ai_dos_int = combat_jet_refill_dos = 1;
    assert(sim && world3d_actors(archive, "GRA1SCN1", &actors, &count) == 0);
    assert(msim_init(sim, archive, "GRA1SCN1", actors, count) == 0 &&
           world3d_mission(archive, "GRA1SCN1", 1, &world) > 0);
    msim_set_world(sim, &world);
    assert(msim_ground(sim, -46388, -26935, 2205) == 1701);
    assert(msim_ground(sim, 92208, -18041, 2905) == 2273);
    assert(msim_ground(sim, 78591, -7292, 2838) == 2223);
    assert(msim_ground(sim, 76788, -11113, 1450) == 301);
    {
        /* Original 0x31338: the hillside clips the Assassin's segment.
         * The clipped direction controls the response, including its y component. */
        const float x0 = 78673, y0 = 2815 - 522, z0 = -7149, height = 522, radius = 510;
        float x = x0 + 173, z = z0 + 173, dy = 0.0f;
        float speed = 177152.0f * 182.0f / 65536.0f, across = speed, vy = 0.0f;
        assert(!msim_can_move(sim, x0, z0, x, z, y0, dy, height, radius));
        msim_world_impact3(sim, -2, x0, z0, &x, &z, y0, &dy, height, radius, 0.0f, &speed, &across, &vy);
        assert(x == 78405 && y0 + height + dy == 2892 && z == -7370);
        assert(lrintf(across * 65536.0f / 182.0f) == 44526);
        assert(lrintf(vy * 65536.0f) == -39115);
        assert(lrintf(speed * 65536.0f / 182.0f) == 21102);
        /* An armed unit in the hillside rebound's path refuses the retry.
         * The same unit is outside the original endpoint's combined radius. */
        const int unit = 0;
        const int32_t old_x = actors[unit].mech.origin[0], old_z = actors[unit].mech.origin[2];
        const float old_y = sim->units[unit].y, old_radius = sim->radius[unit], old_player_radius = sim->player_radius;
        const int old_armed = sim->armed[unit];
        const float old_attempt_z = sim->units[unit].dos_attempted[2];
        actors[unit].mech.origin[0] = 78406;
        actors[unit].mech.origin[2] = -7370;
        sim->units[unit].y = 2892 - sim->centre_h[unit];
        sim->radius[unit] = 30;
        sim->armed[unit] = 1;
        sim->units[unit].dos_attempted[2] = 3.0f;
        x = x0 + 173; z = z0 + 173; dy = vy = 0.0f;
        speed = across = 177152.0f * 182.0f / 65536.0f;
        const float start[3] = {x0, y0 + height, z0}, end[3] = {x, y0 + height, z};
        float normal[3], center[3], old_velocity[3], combined;
        sim->player_radius = radius;
        assert(msim_unit_contact(sim, -1, start, end, normal, center, &combined, old_velocity) == -2);
        assert(msim_world_impact3(sim, -1, x0, z0, &x, &z, y0, &dy, height, radius, 0.0f, &speed, &across, &vy) & 1);
        assert(x == x0 && z == z0 && dy == 0 && sim->player_contact == unit + 2);
        assert(lrintf(across * 65536.0f / 182.0f) == 2 * 44526);
        assert(lrintf(vy * 65536.0f) == -2 * 39115);
        assert(lrintf(speed * 65536.0f / 182.0f) == 2 * 21102);
        assert(sim->player_unit.dos_attempted[2] == 3.0f);
        actors[unit].mech.origin[0] = old_x;
        actors[unit].mech.origin[2] = old_z;
        sim->units[unit].y = old_y;
        sim->radius[unit] = old_radius;
        sim->armed[unit] = old_armed;
        sim->units[unit].dos_attempted[2] = old_attempt_z;
        sim->player_unit.dos_attempted[2] = 0.0f;
        sim->player_contact = 0;
        sim->player_radius = old_player_radius;
    }

    ai_dos_rng_seed(&sim->dos_rng, 116);
    sim->player_vertical = 1;
    for (int i = 0; i < count; i++)
        if (actors[i].unit_class == 4 && actors[i].mech.origin[0] == -55500 &&
            actors[i].mech.origin[2] == 26400) tank = i;
    assert(tank >= 0);

    for (size_t i = 0; i < sizeof ticks / sizeof ticks[0]; i++) {
        msim_step(sim, (ticks[i] * 1000 + 181) / 182 - sim->now);
        assert(sim->units[tank].y + sim->centre_h[tank] == height[i]);
        if (ticks[i] == 687)
            assert(sim->units[tank].ground == 0 && !sim->units[tank].dos_grounded);
    }
    assert(sim->units[tank].y == 0 && sim->units[tank].dos_grounded);
    assert(sim->units[tank].landed_vy < -20.0f);

    msim_free(sim);
    free(sim);
    world3d_free_actors(actors, count);
    mech3d_free(&world);
    msim_dos_int = old_dos; ai_dos_int = old_ai; combat_jet_refill_dos = old_jets;
    puts("PASS: GRA1 samples ground at the falling tank's new height and lands on the original callback");
}

typedef struct {
    msim *sim;
    int helicopter, observed;
    float point[3];
} debris_path_capture;

static void capture_debris_path(void *user, int kind, const float origin[3], const float delta[3])
{
    debris_path_capture *capture = user;
    (void)origin;
    (void)delta;
    if (kind == MERCS_PARTICLE_DEBRIS)
        capture->observed = msim_thing_point(capture->sim, capture->helicopter, capture->point);
}

static void dos_escort_path_phase(prj_archive *archive)
{
    const int old_dos = msim_dos_int, old_ai = ai_dos_int;
    const int old_hips = mech3d_dos_hips;
    world_actor *actors = NULL;
    mech3d world = {0};
    msim *sim = calloc(1, sizeof *sim);
    int count, turret = -1, helicopter = -1, verified = 0;
    msim_dos_int = ai_dos_int = mech3d_dos_hips = 1;
    assert(sim && world3d_actors(archive, "BET4SCN1", &actors, &count) == 0 &&
           msim_init(sim, archive, "BET4SCN1", actors, count) == 0 &&
           world3d_mission(archive, "BET4SCN1", 1, &world) > 0);
    msim_set_world(sim, &world);
    for (int i = 0; i < count; ++i)
        if (actors[i].unit_class == 3 && actors[i].mech.origin[0] == 21600) turret = i;
    for (int b = 0; b < sim->bld_count; ++b) {
        int part = sim->bld[b].intact;
        if (part >= 0 && world.parts[part].moving && !strcmp(world.parts[part].rec, "BET4ARE2")) helicopter = b;
    }
    assert(turret >= 0 && helicopter >= 0);
    /* The original's first 224-tick callback plays six soft landings on
     * level ground before the player's two reactor startup draws. */
    sim->player_vertical = 1;
    ai_dos_rng_seed(&sim->dos_rng, 88);
    msim_step(sim, 1231);
    assert(sim->player_unit.dos_grounded && sim->player_unit.landed_vy < -5.384f);
    for (int i = 0; i < count; ++i) {
        if (actors[i].unit_class == 3) assert(sim->units[i].landed_vy == 0);
        else assert(sim->units[i].dos_grounded && sim->units[i].landed_vy < -5.384f);
    }
    assert(sim->dos_rng.index == 8);
    assert(sim->player_startup_sound_variant == sim->dos_rng.values[7] % 10);
    observed_sim = sim;
    observed_actor = turret;
    for (int frame = 0; frame < 30; ++frame) {
        float before[3], after[3];
        assert(msim_thing_point(sim, helicopter, before));
        step_calls = 0;
        msim_step(sim, 140);
        assert(msim_thing_point(sim, helicopter, after));
        if (step_calls == 1 && delivered.has_enemy && delivered.enemy_x == before[0] && before[2] != after[2]) {
            assert(delivered.enemy_z == before[2]);
            ++verified;
        }
    }
    assert(verified > 10);
    observed_sim = NULL;

    /* OmarDell captured the moving-box update after the debris callbacks. */
    debris_path_capture capture = {.sim = sim, .helicopter = helicopter};
    float previous[3], updated[3];
    assert(msim_thing_point(sim, helicopter, previous));
    spawn_debris(sim, 1, previous);
    sim->shot_user = &capture;
    sim->on_particle = capture_debris_path;
    msim_step(sim, 140);
    assert(capture.observed && capture.point[2] == previous[2]);
    assert(msim_thing_point(sim, helicopter, updated) && updated[2] != previous[2]);
    sim->on_particle = NULL;
    sim->shot_user = NULL;

    /* The first powered turret step in the captured run takes 25 ticks.
     * Both axes use the turret's 145-tick constant at 0x3a359/0x3a36f. */
    ai_mind *mind = &sim->minds[turret];
    sim->online_at[turret] = 0;
    sim->fx_delta_ticks = 25;
    mind->twist = mind->pitch = 0;
    mind->twist_demand = -11197440 / 65536.0f;
    mind->pitch_demand = 218880 / 65536.0f;
    actor_motion_step(sim, turret, 137, 0.137f, NULL);
    assert(lrintf(mind->twist * 65536.0f) == -1930593);
    assert(lrintf(mind->pitch * 65536.0f) == 37737);

    /* Original launch tick 20347 at 0x67520, before jitter and advance. */
    mech3d *model = &actors[turret].mech;
    model->twist = -10601274 / 65536.0f;
    mech3d_set_aim(model, 621611 / 65536.0f, 59194);
    mech3d_pose(model, NULL, 0);
    const int slot = mech3d_mount_slot(sim->units[turret].weapons[0].location);
    const float origin[3] = {21600, 0, 36500};
    float launch[3];
    assert(mech3d_mount_world(model, slot, origin, model->heading, launch) == 0);
    assert(launch[0] == 21460 && launch[1] == 348 && launch[2] == 36374);

    msim_free(sim);
    free(sim);
    world3d_free_actors(actors, count);
    mech3d_free(&world);
    msim_dos_int = old_dos;
    ai_dos_int = old_ai;
    mech3d_dos_hips = old_hips;
    puts("PASS: BET4 first support contact, SAM servo and muzzle, and previous-position path order match DOS");
}

static void dos_resting_unit_targeted(prj_archive *archive)
{
    const int old_dos = msim_dos_int, old_ai = ai_dos_int;
    world_actor *actors = NULL;
    msim *sim = calloc(1, sizeof *sim);
    int count, atlas = -1, opponent = -1;
    msim_dos_int = ai_dos_int = 1;
    assert(sim && world3d_actors(archive, "BIG1SCN1", &actors, &count) == 0 &&
           msim_init(sim, archive, "BIG1SCN1", actors, count) == 0);
    for (int i = 0; i < count; ++i) {
        if (!strcmp(actors[i].skel, "ATLAS")) atlas = i;
        if (!strcmp(actors[i].skel, "VINDICAT")) opponent = i;
        sim->seen_node[i] = -1;
    }
    assert(opponent >= 0 && atlas > opponent);

    /* Expose the target state without AIT sightings or mission orders. */
    memset(&sim->ai, 0, sizeof sim->ai);
    sim->ai.progs[AIP_DEFLT].state_count = 1;
    sim->ai.progs[AIP_DEFLT].states[0] = AI_TARGET;
    sim->logic.table_count = 0;
    ai_mind *defender = &sim->minds[atlas];
    defender->progs[0] = AIP_DEFLT;
    defender->state = AI_REST;
    defender->lock_bits = 0;
    sim->powered_down[atlas] = 1;
    ai_mind *attacker = &sim->minds[opponent];
    attacker->state = AI_TARGET;
    attacker->target = 1;
    attacker->tgt = atlas;
    attacker->man = attacker->prev_man = 0;
    attacker->dos_man_at = attacker->dos_fire_at = 10000;
    msim_step(sim, 33);
    assert(attacker->tgt == atlas);
    assert(sim->powered_down[atlas] && defender->state == AI_REST && sim->ai_focus[atlas] == -2);

    attacker->state = AI_ATTACK;
    sim->powered_down[opponent] = 0;
    sim->online_at[opponent] = 0;
    actors[opponent].mech.origin[0] = actors[atlas].mech.origin[0] + 20000;
    actors[opponent].mech.origin[2] = actors[atlas].mech.origin[2];
    defender->state = AI_GODIRECT;
    defender->node_tgt = 0x10001;
    defender->lock_bits = 1;
    msim_step(sim, 33);
    assert(defender->state == AI_GODIRECT && !defender->counter);

    defender->lock_bits = 0;
    attacker->man = 1;
    attacker->forced_man = -1;
    msim_step(sim, 33);
    assert(defender->state == AI_TARGET && defender->tgt == opponent && defender->counter == 1);
    assert(defender->prev_state == AI_GODIRECT && defender->saved_tgt == -2 && defender->saved_node_tgt == 0x10001);
    assert(attacker->flank_slot >= 0 && attacker->flank_owner == defender->incoming_flank_slots);
    assert(defender->incoming_flank_slots[attacker->flank_slot] == 1);
    sim->units[opponent].destroyed = 1;
    msim_step(sim, 33);
    assert(attacker->flank_slot == -1 && !attacker->flank_owner);
    assert(defender->state == AI_GODIRECT && !defender->counter &&
           defender->tgt == -2 && defender->node_tgt == 0x10001);

    msim_free(sim);
    free(sim);
    world3d_free_actors(actors, count);
    msim_dos_int = old_dos;
    ai_dos_int = old_ai;
    puts("PASS: DOS AI reacts to an active attacker and preserves the interrupted order");
}

static void dos_directional_jet_arithmetic(void)
{
    static const struct {
        int32_t velocity[2];
        int ticks, thrust, walk, direction;
        int32_t travel[2], end[2];
    } cases[] = {
        {{924864, -799005}, 72, 7760, 621, 3, {889, -462}, {694248, -41061}},
        {{10, -30}, 72, 7760, 621, 0, {0, -1}, {0, 0}},
        {{-143450104, 0}, 155, 7760, 621, 3, {920749, 1422}, {922059754, 1202800}},
        {{137884201, 220055554}, 218, 18411, 201, 3, {821408, 3122879}, {355985565, 1657568640}},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        int32_t velocity[2], travel[2];
        memcpy(velocity, cases[i].velocity, sizeof velocity);
        msim_dos_air_motion(0, cases[i].thrust, cases[i].walk, cases[i].direction, cases[i].ticks, velocity, travel);
        assert(!memcmp(travel, cases[i].travel, sizeof travel));
        assert(!memcmp(velocity, cases[i].end, sizeof velocity));
    }
    puts("PASS: DOS horizontal jet movement, including retained 32-bit wrap");
}

int main(int argc, char **argv)
{
    char error[256];
    prj_archive *archive;
    size_t i;
    if (argc != 3 && (argc != 4 || strcmp(argv[3], "--dos"))) {
        fprintf(stderr, "usage: %s MW2.PRJ game-data-root [--dos]\n", argv[0]);
        return 2;
    }
    archive = prj_open(argv[1], error, sizeof error);
    if (!archive) { fprintf(stderr, "%s\n", error); return 1; }
    dp_clear_roots(); dp_add_root(argv[2]);
    original_tra1_leg_turn();
    original_player_ground_control();
    original_mcc1_drive();
    dos_gait_clock();
    original_gra1_travel();
    original_gra1_aim_servos();
    original_mcc3_patrol_sweep();
    original_player_aim_servos();
    startup_deadlines();
    dos_combat_clock(archive);
    dos_startup_controller_order(archive);
    dos_positional_sound_clock();
    dos_weapon_sound_clock();
    if (argc == 4) {
        dos_initial_ground_cache(archive);
        dos_airborne_ground_sample(archive);
        dos_turret_startup(archive);
        dos_patrol_first_drive(archive);
        dos_gunship_first_drive(archive);
        dos_escort_path_phase(archive);
        dos_resting_unit_targeted(archive);
    }
    dos_target_range();
    gra1_fire_profile(archive);
    dos_landing_brake();
    dos_directional_jet_arithmetic();
    dos_avoidance_cadence();
    for (i = 0; i < sizeof mercs_ai_transport_fixtures / sizeof mercs_ai_transport_fixtures[0]; i++)
        run_fixture(archive, &mercs_ai_transport_fixtures[i]);
    replay_tra1_instructor(archive);
    dos_ai_startup_contact(archive);
    prj_close(archive); dp_clear_roots();
    printf("PASS: %zu native GPS -> actor -> msim -> AI fixtures across 2 authored scenes; 8 missile-view captures\n", i);
    return 0;
}

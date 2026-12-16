/* ai.c - see ai.h. */
#include "ai.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static const char *NAMES[9] = {"DEFLT", "FDEFEND", "FDESTROY", "FLEAVE", "FRECON", "LDEFEND", "LDESTROY", "LLEAVE", "LRECON"};

const char *ai_state_name(int s)
{
    static const char *n[13] = {"idle", "avoid", "target", "attack", "flee", "follow", "recon", "patrol", "godirect", "?", "rest", "shutdown", "dead"};
    return (s >= 0 && s < 13) ? n[s] : "?";
}

int ai_load(ai_library *lib, prj_archive *a)
{
    int p, i, r;
    memset(lib, 0, sizeof *lib);
    for (p = 0; p < 9; p++) {
        prj_record rec;
        ai_program *g = &lib->progs[p];
        size_t o;
        snprintf(g->name, sizeof g->name, "%s", NAMES[p]);
        if (prj_read_named(a, "AIT", NAMES[p], &rec) != PRJ_OK) continue;
        if (rec.size >= 2) {
            const uint8_t *d = rec.data;
            int n = d[0] | (d[1] << 8), first = 0;
            if (n > 16) n = 16;
            g->state_count = n;
            for (i = 0; i < n && 2 + (size_t)i * 4 + 4 <= rec.size; i++) {
                g->states[i] = (int16_t)(d[2 + i * 4] | (d[3 + i * 4] << 8));
                g->rule_count[i] = (int16_t)(d[4 + i * 4] | (d[5 + i * 4] << 8));
                g->first_rule[i] = (int16_t)first;
                first += g->rule_count[i] > 0 ? g->rule_count[i] : 0;
            }
            o = 2 + (size_t)n * 4;
            for (r = 0; r < first && r < 48 && o + 12 <= rec.size; r++, o += 12) {
                ai_rule *u = &g->rules[r];
                u->cond = (uint16_t)(d[o] | (d[o + 1] << 8));
                u->cond_ref = (uint16_t)(d[o + 2] | (d[o + 3] << 8));
                u->range = (int16_t)(d[o + 4] | (d[o + 5] << 8));
                u->action = d[o + 6];
                u->next_state = d[o + 7];
                u->b8 = d[o + 8];
                u->ref = (uint16_t)(d[o + 9] | (d[o + 10] << 8));
            }
            g->total_rules = r;
        }
        prj_record_free(&rec);
        lib->count++;
    }
    return lib->count == 9 ? 0 : -1;
}

/* DOS 0x5c6e0 seeds a mission table with Watcom rand(). The consumer
 * at 0x5c764 walks the 127 entries in order and returns the remainder. */
static unsigned dos_watcom_rand(uint32_t *seed)
{
    *seed = *seed * 1103515245u + 12345u;
    return (*seed >> 16) & 0x7fffu;
}

void ai_dos_rng_seed(ai_dos_rng *rng, uint32_t seed)
{
    for (unsigned i = 0; i < 127; ++i)
        rng->values[i] = (uint16_t)dos_watcom_rand(&seed);
    /* 0x5c702 uses the next 30 Watcom draws for each signed entry. */
    const double base = sqrt(90.0);
    const double scale = 2.0 * base / (32767.0 * 30.0);
    for (unsigned i = 0; i < 127; ++i) {
        unsigned sum = 0;
        for (unsigned draw = 0; draw < 30; ++draw) sum += dos_watcom_rand(&seed);
        rng->gaussian[i] = (int16_t)((sum * scale - base) * 1024.0);
    }
    rng->index = 0;
    rng->gaussian_index = 0;
    rng->seeded = 1;
}

unsigned ai_dos_rng_roll(ai_dos_rng *rng, unsigned bound)
{
    if (!bound) return 0;
    unsigned raw = rng->values[rng->index++];
    if (rng->index == 127) rng->index = 0;
    return raw % bound;
}

int32_t ai_dos_rng_gaussian(ai_dos_rng *rng)
{
    /* DOS 0x5c798 uses a separate cursor for this table. */
    int32_t signed_roll = rng->gaussian[rng->gaussian_index++];
    if (rng->gaussian_index == 127) rng->gaussian_index = 0;
    return signed_roll;
}

static unsigned ai_rand(ai_mind *m, unsigned n)
{
    if (m->dos_rng) return ai_dos_rng_roll(m->dos_rng, n);
    m->rng = m->rng * 1103515245u + 12345u;
    return n ? ((m->rng >> 16) & 0x7FFF) % n : 0;
}

int ai_mercs_gps5_threshold(uint16_t raw_attribute, int previous_threshold)
{
    switch (raw_attribute & 0xffu) {
    case 0: case 1: return 33;
    case 2: return 100;
    default: return previous_threshold;
    }
}

void ai_post(ai_mind *m, int cond) { if (m->event_cond == 0) m->event_cond = cond; }

void ai_init(ai_mind *m, int order_prog)
{
    memset(m, 0, sizeof *m);
    m->rng = 0x1234567u ^ (unsigned)order_prog;
    m->weave = 1;
    m->state = AI_IDLE;
    m->progs[0] = AIP_DEFLT;
    m->progs[1] = order_prog;
    m->progs[2] = -1;
    m->sweep_dir = 1;
    m->man = m->prev_man = m->forced_man = -1;
    m->flank_slot = -1;
    m->tgt = m->saved_tgt = m->event_who = m->post_who = -2;
}

int ai_dos_int = 0;

/* 3Dfx 0x10013600: fmod(err, 360); > 45 -> 819.2, < -45 -> -819.2, else err x 18.2044 (0x102472a4). DOS 0x229e0 works on
 * the 16.16 error in WHOLE degrees: d = (err >> 16) % 360 (sar: floored), > 45 / < -45 the same caps, else
 * ((d << 16) / 45) x 0x3333333 >> 16 rounded (shrd + adc) - an error in [0, 1) degree steers nothing and one in [-1, 0)
 * a full degree's worth, so the DOS autopilot settles 0-1 degree right of the nav's bearing and walks a line beside the
 * 3Dfx one (DOSBox TNJ4 Alpha -> Beta: ~7 m west of the straight line from 470 m in; the 3D look's float steering ~1 m) */
float ai_nav_turn(float err)
{
    if (ai_dos_int) {
        int d = (int)floorf(err), q;
        long long p;
        if (d > 0x2d) return 819.2f;
        if (d < -0x2d) return -819.2f;
        q = (d * 65536) / 0x2d;
        p = (long long)q * 0x3333333;
        return (float)((int)(p >> 16) + (int)((p >> 15) & 1)) / 65536.0f;
    }
    if (err > 45.0f) return 819.2f;
    if (err < -45.0f) return -819.2f;
    return err * 18.2044f;
}

static float wrap180(float a)
{
    while (a > 180.0f) a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    return a;
}

/* the rule's reference (engine 0x10011d20 resolves cond_ref with 0x10013400; the condition iterates it with
 * 0x10013a50): 0x40 the current target (+0x14e), 0x2a the assigned goal (+0x14c), 0x2101 the assigned nav (+0x16a),
 * 0x2201 my leader, 0x4201 the enemies. Gives the distance and the reference's radius (0x10013450: a nav point's
 * radius, objects 100 m). Returns 0 when the reference is none / excluded (0x10013c40). */
static int ref_get(const ai_mind *m, const ai_view *v, int ref, float *d, float *radius, int *is_enemy)
{
    *radius = 10000.0f;
    *is_enemy = 0;
    switch (ref) {
    case 0x2a:
        if (!v->has_goal) return 0;
        *d = v->goal_dist; *radius = v->goal_radius > 100.0f ? v->goal_radius : 10000.0f;
        return 1;
    case 0x2101:
        if (!v->navref_ok) return 0;
        *d = v->navref_dist; *radius = v->navref_radius > 100.0f ? v->navref_radius : 10000.0f;
        return 1;
    case 0x2201:
        if (!v->leader_ok) return 0;
        *d = v->leader_dist;
        return 1;
    case 0x40:
        if (m->to_navref) return ref_get(m, v, 0x2101, d, radius, is_enemy);
        if (!m->target && (m->state == AI_GODIRECT || m->state == AI_RECON))
            return ref_get(m, v, 0x2a, d, radius, is_enemy);   /* the order's nav is the "target" there */
        if (!v->has_enemy) return 0;                            /* else the enemy engaged */
        *d = v->enemy_dist; *is_enemy = 1;
        return 1;
    default:
        if (!v->has_enemy) return 0;
        *d = v->enemy_dist; *is_enemy = 1;
        return 1;
    }
}

/* conditions (engine table 0x1024bc70): non-zero = true / a target. Ranges (GPS ranges at +0x15e/+0x162/+0x166,
 * x 100 at load, 250 m when 0): */
static int condition(const ai_mind *m, const ai_rule *r, const ai_view *v)
{
    float d = 0, rad = 10000.0f, R;
    int en = 0, ok = 1;
    if (r->cond >= 1 && r->cond <= 3) ok = ref_get(m, v, r->cond_ref, &d, &rad, &en);
    switch (r->cond) {
    case 1:   /* nearest within R (0x10012b40): -3 unlimited, else metres (a negative code never passes) */
        R = r->range == -3 ? 1e12f : (float)r->range * 100.0f;
        return ok && ((en && v->provoked) || d < R);
    case 2:   /* farthest beyond R (0x10012bf0): -4 / -2 stored ranges, 0 the reference's radius, -3 = 0 */
        R = r->range == -4 ? v->range_c : r->range == -2 ? v->range_b : r->range == 0 ? rad : r->range == -3 ? 0.0f : (float)r->range * 100.0f;
        return ok && d > R;
    case 3:   /* within (0x10012a80): range 0 = the reference's radius, else as condition 1 */
        R = r->range == 0 ? rad : r->range == -3 ? 1e12f : (float)r->range * 100.0f;
        return ok && ((en && v->provoked) || d < R);
    case 4: return m->target;                                                              /* keep current target */
    case 5: return 0;                                                                      /* event only */
    case 6: return m->target && !v->has_enemy;                                             /* target destroyed (flag 4, 0x10013c40) */
    case 7:   /* 0x10012fd0: none while commanded (+0x152 & 3); -2 / -1 stored ranges, 0 the radius; the pick
               * (0x10012de0, msim.c) counts only if the nearest enemy is in range (0x10012b40) */
        if (v->commanded || m->fled) return 0;
        R = r->range == -2 ? v->range_b : r->range == -1 ? v->range_a : r->range == 0 ? 10000.0f : r->range == -3 ? 1e12f : (float)r->range * 100.0f;
        return v->c7_ok && (v->provoked || v->c7_nearest < R);
    default: return 0;
    }
}

static void ai_resume_order(ai_mind *m)
{
    m->counter = 0;
    m->entered = 1;
    m->entered_from = m->state;
    m->state = m->prev_state;
    m->tgt = m->saved_tgt;
    m->node_tgt = m->saved_node_tgt;
    m->target = m->state == AI_TARGET || m->state == AI_ATTACK;
}

/* actions (engine table 0x1024bc90): non-zero = commit */
static int action(ai_mind *m, const ai_rule *r)
{
    switch (r->action) {
    case 0: return 1;
    case 1: m->counter = 0; return 1;
    case 2: m->prev_state = m->state; m->saved_tgt = m->tgt; m->saved_node_tgt = m->node_tgt; m->counter = 1; return 1;   /* push (state, target); depth 1 */
    case 3:   /* 0x10013320: pop - with nothing pushed the rule commits; else back to the pushed state, no commit */
        if (m->counter == 0) return 1;
        ai_resume_order(m);   /* DOS 0x2c17c restores the saved state and target. */
        m->rule_fired = 1;
        return 0;
    case 4: m->post_cond = r->cond; return 0;   /* 0x100141e0: post (cond, +0xdc) to the leader - itself if it leads; no state change */
    default: return 0;
    }
}

/* engine table 0x1024cdf0 (mechs): rows (manoeuvre, n, next options) */
static const short MAN_TABLE[12][9] = {
    {0, 6, 0, 1, 2, 3, 4, 4, 0}, {1, 5, 0, 1, 2, 3, 4, 0, 0}, {2, 3, 7, 8, 4, 0, 0, 0, 0}, {3, 2, 7, 8, 0, 0, 0, 0, 0},
    {4, 3, 5, 5, 8, 0, 0, 0, 0}, {5, 2, 7, 8, 0, 0, 0, 0, 0}, {6, 1, 6, 0, 0, 0, 0, 0, 0}, {7, 3, 0, 1, 8, 0, 0, 0, 0},
    {8, 5, 0, 1, 2, 3, 4, 0, 0}, {9, 3, 0, 8, 7, 0, 0, 0, 0}, {10, 3, 7, 7, 4, 0, 0, 0, 0}, {11, 2, 3, 1, 0, 0, 0, 0, 0}};

/* DOS 0x37782: class 2/8 use the same four-row aircraft descriptor.
 * Classes 3 through 7 use the single standoff row. */
static const short DOS_AIR_MANOEUVRES[][9] = {
    {2, 2, 7, 13}, {3, 2, 7, 13}, {7, 3, 13, 2, 3}, {13, 3, 13, 2, 3}
};
static const short DOS_STANDOFF_MANOEUVRES[][9] = {{0, 1, 0}};

static int aircraft_class(const ai_view *v) { return v->unit_class == 2 || v->unit_class == 8; }

/* DOS 0x37fc0 projects signed divisors through the reference unit's
 * local frame. For manoeuvres 7 and 13 the reference is the pilot itself. */
static void dos_pass_waypoint(ai_mind *m, const ai_view *v, int slot, int distance)
{
    static const signed char divisor[16][2] = {
        {0,1}, {2,1}, {1,1}, {1,2}, {1,0}, {1,-2}, {1,-1}, {2,-1},
        {0,-1}, {-2,-1}, {-1,-1}, {-1,-2}, {-1,0}, {-1,2}, {-1,1}, {-2,1}
    };
    float x = divisor[slot][0] ? (float)(distance / divisor[slot][0]) : 0.0f;
    float z = divisor[slot][1] ? (float)(distance / divisor[slot][1]) : 0.0f;
    float heading = v->heading * 3.14159265f / 180.0f;
    m->flank_x = v->self_x + x * cosf(heading) + z * sinf(heading);
    m->flank_z = v->self_z - x * sinf(heading) + z * cosf(heading);
}

/* 0x10020a30(n): jets with fuel and heat below n */
static int jets_ok(const ai_view *v, float n) { return v->can_jump && v->heat < n; }

/* the manoeuvre chooser (engine 0x1001f030). Returns -2 for "flee" (forced -2). */
static int choose_manoeuvre(ai_mind *m, const ai_view *v)
{
    int tries, level_lt4 = v->pilot_level < 4;   /* +0x19e bit 2 (0x1001ee30) */
    int mech_reactions = !ai_dos_int || v->unit_class == 1 || !v->unit_class;
    const short (*table)[9] = MAN_TABLE;
    int rows = 12;
    unsigned initial = ai_dos_int && v->unit_class == 1 ? 5u : 6u;
    if (ai_dos_int && aircraft_class(v)) {
        table = DOS_AIR_MANOEUVRES;
        rows = 4;
        initial = 2;
    } else if (ai_dos_int && v->unit_class >= 3 && v->unit_class <= 7) {
        table = DOS_STANDOFF_MANOEUVRES;
        rows = 1;
        initial = 1;
    }
    if (m->forced_man != -1) { int f = m->forced_man; m->forced_man = -1; return f; }
    if (mech_reactions && v->contact) return 10;                                  /* DOS 0x3773a */
    /* jump pre-check: heat < 20, level < 4, the target above (0x10020090: > 8 m), reachable (0x100207b0) */
    if (mech_reactions && jets_ok(v, 20.0f) && level_lt4 && v->enemy_height > v->height + 800.0f) {
        if (m->prev_man == 0) return 9;
        return ai_rand(m, 2) != 0 ? 8 : 0;
    }
    for (tries = 0; tries < 64; tries++) {
        int pick;
        if (m->prev_man < 0) {
            /* DOS 0x37957 uses 12 rows minus 7 excluded from the initial
             * draw for the mech table. Windows starts from the first six. */
            pick = table[ai_rand(m, initial)][0];
        }
        else {
            int row = -1, r;
            for (r = 0; r < rows; r++) if (table[r][0] == m->prev_man) row = r;
            if (row < 0) row = 0;
            pick = table[row][2 + ai_rand(m, (unsigned)table[row][1])];
        }
        if (m->prev_man == 4 && m->queue5) { m->queue5 = 0; return 5; }          /* +0x184 == 1: 4 then 5 */
        if (pick == 4) {
            if (!jets_ok(v, 20.0f) || !level_lt4) continue;                       /* re-roll the same row */
            if (v->twist_limit < 360.0f && fabsf(wrap180(v->enemy_bearing - v->heading)) > v->twist_limit) pick = 0;
        }
        if (pick == 3 && v->twist_limit > 0 && v->twist_limit < 10.0f) pick = 2;  /* engine override */
        if ((pick == 5 || pick == 9) && !v->can_jump) pick = 0;                   /* port: no jets / fuel */
        return pick;
    }
    return 0;
}

void ai_release_flank(ai_mind *m)
{
    if (m->flank_owner) m->flank_owner[m->flank_slot]--;
    m->flank_owner = NULL;
    m->flank_slot = -1;
    m->flank_face = 0;
}

static void start_manoeuvre(ai_mind *m, const ai_view *v, int man)
{
    const unsigned hz = ai_dos_int ? 182u : 181u;
    unsigned duration = 50u * hz;
    m->man = man;
    m->man_ticks = 0;
    m->man_phase = 0;
    m->last_dist = 0;                                                           /* +0x19a = 0 */
    m->turn_jet = 0;   /* manoeuvre change resets the jets (0x1001f500 -> 0x100201b0) */
    m->reverse = 0;
    m->jet_side = 0;
    m->jet_back = 0;
    m->dos_man_aux_at = 0;
    switch (man) {
    case 0: duration = (ai_rand(m, 5) + 8u) * hz; break;
    case 1: duration = 20u * hz; m->flank_face = 0; break;
    case 3: m->weave = ai_rand(m, 2) ? 1.0f : -1.0f; m->weave_ticks = 0; break;
    case 4: duration = 5u * hz; m->throttle = 0; m->turn = 0; m->jump_from = v->height; break;
    case 5: m->last_dist = v->enemy_dist; break;                                /* 0x1001f290 case 5 -> 0x100208f0: +0x19a = distance */
    case 9: m->turn = 0; break;                                                 /* input +0xc = 0 */
    case 7: {   /* 0x1001f290 case 7 -> 0x1001f630: a point 100 m from the target in a 16-way slot round its facing:
                 * 3 or 15 (rand(2) == 0) when 40 m or more away, 4 or 12 (rand(2) == 0) when closer */
        int slot = v->enemy_dist >= 4000.0f ? (ai_rand(m, 2) == 0 ? 15 : 3) : (ai_rand(m, 2) == 0 ? 12 : 4);
        if (ai_dos_int) dos_pass_waypoint(m, v, slot, 10000);
        else {
            float a = (v->enemy_heading + (float)slot * 22.5f) * 3.14159265f / 180.0f;
            m->flank_x = v->enemy_x + sinf(a) * 10000.0f;
            m->flank_z = v->enemy_z + cosf(a) * 10000.0f;
        }
        break;
    }
    case 8: m->reverse = 1; duration = (ai_rand(m, 11) + 10u) * hz; break;
    case 10: m->reverse = 1; duration = ((m->prev_man == 10 && v->contact) ? 4u : 8u) * hz; break;
    case 11: duration = 2u * hz; m->turn = 0; m->jet_side = -1; break;          /* input +0x1e = 1 always: the LEFT
                                                                                     * jet (0x10019310 tests +0x1e first;
                                                                                     * the AI display 0x10012150 shows '<') */
    case 12: duration = 100u * hz; break;
    case 13: duration = 100u * hz; m->air_pass_slot = (int)ai_rand(m, 16); break;
    default: break;
    }
    m->man_limit = (float)duration;
    /* DOS 0x37b47 stores an absolute expiry before the first movement callback. */
    if (ai_dos_int) {
        m->dos_man_at = v->now_tick + (int32_t)duration;
        if (man == 4 || man == 11) m->jet = 1;
    }
}

/* closing speed (0x100208f0): (previous distance - distance) / ticks, cm/tick; +0x19a = 0 at a start */
static float closing(ai_mind *m, float d, float ticks)
{
    float c = ticks > 0 ? (m->last_dist - d) / ticks : 0;
    m->last_dist = d;
    return c;
}

/* one attack manoeuvre step (engine 0x1001ea40 / 0x1001f950...): sets the throttle range R
 * (R < 0 = full throttle) and switches manoeuvres when one finishes */
static int attack_manoeuvre(ai_mind *m, const ai_view *v, float ticks, float *R, float *dist)
{
    int done = 0, jumping, was_jet = m->jet;
    float d = v->enemy_dist;
    m->jet = 0;
    m->jet_forward = 0;
    m->jet_back = 0;
    if (m->man < 0) {
        int c = choose_manoeuvre(m, v);
        if (c == -2) {   /* forced -2 (0x1001f030): flee the target, +0x152 = 1 (no further targeting) */
            m->fled = 1; m->state = AI_FLEE; m->target = 0; m->man = -1;
            *R = 1e9f;
            return 0;
        }
        start_manoeuvre(m, v, c);
        if (ai_dos_int) return 1;   /* DOS 0x375ac returns after selecting and starting it. */
    }
    if (ai_dos_int) ticks = (float)v->delta_ticks;
    else m->man_ticks += ticks;
    switch (m->man) {
    case 0:
        *R = ai_dos_int && v->dos_standoff_cm > 0 ? v->dos_standoff_cm : 15000.0f;
        if (d < fminf(*R, 4500.0f)) m->forced_man = 10;
        break;
    case 1: {   /* flank (0x1001f9d0): move to the slot point, re-pick every 543 ticks */
        if (!ai_dos_int) m->flank_retarget -= ticks;
        if (m->flank_slot < 0 || (ai_dos_int ? v->now_tick >= m->dos_man_aux_at : m->flank_retarget <= 0)) {
            /* 0x1001ea8e: every 0x21f ticks the slot's point is placed again round the target as it stands now
             * (0x1001f630 -> 0x1001f6b0); the slot itself is chosen once, when the manoeuvre starts (+0x184 = -1 ->
             * 0x10020d00), and kept */
            if (m->flank_slot < 0) {
                float rel = wrap180(atan2f(v->self_x - v->enemy_x, v->self_z - v->enemy_z) * 180.0f / 3.14159265f - v->enemy_heading);
                int sector = ai_dos_int ? (int)((rel < 0 ? rel + 360.0f : rel) / 45.0f + 0.5f) % 8
                                        : ((int)lrintf(rel / 45.0f) + 8) % 8;
                int slot, k2;
                if (sector == 0) {                         /* in front: a side at random, the other if taken */
                    slot = ai_rand(m, 2) ? 2 : 6;
                    /* DOS 0x3977b checks the attacker's own incoming slot here. */
                    const int *occupied = ai_dos_int ? m->incoming_flank_slots : v->flank_slots;
                    if (occupied && occupied[slot]) slot = slot == 2 ? 6 : 2;
                } else if (sector >= 2 && sector <= 4) {
                    slot = 4;
                    for (k2 = 2; k2 <= 4; k2++) if (!v->flank_slots || !v->flank_slots[k2]) { slot = k2; break; }
                } else if (sector >= 5 && sector <= 6) {
                    slot = 4;
                    for (k2 = 6; k2 >= 4; k2--) if (!v->flank_slots || !v->flank_slots[k2]) { slot = k2; break; }
                } else {
                    slot = sector == 1 ? 3 : 5;            /* 1 -> 3, 7 -> 5 */
                }
                m->flank_owner = v->flank_slots;
                if (m->flank_owner) m->flank_owner[slot]++;
                m->flank_slot = slot;
            }
            if (ai_dos_int) m->dos_man_aux_at = v->now_tick + 546;   /* 0x37212 */
            else m->flank_retarget = 543.0f;
            {   /* the 16-way table 0x1024cd70 at slot x 2: (x, z) = 15000 / (f_x, f_z) in the target's frame (0 -> 0):
                 * the eight directions on a square - the diagonals 212 m out, the sides 150 m */
                static const float FX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, FZ[8] = {1, 1, 0, -1, -1, -1, 0, 1};
                float a = v->enemy_heading * 3.14159265f / 180.0f, lx = 15000.0f * FX[m->flank_slot], lz = 15000.0f * FZ[m->flank_slot];
                m->flank_x = v->enemy_x + cosf(a) * lx + sinf(a) * lz;
                m->flank_z = v->enemy_z - sinf(a) * lx + cosf(a) * lz;
            }
        }
        {   /* 0x1001f9d0: +0x184 = 0 - steer for the slot (throttle 0x100134c0 with R 4000: none within 40 m); once the
             * throttle is none and the target is more than 5 deg (0x10247528, double) off the legs, +0x184 = 1: steer for
             * the TARGET, stepping round at 1/640 (0x1001f910) while more than 5 deg off, else standing - until the slot
             * is more than 45 m away (0x458ca000; a re-picked slot every 0x21f ticks) */
            float fx = m->flank_x - v->self_x, fz = m->flank_z - v->self_z, fd = sqrtf(fx * fx + fz * fz);
            if (m->flank_face && fd > 4500.0f) m->flank_face = 0;
            if (!m->flank_face && fd < 4000.0f && fabsf(wrap180(v->enemy_bearing - v->heading)) > 5.0f) m->flank_face = 1;
            if (m->flank_face) { *R = 1e9f; break; }   /* the caller steers for the target: no throttle, 10 % past 5 deg */
        }
        *R = 4000.0f;
        *dist = -1.0f;   /* tell the caller to steer to the flank point */
        break;
    }
    case 2: case 3: {
        *R = 5500.0f;
        if (ai_dos_int) {
            /* DOS 0x38360 divides the closing speed to whole cm/tick
             * before converting it to the Q16 radius multiplier. */
            const int32_t distance = (int32_t)d;
            int32_t speed = 0;
            if (v->delta_ticks > 0) {
                speed = ((int32_t)m->last_dist - distance) / v->delta_ticks;
                m->last_dist = d;
            }
            const int64_t scale = (int64_t)speed * 65536 * 65536 / 500000;
            done = (int64_t)distance * 65536 <= (scale > 65536 ? scale : 65536) * 8000;
        } else {
            const float scale = closing(m, d, ticks) * 0.12987013f;
            done = d <= fmaxf(1.0f, scale) * 8000.0f;
        }
        if (m->man == 3 && !ai_dos_int) {
            m->weave_ticks += ticks;
            if (m->weave_ticks >= 543.0f) { m->weave_ticks = 0; m->weave = -m->weave; }
        }
        break;
    }
    case 4:   /* stand and jet straight up 20 m (0x1001fdd0) */
        if (!ai_dos_int && m->man_ticks <= ticks) m->jump_from = v->height;
        *R = 1e9f; m->jet = 1;
        if (v->height >= m->jump_from + 2000.0f) { m->jet = 0; done = 1; }
        break;
    case 9: {   /* 0x1001fcc0 */
        int above = v->enemy_height > v->height + 800.0f;
        *R = 10000.0f;
        if (m->man_phase == 0) {
            if (v->can_jump && v->heat < 40.0f && above) { m->jet = 1; break; }          /* 0x10020a30(40) */
            m->man_phase = 1;
            if (ai_dos_int) m->dos_man_aux_at = v->now_tick + 182;   /* 0x385f5 */
            else m->man_ticks = 0;
            if (v->can_jump && v->heat < 20.0f && ai_rand(m, 4) == 0) m->forced_man = 5;  /* 0x10020a30(20) */
        } else if (m->man_phase == 1) {
            if (ai_dos_int ? v->now_tick > m->dos_man_aux_at : m->man_ticks >= 181.0f) m->man_phase = 2;
        } else if (v->height <= 0) {
            done = 1;
        }
        break;
    }
    case 5: {   /* 0x1001fe30, after 4 or 9 (in the air): the legs not steered, the throttle held (no 0x10013600 /
                 * 0x100134c0). Done (0x1001ea40 case 5) on the ground (object +0x78) or in contact (+0xa4), with the tank
                 * under 1 tick (+0xc0 < 1), or when 0x10020a30(40) fails. Beyond 10 m the jets fire (0x100201b0(1)) with
                 * the FORWARD (+0x20) or the BACKWARD (+0x21) jet, never neither (0x100208e0: +0x21 = !+0x20) - a
                 * directional jet gives no lift (0x10019310), so the unit glides. b = 1 when the target's bearing off
                 * the legs is beyond the twist limit (+0xe0) but under 3 x it (0x10247548); forward = b while closing
                 * faster than 36 cm/tick (9 within 60 m: 0x45bb8000), else !b - i.e. ahead and closing fast: brake;
                 * ahead and not closing: thrust at it. Inside 10 m: jets off, +0x20 / +0x21 = 0, +0x180 + 1 if they
                 * were firing. The port had read the flag as "ahead", leaving neither jet while not closing: the jets
                 * then lifted it straight up for the whole manoeuvre (250 m in PLUM / FUCH) */
        int done0 = v->height <= 1.0f || v->contact;
        *R = 1e9f;
        if (m->man_phase == 2) { done = done0; break; }
        if (d > 1000.0f) {   /* +0xc0 > 0x447a0000 */
            float off = fabsf(wrap180(v->enemy_bearing - v->heading)), lim = v->twist_limit;
            int b = off > lim && off < lim * 3.0f;
            float cl = closing(m, d, ticks);
            int fwd = cl > (d > 6000.0f ? 36.0f : 9.0f) ? b : !b;
            m->jet = 1; m->jet_forward = fwd; m->jet_back = !fwd;
            if (!jets_ok(v, 40.0f)) done0 = 1;
        } else if (was_jet) m->man_phase++;
        if (v->jet_fuel < 1.0f) done0 = 1;
        done = done0;
        break;
    }
    case 6:   /* 0x1001fb90: charge at full throttle; within 20 m (+0xc4 <= 2000.0) input +0x43 = 1 - the self-destruct */
        *R = -1.0f;
        if (d <= 2000.0f) { done = 1; m->self_destruct = 1; }
        break;
    case 7: {   /* 0x1001fc40: to the slot point (R 30 m), done within 30 m of it */
        float fx = m->flank_x - v->self_x, fz = m->flank_z - v->self_z;
        *R = 3000.0f;
        *dist = -1.0f;
        if (sqrtf(fx * fx + fz * fz) <= 3000.0f) done = 1;
        break;
    }
    case 8:  *R = -1.0f; if (v->contact) done = 1; break;   /* 0x1001fc00: full reverse, ends on contact (+0xa4) */
    case 10: *R = -1.0f; break;                              /* 0x1001ff70: full reverse until the time limit */
    case 11: *R = 0; m->jet = 1; break;                      /* 0x1001fe10: sidestep on the jets, 362 ticks */
    case 12: *R = 3000.0f; break;
    case 13: {   /* DOS 0x38960: reach 30 m, then take a 225 m outbound leg. */
        *R = 3000.0f;
        if (m->man_phase == 0) {
            if (d <= 3000.0f) {
                dos_pass_waypoint(m, v, m->air_pass_slot, 22500);
                m->man_phase = 1;
            }
        } else {
            *dist = -1.0f;
            if (hypotf(m->flank_x - v->self_x, m->flank_z - v->self_z) <= 3000.0f)
                m->man_phase = 0;
        }
        break;
    }
    default: done = 1;
    }
    if (*dist >= 0) *dist = d;
    /* Mercs DOS 0x37490..0x3754b / Windows 0x100420bd..0x100421ca:
     * a moving unit with no working weapons, outside a jump/charge/flee state.
     * The reaction may replace an already queued manoeuvre. */
    jumping = m->man == 4 || m->man == 5 || m->man == 9 || m->man == 11;   /* +0x196 */
    if (v->moving && v->out_of_weapons && !jumping && m->man != 6 && m->state != AI_FLEE) {
        if (ai_rand(m, 4) != 0 && m->prev_man != 5 && jets_ok(v, 40.0f)) { m->forced_man = 4; m->queue5 = 1; }   /* +0x184 = 1 */
        else {
            /* Both originals consume rand(100) before checking flag 0x20.
             * Equality flees. The initializer sets that flag only for class1
             * and normalized level1; other classes must not self-destruct. */
            int roll = (int)ai_rand(m, 100);
            m->forced_man = roll > v->charge_flee_threshold ? 6 : -2;
            if (v->unit_class != 1 || v->pilot_level != 1) m->forced_man = -2;
        }
    }
    if ((!ai_dos_int || v->unit_class == 1 || !v->unit_class) &&
        v->contact && !m->reverse && !jumping && m->man != 10) done = 1;   /* DOS 0x3754d */
    /* 0x3756b checks the DOS deadline after the active manoeuvre's callback. */
    const int expired = ai_dos_int ? m->dos_man_at && v->now_tick >= m->dos_man_at : m->man_ticks >= m->man_limit;
    if (done || expired || m->forced_man != -1) {
        if (m->man == 1) ai_release_flank(m);
        m->prev_man = m->man;
        m->man = -1;
        m->reverse = 0;   /* 0x1001f500: 8 / 10 clear +0x2f */
        m->jet_side = 0;
        m->jet = 0; m->jet_forward = 0; m->jet_back = 0;   /* 0x1001f500: the jets off (0x100201b0(0)), 5 / 11 +0x20 / +0x21 = 0 */
        m->man_phase = 0;
    }
    return 0;
}

static int program_allows(const ai_library *lib, const ai_mind *m, int state)
{
    int s, i;
    for (s = 0; s < 3; s++) {
        const ai_program *g;
        if (m->progs[s] < 0) continue;
        g = &lib->progs[m->progs[s]];
        for (i = 0; i < g->state_count; i++) if (g->states[i] == state || g->states[i] == -1) return 1;
    }
    return 0;
}

int ai_allows(const ai_library *lib, const ai_mind *m, int state) { return program_allows(lib, m, state); }

void ai_missile_warning(ai_mind *m, const ai_view *v, int shooter_level, int (*side_free)(void *ctx, int side), void *ctx)
{
    /* 0x10020ac0: shooter +0x19e bit 4 (level < 3) and rand(3) != 0; then the target: jets and heat < 65
     * (0x10020a30(0x41)), rand(3) != 0 -> probe a 50 m sidestep, one side at random then the other (0x100204e0 /
     * 0x100103e0): clear -> manoeuvre 11, which always jets to the LEFT (0x1001f290 sets input +0x1e; the probed side
     * only decides whether it dodges); otherwise (or on the rand) a level < 4 pilot jumps (4) */
    if (shooter_level >= 3 || ai_rand(m, 3) == 0) return;
    if (m->state != AI_ATTACK) return;
    ai_missile_response(m, v, side_free, ctx);
}

void ai_missile_response(ai_mind *m, const ai_view *v, int (*side_free)(void *ctx, int side), void *ctx)
{
    int side, k;
    if (m->forced_man == 4) return;
    if (!jets_ok(v, 65.0f)) return;
    if (ai_rand(m, 3) != 0) {
        side = ai_rand(m, 2) == 0 ? 1 : -1;
        for (k = 0; k < 2; k++, side = -side)
            if (!side_free || side_free(ctx, side)) { m->forced_man = 11; return; }
    }
    if (m->forced_man == -1 && v->pilot_level < 4) m->forced_man = 4;
}

void ai_set_fire_delay(ai_mind *m, int dos, int32_t now_tick, unsigned delay)
{
    if (dos) m->dos_fire_at = now_tick + (int32_t)delay;
    else m->next_fire = (float)delay;
}

void ai_step(const ai_library *lib, ai_mind *m, const ai_view *v, float dt)
{
    int s, i, k, fired = 0;
    float ticks = dt * 182.0f;
    m->c7_fired = 0;
    m->entered = 0;
    /* rules for the current state, order program first (engine collects slot 2, 1, 0); the first rule whose action
     * commits ends the pass (0x10011d20 returns 1 -> no movement this tick, 0x10011c50) */
    for (s = 2; s >= 0 && !fired; s--) {
        const ai_program *g;
        if (m->progs[s] < 0) continue;
        g = &lib->progs[m->progs[s]];
        for (i = 0; i < g->state_count && !fired; i++) {
            if (g->states[i] != m->state) continue;
            for (k = 0; k < g->rule_count[i] && !fired; k++) {
                const ai_rule *r = &g->rules[g->first_rule[i] + k];
                if (r->cond == 0) continue;
                if (m->event_cond == r->cond) m->event_cond = 0;           /* posted event: bypass the condition */
                else if (!condition(m, r, v)) continue;
                m->rule_fired = 0;
                if (!action(m, r)) { if (m->rule_fired) fired = 1; continue; }   /* a pop changed the state */
                fired = 1;
                m->entered = 1; m->entered_from = m->state;                 /* 0x10013e00: exit + entry, even into the same state */
                if (r->cond == 3 && m->to_navref) m->nav_ok = 0;            /* 0x10014f60: the nav reached is released */
                if (r->cond == 7) m->c7_fired = 1;                          /* ref2 0x25: the condition's pick */
                if (r->next_state != m->state && program_allows(lib, m, r->next_state)) {
                    int from = m->state;
                    m->state = r->next_state;
                    if (m->state == AI_TARGET || m->state == AI_ATTACK) m->target = 1;
                    else if (m->state != AI_GODIRECT) m->target = 0;
                    if (m->state == AI_GODIRECT && r->cond_ref == 0x2101 && r->ref == 0x25) { m->to_navref = 1; m->target = 0; }
                    if (from == AI_TARGET && m->state == AI_GODIRECT) m->target = m->to_navref ? 0 : m->target;
                    if (m->state == AI_TARGET) {   /* entry 0x10013790 case 2: next fire decision rand(10) x 22 ticks on; leaving
                                                    * patrol (7) with no nav assigned, a 30 m nav point here (0x1001cab0) */
                        ai_set_fire_delay(m, ai_dos_int, v->now_tick, ai_target_entry_ticks(ai_dos_int, ai_rand(m, 10)));
                        if (from == AI_PATROL && v->unit_led && !m->nav_ok) { m->nav_ok = 1; m->nav_x = v->self_x; m->nav_z = v->self_z; }
                    }
                }
            }
        }
    }
    m->rule_fired = fired;
    if (m->state != AI_GODIRECT) m->to_navref = 0;
    if (!v->has_enemy && (m->state == AI_TARGET || m->state == AI_ATTACK) && !fired) {
        if (ai_dos_int && m->counter) ai_resume_order(m);
        else {
            m->entered = 1;
            m->entered_from = m->state;
            m->state = m->prev_state;
            m->target = 0;
        }
    }
    if (m->state != AI_ATTACK && m->man >= 0) { m->prev_man = m->man; m->man = -1; m->reverse = 0; m->jet_side = 0; }
    if (m->flank_slot >= 0 && (m->state != AI_ATTACK || m->man != 1 || !v->has_enemy || m->flank_owner != v->flank_slots))
        ai_release_flank(m);
    if (m->state != AI_ATTACK) m->jet = 0;
    m->wants_fire = 0;
    if (!ai_dos_int) m->next_fire -= ticks;
    if (fired) return;   /* inputs hold (0x10011c50: the state's movement runs only when no rule fired) */

    /* movement per state (engine 0x100130f0) */
    {
        float want = v->heading, dist = 0, R = 10000.0f, thr = 0, err, turn0;
        int moving = 1, full_attack = 0, engaged;
        switch (m->state) {
        case AI_TARGET:
            if (!v->has_enemy) { moving = 0; break; }
            want = v->enemy_bearing; dist = v->enemy_dist; R = 10000.0f;
            break;
        case AI_ATTACK:
            if (!v->has_enemy) { moving = 0; break; }
            want = v->enemy_bearing; dist = v->enemy_dist;
            if (attack_manoeuvre(m, v, ticks, &R, &dist)) return;
            if (m->state != AI_ATTACK) { moving = 0; break; }   /* fled (forced -2) */
            /* 0x10020950: skilled pilots jump to turn when the target is outside the torso arc */
            if (v->pilot_level < 4 && m->man != 10 && m->man != 4 && m->man != 5 && m->man != 9 && m->man != 11) {
                /* every tick: the target outside the torso arc -> jets on if heat < 20 with fuel (0x10020a30(0x14));
                 * back inside -> off (the jump manoeuvres excepted, +0x196). Fuel is not re-checked while on. */
                float off = fabsf(wrap180(v->enemy_bearing - v->heading));
                float lim = v->twist_limit > 0 ? v->twist_limit : 90.0f;
                if (lim < 360.0f && off >= lim) { if (!m->turn_jet && jets_ok(v, 20.0f)) m->turn_jet = 1; }
                else m->turn_jet = 0;
                if (m->turn_jet) m->jet = 1;
            }
            if (dist < 0) {   /* manoeuvres 1 / 7: steer to the slot point */
                float fx = m->flank_x - v->self_x, fz = m->flank_z - v->self_z;
                dist = sqrtf(fx * fx + fz * fz);
                want = atan2f(fx, fz) * 180.0f / 3.14159265f;
            }
            if (R < 0) { R = 10000.0f; full_attack = 1; }
            break;
        case AI_FLEE:
            want = v->has_enemy ? v->enemy_bearing + 180.0f : v->heading; dist = 1e9f; break;
        case AI_GODIRECT:
            if (m->to_navref && v->navref_ok) { want = v->navref_bearing; dist = v->navref_dist; R = v->navref_radius > 100 ? v->navref_radius : 10000.0f; break; }
            if (m->target && v->has_enemy) { want = v->enemy_bearing; dist = v->enemy_dist; R = 10000.0f; break; }
            if (!v->has_goal) { moving = 0; break; }
            want = v->goal_bearing; dist = v->goal_dist; R = v->goal_radius > 100 ? v->goal_radius : 10000.0f; break;
        case AI_FOLLOW: case AI_RECON: case AI_PATROL:
            if (!v->has_goal) { moving = 0; break; }
            want = v->goal_bearing; dist = v->goal_dist; R = v->goal_radius > 100 ? v->goal_radius : 10000.0f; break;
        default:
            moving = 0;
        }
        /* the torso: aimed at the target while engaged (0x100231a0 writes input +4 = the bearing off the legs,
         * +0 = -elevation, 0x100135a0 / 0x100135d0: clamped to +-180 / +-60); patrol sweep otherwise (0x10014ff0) */
        engaged = (m->state == AI_TARGET || m->state == AI_ATTACK || (m->state == AI_GODIRECT && m->target)) && v->has_enemy;
        if (engaged) {
            float aim = wrap180((v->dos_lead_fire ? v->lead_bearing : v->enemy_bearing) - v->heading);
            float elev = v->dos_lead_fire ? v->lead_elev : v->enemy_elev;
            m->twist_demand = aim;
            m->pitch_demand = fmaxf(-60.0f, fminf(60.0f, elev));
            if (v->dos_standard_fire || v->dos_lead_fire) {
                /* DOS 0x2c3d0 / 0x2c3f4 convert angles to signed input
                 * steps before publishing the torso and pitch demands. */
                const float twist_step = 45.0f / 256.0f, pitch_step = 15.0f / 256.0f;
                m->twist_demand = truncf(aim / twist_step) * twist_step;
                if (v->twist_limit > 0 && v->twist_limit < 360.0f)
                    m->twist_demand = fmaxf(-v->twist_limit, fminf(v->twist_limit, m->twist_demand));
                m->pitch_demand = truncf(m->pitch_demand / pitch_step) * pitch_step;
            }
            /* fire decision (0x100231a0): when +0x15a is due, r = rand(+0x158) sets the next decision r x 22 ticks on;
             * fires only with the LAGGED twist within 10 deg of the bearing, r == 0, a target other than the player
             * passing rand(3) == 0 too. (+0x158 = max(GPS skill, 1) + 1, 0x10012000.) No range test here: 0x100232b0
             * (combat_ai_fire) checks each weapon's window. */
            if (ai_dos_int ? v->now_tick >= m->dos_fire_at : m->next_fire <= 0) {
                unsigned r = ai_rand(m, (unsigned)(v->skill > 0 ? v->skill : 1) + 1u);
                ai_set_fire_delay(m, ai_dos_int, v->now_tick, r * 22u);
                /* DOS direct aim (0x39b0f–0x39b39) requires both errors
                 * inside ten degrees before the non-player target roll. */
                const float aim_limit = v->dos_lead_fire ? 1.0f : 10.0f;
                const int pitch_gate = v->dos_standard_fire || v->dos_lead_fire;
                if (fabsf(aim - m->twist) < aim_limit &&
                    (!pitch_gate || fabsf(elev + v->dos_body_pitch - m->pitch) < 10.0f) &&
                    (v->enemy_is_player || ai_rand(m, 3) == 0) && r == 0) m->wants_fire = 1;
            }
        } else {
            m->pitch_demand = 0;
            if (!ai_dos_int) {
                m->twist_demand = (m->state >= AI_FOLLOW && m->state <= AI_GODIRECT) ? m->torso : 0;
            } else if (v->unit_class == 1 && (m->state == AI_FOLLOW || m->state == AI_GODIRECT)) {
                /* DOS 0x2e3f8 reads the previous throttle and advances once
                 * from the current clock. The first sweep turns left. */
                const int32_t deadline = v->now_tick + (m->throttle != 0 ? 32 : 64);
                if (m->dos_sweep_at > deadline) m->dos_sweep_at = deadline;
                if (v->now_tick >= m->dos_sweep_at) {
                    m->twist_demand -= 5.0f * (float)m->sweep_dir;
                    if (fabsf(m->twist_demand) > 45.0f) m->sweep_dir = -m->sweep_dir;
                    m->dos_sweep_at = deadline;
                }
            } else {
                m->twist_demand = 0;
            }
        }
        if (!moving) { m->throttle = 0; m->turn = 0; m->reverse = 0; return; }
        /* steering 0x10013600 */
        turn0 = m->turn;   /* as the manoeuvre left it (a start may have zeroed it) */
        err = wrap180(want - v->heading);
        m->turn = ai_nav_turn(err);   /* the DOS edition: whole degrees (DOS 0x229e0, from 0x2c472 / 0x2d230..0x2d3d8) */
        float pursuit_turn = m->turn;
        if (m->state == AI_ATTACK && m->man == 3) {
            m->turn += 450.0f * m->weave;
            if (ai_dos_int && v->now_tick >= m->dos_man_aux_at) {
                m->weave = -m->weave;
                m->dos_man_aux_at = v->now_tick + 546;   /* 0x37314, after using the old direction */
            }
        }
        if (m->state == AI_ATTACK && m->man == 11) m->turn = 0;            /* 0x1001f290 case 11: +0xc = 0 */
        /* in attack only the manoeuvre handlers steer (0x100130f0 has no state-3 case): 4 (0x1001fdd0), 5 (0x1001fe30), 11
         * (0x1001fe10) and 9 outside phase 1 (0x1001fcc0) do not, nor a tick without a manoeuvre (one just ended,
         * 0x1001f500): the leg input +0xc stays as it was (4 / 9 / 11 zero it at the start, 0x1001f290; 5 keeps the last
         * manoeuvre's) */
        if (m->state == AI_ATTACK && (m->man < 0 || m->man == 4 || m->man == 5 || (m->man == 9 && m->man_phase != 1))) m->turn = turn0;
        /* throttle 0x100134c0 (3Dfx floats, full = 1/64) in the DOS edition's integers (DOS 0x228d0, input +8 with full =
         * 0x400): 0x400 beyond 2 R, 0x333 (819 / 1024) from R, else 0; turning harder than 45 (|turn| >> 16 > 0x2d):
         * (0x4000000 - chop(|turn| x 2/3)) >> 16, at least 0x66 (102 / 1024); halved (>> 1) above 65 heat (heat >> 16 >
         * 0x41); under 0x66 -> 0. The 3Dfx floats (0.8 / 0.1 of full, heat > 65.0) differ by under 0.4 % */
        {
            int ti;
            if (dist > 2.0f * R) ti = 0x400;
            else if (dist >= R) ti = 0x333;
            else ti = 0;
            if (full_attack || (ai_dos_int && aircraft_class(v))) ti = 0x400;
            /* DOS navigation scales throttle before changing steering. The
             * weaving attack computes throttle before adding the weave (0x372bd). */
            float throttle_turn = m->turn;
            if (ai_dos_int && m->state != AI_ATTACK) throttle_turn = turn0;
            if (ai_dos_int && m->state == AI_ATTACK && m->man == 3) throttle_turn = pursuit_turn;
            int turn_q16 = (int)(fabsf(throttle_turn) * 65536.0f);
            if (ti != 0 && turn_q16 >> 16 > 0x2d) {
                ti = (0x4000000 - (int)((double)turn_q16 * (2.0 / 3.0))) >> 16;
                if (ti < 0x66) ti = 0x66;
            }
            if ((int)v->heat > 0x41) ti >>= 1;
            if (ti < 0x66) ti = 0;
            if (!ti && ai_dos_int && aircraft_class(v)) ti = 0x333;   /* DOS 0x2c3af */
            thr = (float)ti / 1024.0f;
            /* 4, 5, 9 and 11 do not call 0x100134c0: input +8 holds as it was (4 zeroes it at the start, 0x1001f290) - not
             * re-scaled by the turn or heat rules each tick (the port had halved a held throttle every tick above 65 heat) */
            if (m->state == AI_ATTACK && (m->man == 11 || m->man == 4 || m->man == 5 || m->man == 9)) thr = m->throttle;
        }
        /* 0x1001f910 (manoeuvres 0 / 1): no throttle but more than 5 deg off -> 1/640 = 10% of full to step round (DOS
         * 0x2d1c0 / 0x2d200: 0x66 = 102 / 1024) */
        if (m->state == AI_ATTACK && (m->man == 0 || m->man == 1) && thr <= 0 && fabsf(err) > 5.0f) thr = 102.0f / 1024.0f;
        if (m->state == AI_FLEE) thr = 1.0f;
        m->throttle = thr;
        if (ai_dos_int) return;
        /* Windows patrol / scouting torso sweep (0x10014ff0) */
        if (m->state >= AI_FOLLOW && m->state <= AI_GODIRECT) {
            m->sweep_ticks += ticks;
            while (m->sweep_ticks >= (thr > 0 ? 32.0f : 64.0f)) {
                m->sweep_ticks -= (thr > 0 ? 32.0f : 64.0f);
                m->torso += 5.0f * (float)m->sweep_dir;
                if (fabsf(m->torso) > 45.0f) m->sweep_dir = -m->sweep_dir;
            }
        } else {
            m->torso = 0;
        }
    }
}

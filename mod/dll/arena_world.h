// arena-world (test, owner 2026-12-10): the Arena entry starts a solo expedition (fill_context_hook) in which every m60
// field tile has the variant digit 8 (variant_hook; lod-1 quadrants 8, lod-2 halves 6): empty files; m60_42_39_80 holds
// only a 58.8 m ground (AEG584_410, own collision, top 1.97) with the evergaol plate's rim and its seal in the middle,
// on the sea, at the island's north-west corner (0.4.3-arena5: the global sea AEG097_000 has a hole under the island's inside, x 84..972,
// z 568..1456 in its frame = tile 42_34's corner; the old spot on 43_39 was 2..40 m from its tip, the "fold" south of
// the plate; here 223 m; build_arena_plate). No small base is ever placed (sb_insert_hook), the day flow and boss
// flow are off and both clocks stand still. The map screen loads the launcher's sea-only pack (map_request_hook) and no
// map point gets a pin, on the map or the compass (pin_row_shown_hook).
// No spectral hawk: the start flight is the character's bird-move module (CS::CSChrBirdMoveModule, module bag slot 0x2e,
// 0x140673220). Its update 0x14041c9d0 takes a route (+0x10) only while the character has a SpEffect of stateInfo 603
// (0x140508e20(chr+0x190, 0x25b)) and drops it (+0x10 = -1) once he has none: SpEffectParam rows 99200 / 99202 / 99205 /
// 99210 / 99211; common.emevd 1111 gives 99202 at the start (game mode 2), 1160 shows "jump off" while 99200 is on, and
// 102610 is the ride marker (no-sprint notes). Those are taken off every frame (0x3cdd40). The intro cutscene is skipped
// in step_hook (StartCutscene -> MoveMapStart).
// The player is put on the plate: positions go through the game's conversion 0x140631530 (the arena block's frame -> the
// frame the getter 0x3d0fd0 / setter 0x1403daa70 use), held ARENA_HOLD_M above the plate until a ray down meets it,
// then set 2 m above the hit. Off the plate (ARENA_KILL_M below its floor: nothing else to stand on) he is killed the way
// a kill collision does it (aw_kill), or, in a duel, loses the round (arena_duel.h). 0.4.3-arena7: the two-player duel
// (arena_duel.h): the host stands ARENA_SPOT_M north (+z) of the middle, the joiner as far south, on the flat ground
// (arena6's ray grid: 1.97 out to 10 m); every death is the game's own revive (df_death_restart_hook: no extra life
// used, never a game over; the 3-lives rule of arena4..6 is gone); the duel ends the expedition (arena_duel.h).
#define ARENA_HOLD_M 10.0f
#define ARENA_KILL_M 5.0f  // the ground's lowest collision is 3.6 m under its top (-1.6 at its edge, under water)
#define ARENA_SPOT_M 10.0f
static const float ARENA_PLATE[3] = {-98.0f, 1.97f, 98.0f};  // the middle in m60_42_39, on the ground: the launcher's ARENA_X / ARENA_FLOOR_Y / ARENA_Z
static void aw_spot(float out[3]) {  // the own start spot, on the floor: host / solo north, joiner south (the Team Arena: at_spot)
    if (g_at) return at_spot(out);
    out[0] = ARENA_PLATE[0], out[1] = ARENA_PLATE[1], out[2] = ARENA_PLATE[2] + (g_aw_role == 2 ? -ARENA_SPOT_M : ARENA_SPOT_M);
}
static int aw_duel_frame(char *me);  // arena_duel.h: every frame on the island once placed
static int aw_duel_fell(char *me);   // arena_duel.h: 1 = off the island in a duel, handled there (round lost)
static void aw_duel_left(void);      // arena_duel.h: the island expedition is over for this machine
static void aw_level15(const char *why);
static void aw_hub_restore_frame(void);  // arena_duel.h: the hub's loadout back after the Arena
static void aw_pouch_refill(const char *why);  // arena_duel.h: the lent goods as at the Arena entry
static void arena_refill(char *me);           // hub_arena.h: HP and FP full
static void arena_fade(float ratio, float time, int freeze, const char *why);  // hub_arena.h
static void aw_weapons_tier(char *pd, int refresh);                             // arena_duel.h
static int g_aw_state;  // 0 to place, 1 held above the plate, 2 on the tile, 4 dead (waiting for the revive)
static DWORD g_aw_next, g_aw_since, g_aw_dead;
static int g_aw_floor;  // arena5: a hit stopped at HP 1 (arena_floor_hit): out, as a death, whatever HP is read later
static int g_aw_deaths, g_aw_over, g_aw_died;  // deaths this Arena; the Arena is over (expedition end requested); a death not yet counted by the duel
static unsigned aw_block(void) {  // the arena tile as the map laid it out (flag manager's tile list +0x118), else ARENA_BLOCK
    char *man = *(char **)(g_base + 0x3c115a8);
    for (char *e = man ? *(char **)(man + 0x118) : NULL; e && e < *(char **)(man + 0x120); e += 8)
        if ((*(unsigned *)e & 0xffffff00u) == (ARENA_BLOCK & 0xffffff00u)) return *(unsigned *)e;
    return ARENA_BLOCK;
}
static int aw_world(const float l[3], float w[3]) {  // arena-block-local -> the getter's / setter's frame
    _Alignas(16) float a[4] = {l[0], l[1], l[2], 0}, b[4];
    unsigned blk = aw_block();
    if (!((unsigned char (*)(float *, float *, unsigned *))(g_base + 0x631530))(b, a, &blk)) return 0;
    w[0] = b[0], w[1] = b[1], w[2] = b[2];
    return 1;
}
static int aw_local(const float w[3], float l[3]) {  // that frame -> arena-block-local (as tile_log_frame)
    _Alignas(16) float a[4] = {w[0], w[1], w[2], 0}, b[4];
    unsigned blk = aw_block();
    if (!((unsigned char (*)(float *, float *, unsigned *))(g_base + 0x631740))(b, a, &blk)) return 0;
    l[0] = b[0], l[1] = b[1], l[2] = b[2];
    return 1;
}
// A ray in that frame (as hub_rocks_check, without its conversion): 1 hit, 0 nothing, -1 no physics world.
static int aw_ray(const float from[3], const float by[3], float hit[3], unsigned *id) {
    char *pa = *(char **)(g_base + RVA_PLAY_AREA_PTR), *pw = *(char **)(g_base + 0x3c1e028);
    pw = pw && !IsBadReadPtr(pw + 0x98, 8) ? *(char **)(pw + 0x98) : NULL;
    if (!pw) return -1;
    _Alignas(16) float f[4] = {from[0], from[1], from[2], 0}, d[4] = {by[0], by[1], by[2], 0}, at[4], nrm[4];
    unsigned other = 0;
    *id = 0xffffff, at[1] = 1e30f;
    ((void *(*)(char *, unsigned *, unsigned, float *, float *, float *, float *, unsigned *))(g_base + 0xdac580))(
        pw, id, pa ? *(unsigned *)(pa + 0x328) : 0, f, d, at, nrm, &other);
    if (at[1] >= 1e29f) return 0;
    hit[0] = at[0], hit[1] = at[1], hit[2] = at[2];
    return 1;
}
static int aw_put(char *me, const float local[3], const char *why) {
    _Alignas(16) float pos[4], rot[4];
    if (!aw_world(local, pos)) return logf("arena-world: %s: block %08x not known to the map (0x140631530 failed)", why, aw_block()), 0;
    pos[3] = 1.0f;
    memcpy(rot, g_base + 0x46a9490, 16);  // the default rotation
    ((void (*)(void *, int, unsigned char))(g_base + RVA_ADD_SPEFFECT))(me, 90071613, 0);  // no fall damage (15 s)
    ((void (*)(char *, float *, float *))(g_base + 0x3daa70))(me, pos, rot);
    logf("arena-world: %s: set to %08x %.1f %.1f %.1f (= %.1f %.1f %.1f in the getter's frame)", why, aw_block(), local[0], local[1], local[2], pos[0], pos[1], pos[2]);
    return 1;
}
static void aw_loaded(char *out, size_t cap) {  // the field tiles the world manager has loaded (0x140639150), arena digit 8
    char *mgr = *(char **)(g_base + 0x3c123f8);
    size_t n = 0;
    out[0] = 0;
    for (int t = 0; mgr && t < 16; t++) {
        unsigned x = 42 + t / 4, z = 36 + t % 4, b = 0x3c000080u | x << 16 | z << 8;
        if (((char (*)(char *, unsigned *))(g_base + 0x639150))(mgr, &b) && n + 12 < cap) n += snprintf(out + n, cap - n, " %u_%u", x, z);
    }
    if (!out[0]) snprintf(out, cap, " none");
}
static void aw_clock_hold(void) {
    static int told;
    char *pa = *(char **)(g_base + RVA_PLAY_AREA_PTR), *clock = *(char **)(g_base + RVA_CLOCK_PTR);
    if (!pa || !clock) return;
    *(float *)(pa + PA_RATE) = 0.0f, *(float *)(pa + PA_BASE_RATE) = 0.0f;
    *(float *)(clock + CLOCK_RATE) = 0.0f, *(float *)(clock + CLOCK_BASE_RATE) = 0.0f;
    if (!told) told = 1, logf("arena-world: both clocks held (rates 0): no circle, no night");
}
// The kill a kill collision does (hit kind 0xf in 0x140461650): the character fades out (0x1403ce090(chr, 0.5, 1.0, 1),
// the game's constants 0x1432f3688 / 0x1432f369c) and 0x140441ee0 on module bag slot 0x0e (+0x70) zeroes HP through
// the game's setter 0x140427bc0 and sets the fall-death state (+0x1f, the death camera). 0.4.3-arena3: HP 0 written
// directly killed him only when he hit something, 21 s of falling later.
static void aw_kill(char *me, const char *why) {
    char **bag = !IsBadReadPtr(me + 0x1b8, 8) ? *(char ***)(me + 0x1b8) : NULL;
    char *fall = bag && !IsBadReadPtr(bag + 0x0e, 8) ? bag[0x0e] : NULL;
    if (!fall || IsBadReadPtr(fall, 0x20)) return (void)logf("arena-world: %s: no fall module, not killed", why);
    ((void (*)(char *, float, float, char))(g_base + 0x3ce090))(me, *(float *)(g_base + 0x32f3688), *(float *)(g_base + 0x32f369c), 1);
    ((void (*)(char *))(g_base + 0x441ee0))(fall);
    logf("arena-world: %s: killed as a kill collision does (HP %d, fall death %u)", why, df_hp(me), (unsigned char)fall[0x1f]);
}
// The hawk's SpEffects (stateInfo 603 and the ride marker), off every frame; the bird module's route for the log.
static int aw_bird_route(char *me) {
    char **bag = !IsBadReadPtr(me + 0x1b8, 8) ? *(char ***)(me + 0x1b8) : NULL;
    char *bird = bag && !IsBadReadPtr(bag + 0x2e, 8) ? bag[0x2e] : NULL;
    return bird && !IsBadReadPtr(bird + 0x10, 4) ? *(int *)(bird + 0x10) : -2;
}
static void aw_no_bird(char *me) {
    static const unsigned BIRD[6] = {99200, 99202, 99205, 99210, 99211, 102610};
    for (int i = 0; i < 6; i++) {
        if (!speffect_on(me, BIRD[i])) continue;
        int route = aw_bird_route(me);
        ((unsigned char (*)(void *, int))(g_base + 0x3cdd40))(me, (int)BIRD[i]);
        logf("arena-world: hawk SpEffect %u taken off (bird route %d, after: on %d)", BIRD[i], route, speffect_on(me, BIRD[i]));
    }
}
// From df_death_restart_hook, once per death (the game's death restart state; again each frame while it is not run):
// 1 = run it (the game's revive, no extra life), 0 = the Arena is over (not run: the expedition end is under way).
// Every death is revived (arena7: no lives); in a duel it loses the round (g_aw_died, arena_duel.h).
static int arena_world_death(void) {
    if (g_aw_over) return 0;
    char *me = local_player();
    int hp = me ? df_hp(me) : -1;
    if (hp > 0) return 1;  // not a death: the game's own state, unchanged
    g_aw_died = 1;
    logf("arena-world: death %d (HP %d, role %d): the game's death restart revives (no extra life used, no game over)", ++g_aw_deaths, hp, g_aw_role);
    return 1;
}
static void arena_world_frame(int in_exped) {
    static int was, revives;
    if (!in_exped) {
        if (was && g_arena_world) g_arena_world = 0, aw_duel_left(), logf("arena-world: the expedition is over; normal expeditions again");
        was = 0, g_aw_state = 0;
        at_relation(0);  // the Team Arena's 16 -> 16 back, whichever way the island was left
        aw_hub_restore_frame();
        return;
    }
    if (!g_arena_world) return;
    if (!was) was = 1, g_aw_state = 0, g_aw_next = 0, revives = 0, g_aw_deaths = g_aw_over = g_aw_died = 0, g_aw_entry = 0,
              aw_entry_reset(),  // arena2: every entry its own wait (a stale start ended one)
              logf("arena-world: in the Arena world (role %s), arena block %08x", g_aw_role == 1 ? "host" : g_aw_role == 2 ? "joiner" : "none", aw_block());
    aw_clock_hold();
    char *me = local_player();
    if (!me || IsBadReadPtr(me, 0x740)) return;
    aw_no_bird(me);
    static DWORD tier_next;
    if (g_aw_state == 2 && (int)(GetTickCount() - tier_next) >= 0) {  // a weapon picked up and taken in hand: at the tier too
        tier_next = GetTickCount() + 1000;
        char *pd = aw_pd();
        if (pd) aw_weapons_tier(pd, 2);
    }
    float p[3], l[3], hit[3];
    float kill_y = g_at ? AT_KILL_Y : ARENA_PLATE[1] - ARENA_KILL_M;
    if (g_aw_state == 2 && df_hp(me) > 0 && df_chr_pos(me, p) && aw_local(p, l) && l[1] < kill_y) {  // every frame
        logf("arena-world: off the plate: arena-tile local %.1f %.1f %.1f, %.1f m below its floor", l[0], l[1], l[2], kill_y + ARENA_KILL_M - l[1]);
        if (g_at ? at_fell(me) : aw_duel_fell(me)) return;  // a duel: the round is lost, he is put back (arena_duel.h; arena_team.h)
        aw_kill(me, "off the plate");
        if (df_hp(me) == 0) g_aw_state = 4, g_aw_dead = GetTickCount(), logf("arena-world: DEAD (killed off the plate)");
        else g_aw_state = 0, logf("arena-world: not killed (HP %d): put back on the plate", df_hp(me));
        g_aw_next = GetTickCount() + 200;
        return;
    }
    if ((g_aw_state == 2 || g_aw_state == 4) && (g_at ? at_frame(me) : aw_duel_frame(me))) return;  // the duel, every frame (arena_duel.h; arena_team.h)
    if ((int)(GetTickCount() - g_aw_next) < 0) return;
    g_aw_next = GetTickCount() + (g_aw_state == 2 ? (GetTickCount() - g_aw_since < 120000 ? 1000 : 5000) : g_aw_state == 4 ? 200 : g_aw_state == 1 ? 100 : 500);
    unsigned at = *(unsigned *)(me + CHR_BLOCK_ID), id;
    int hp = df_hp(me);
    if (!df_chr_pos(me, p)) return;
    int have = aw_local(p, l);
    if (g_aw_state == 4) {
        if (g_aw_over) return;  // the 3rd death: no revive, the game over
        if (hp > 0)
            logf("arena-world: alive again (revive %d, %.1f s after the death): block %08x, arena-tile local %.1f %.1f %.1f, HP %d: back on the plate", ++revives,
                 (GetTickCount() - g_aw_dead) / 1000.0, at, l[0], l[1], l[2], hp), g_aw_state = 0,
            arena_refill(me), ((void (*)(void))(g_base + 0x60ad60))(), aw_pouch_refill("the revive: refill");  // arena2: as at the entry
        else return;
    } else if (hp == 0 && !g_aw_down) {  // arena5: down out of a round is not a death (aw_down_frame)
        g_aw_state = 4, g_aw_dead = GetTickCount();
        logf("arena-world: DEAD (HP 0), block %08x, arena-tile local %s%.1f %.1f %.1f", at, have ? "" : "(none) ", l[0], l[1], l[2]);
        return;
    }
    float spot[3];
    aw_spot(spot);
    float above[3] = {spot[0], spot[1] + ARENA_HOLD_M, spot[2]};
    if (g_aw_state == 0) {
        logf("arena-world: start: block %08x, position %.1f %.1f %.1f, HP %d, bird route %d", at, p[0], p[1], p[2], hp, aw_bird_route(me));
        aw_level15("arrival on the island");
        aw_pouch_refill("arrival: refill");  // arena3: the item slots again once the character is in the world
        // arena2 (Deck 17:09:26-28, Team Arena): the tile's collision and assets come in over ~2 s; held at y + 25 and
        // falling between the checks, the character was seen falling three times before the fort appeared. Black until
        // it stands on its spot (or 10 s at most), checked every 0.1 s.
        arena_fade(1.0f, 0.0f, 1, "the arrival: black until on the spot");
        if (aw_put(me, above, g_aw_role == 2 ? "held above the south spot" : "held above the north spot")) g_aw_state = 1, g_aw_since = GetTickCount();
        return;
    }
    if (g_aw_state == 1) {
        static DWORD told;
        int waited = (int)(GetTickCount() - g_aw_since);
        if (waited > 10000 && waited < 10200) arena_fade(0.0f, 0.5f, 0, "the arrival: 10 s without the spot's ground");
        if ((int)(GetTickCount() - told) < 500) {  // between the logged checks: only held
            float w[3];
            if (aw_world(above, w) && p[1] < w[1] - 2) aw_put(me, above, "held again (never in free fall)");
            return;
        }
        told = GetTickCount();
        float from[3], down[3] = {0, -ARENA_HOLD_M - 30, 0}, hl[3];
        int r = aw_world(above, from) ? aw_ray(from, down, hit, &id) : -2;
        float hy = r == 1 && aw_local(hit, hl) ? hl[1] : -1e9f;
        char loaded[200];
        aw_loaded(loaded, sizeof loaded);
        logf("arena-world: waiting %.1f s: block %08x position %.1f %.1f %.1f, bird route %d, ray down at the spot: %s %.2f (id %08x); loaded:%s",
             (GetTickCount() - g_aw_since) / 1000.0, at, p[0], p[1], p[2], aw_bird_route(me),
             r == 1 ? "hit, arena-tile y" : r == 0 ? "nothing" : r == -1 ? "no physics" : "no frame", hy, r == 1 ? id : 0, loaded);
        if (hy > spot[1] - (g_at ? 6 : 1) && hy < spot[1] + (g_at ? 8 : 3)) {  // the Team Arena's spots: heights from the layout, a wider window
            float on[3] = {spot[0], hy + 2, spot[2]};
            if (aw_put(me, on, g_aw_role == 2 ? "on the south spot" : "on the north spot")) g_aw_state = 2, g_aw_since = GetTickCount();
            arena_fade(0.0f, 0.5f, 0, "the arrival: on the spot");
            if (g_at) return at_grid_log();
            static const float R[4] = {5, 10, 15, 20}, D[4][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};  // the collision's reach
            char line[400];
            size_t n = 0;
            for (int i = 0; i < 4; i++)
                for (int d = 0; d < 4; d++) {
                    float at[3] = {ARENA_PLATE[0] + D[d][0] * R[i], ARENA_PLATE[1] + ARENA_HOLD_M, ARENA_PLATE[2] + D[d][1] * R[i]}, f[3], hl[3];
                    int g = aw_world(at, f) ? aw_ray(f, down, hit, &id) : -2;
                    if (n + 24 < sizeof line)
                        n += g == 1 && aw_local(hit, hl) ? snprintf(line + n, sizeof line - n, " %c%.0f %.2f", "NESW"[d], R[i], hl[1])
                                                         : snprintf(line + n, sizeof line - n, " %c%.0f NONE", "NESW"[d], R[i]);
                }
            logf("arena-world: ground under the arena, ray down at 5 / 10 / 15 / 20 m (N E S W), arena-tile y:%s", line);
            return;
        }
        float w[3];
        if (aw_world(above, w) && p[1] < w[1] - 2) aw_put(me, above, "held again (never in free fall)");
        return;
    }
    // on the plate (the kill: above, every frame)
    float up[3] = {p[0], p[1] + 1, p[2]}, down[3] = {0, -60, 0};
    int g = aw_ray(up, down, hit, &id);
    float dx = l[0] - ARENA_PLATE[0], dz = l[2] - ARENA_PLATE[2];
    logf("arena-world: %3lu s block %08x HP %d downed %u bird %d | arena-tile local %s%.1f %.1f %.1f (%.1f m from the plate's middle, %.1f m above it) | ground "
         "%s %.2f m below the feet (id %08x)",
         (GetTickCount() - g_aw_since) / 1000, at, hp, (unsigned char)me[0x710], aw_bird_route(me), have ? "" : "(none) ", l[0], l[1], l[2], __builtin_sqrtf(dx * dx + dz * dz),
         l[1] - ARENA_PLATE[1], g == 1 ? "hit" : g == 0 ? "NONE in 60 m" : "no physics", g == 1 ? p[1] - hit[1] : 0, g == 1 ? id : 0);
    static DWORD loaded_next;
    if ((int)(GetTickCount() - loaded_next) >= 0) {
        char loaded[200];
        aw_loaded(loaded, sizeof loaded);
        loaded_next = GetTickCount() + 10000, logf("arena-world: field tiles loaded:%s", loaded);
    }
}

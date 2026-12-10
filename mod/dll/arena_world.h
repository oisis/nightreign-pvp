// arena-world (test, owner 2026-12-10): the Arena entry starts a solo expedition (fill_context_hook) in which every m60
// field tile has the variant digit 8 (variant_hook; lod-1 quadrants 8, lod-2 halves 6): empty files, except the
// evergaol tile m60_43_39_80, the launcher's strip of its _00 (terrain, collisions, plate, seal, the big-base holes'
// filler ground; build_arena_tile). No small base is ever placed (their keys keep the tiles' variant, no lod-2 tile of
// that variant is loaded; sb_insert_hook leaves them so), the day flow and boss flow are off and both clocks stand still.
// The player is put on the evergaol plate: positions go through the game's conversion 0x140631530 (the arena block's
// frame -> the frame the getter 0x3d0fd0 / setter 0x1403daa70 use; 0.4.3-arena1: block-local numbers in the setter put
// him at the wrong place), held ARENA_HOLD_M above the plate until a ray down meets it, then set 2 m above the hit.
// Off the tile (ARENA_KILL_M below the plate: the tile's lowest ground is 100.8, the plate 101.2; arena2 run: 10 s of
// falling to -476 before the void killed him) his HP is set to 0. Every death: the respawn point the game takes for the
// revive (RespawnEnter, 0x140c3f326, sah_respawn_point) is set to the plate, and once he is alive again he is placed on
// the plate as at the start (arena2 run: the revive put him on an empty tile). Logged: block, position, ground, loaded
// field tiles, the kill and the revive.
#define ARENA_HOLD_M 30.0f
#define ARENA_KILL_M 16.0f
static const float ARENA_PLATE[3] = {99.79f, 101.23f, 82.09f};  // attach point 604 = AEG001_169's place in m60_43_39
static int g_aw_state;  // 0 to place, 1 held above the plate, 2 on the tile, 4 dead (waiting for the revive)
static DWORD g_aw_next, g_aw_since;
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
// RespawnEnter's respawn point (sah_respawn_point, after the game's 0x140ba2b80): the plate, as summon-at-host writes it.
static void aw_respawn_point(char *rp) {
    float on[3] = {ARENA_PLATE[0], ARENA_PLATE[1] + 2, ARENA_PLATE[2]};
    _Alignas(16) float pos[4];
    logf("arena-world: respawn point: the game's: valid %u block %08x pos %.1f %.1f %.1f", (unsigned char)rp[0x40], *(unsigned *)(rp + 0x18),
         *(float *)(rp + 0x20), *(float *)(rp + 0x24), *(float *)(rp + 0x28));
    if (!aw_world(on, pos)) return (void)logf("arena-world: respawn point: block %08x not known: left (the plate placement follows the revive)", aw_block());
    pos[3] = 1.0f;
    *(unsigned *)(rp + 0x18) = aw_block();
    memcpy(rp + 0x20, pos, 16);
    memcpy(rp + 0x30, g_base + 0x46a9490, 16);
    rp[0x40] = 1;
    logf("arena-world: respawn point: set to the plate, block %08x %.1f %.1f %.1f", aw_block(), pos[0], pos[1], pos[2]);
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
static void aw_kill(char *me, const char *why) {  // HP 0 in the character's HP module (as df_hp reads it)
    char **pd = !IsBadReadPtr(me + 0x1b8, 8) ? *(char ***)(me + 0x1b8) : NULL;
    if (!pd || IsBadReadPtr(pd, 8) || !*pd || IsBadReadPtr(*pd, 0x148)) return (void)logf("arena-world: %s: HP not writable", why);
    *(int *)(*pd + 0x140) = 0;
    logf("arena-world: %s: HP set to 0", why);
}
static void arena_world_frame(int in_exped) {
    static int was, revives;
    if (!in_exped) {
        if (was && g_arena_world) g_arena_world = 0, logf("arena-world: the expedition is over; normal expeditions again");
        was = 0, g_aw_state = 0;
        return;
    }
    if (!g_arena_world) return;
    if (!was) was = 1, g_aw_state = 0, g_aw_next = 0, revives = 0, logf("arena-world: in the Arena world (m60_43_39 only), arena block %08x", aw_block());
    aw_clock_hold();
    char *me = local_player();
    if (!me || IsBadReadPtr(me, 0x740) || (int)(GetTickCount() - g_aw_next) < 0) return;
    g_aw_next = GetTickCount() + (g_aw_state == 2 ? (GetTickCount() - g_aw_since < 120000 ? 1000 : 5000) : g_aw_state == 4 ? 200 : 500);
    float p[3], l[3], hit[3];
    unsigned at = *(unsigned *)(me + CHR_BLOCK_ID), id;
    int hp = df_hp(me);
    if (!df_chr_pos(me, p)) return;
    int have = aw_local(p, l);
    if (g_aw_state == 4) {
        if (hp > 0) logf("arena-world: alive again (revive %d): block %08x, arena-tile local %.1f %.1f %.1f, HP %d: back on the plate", ++revives, at, l[0], l[1], l[2], hp), g_aw_state = 0;
        else return;
    } else if (hp == 0) {
        g_aw_state = 4;
        logf("arena-world: DEAD (HP 0), block %08x, arena-tile local %s%.1f %.1f %.1f", at, have ? "" : "(none) ", l[0], l[1], l[2]);
        return;
    }
    float above[3] = {ARENA_PLATE[0], ARENA_PLATE[1] + ARENA_HOLD_M, ARENA_PLATE[2]};
    if (g_aw_state == 0) {
        logf("arena-world: start: block %08x, position %.1f %.1f %.1f, HP %d", at, p[0], p[1], p[2], hp);
        if (aw_put(me, above, "held above the plate")) g_aw_state = 1, g_aw_since = GetTickCount();
        return;
    }
    if (g_aw_state == 1) {
        float from[3], down[3] = {0, -ARENA_HOLD_M - 30, 0}, hl[3];
        int r = aw_world(above, from) ? aw_ray(from, down, hit, &id) : -2;
        float hy = r == 1 && aw_local(hit, hl) ? hl[1] : -1e9f;
        char loaded[200];
        aw_loaded(loaded, sizeof loaded);
        logf("arena-world: waiting %.1f s: block %08x position %.1f %.1f %.1f, ray down at the plate: %s %.2f (id %08x); loaded:%s",
             (GetTickCount() - g_aw_since) / 1000.0, at, p[0], p[1], p[2], r == 1 ? "hit, arena-tile y" : r == 0 ? "nothing" : r == -1 ? "no physics" : "no frame",
             hy, r == 1 ? id : 0, loaded);
        if (hy > ARENA_PLATE[1] - 1 && hy < ARENA_PLATE[1] + 3) {
            float on[3] = {ARENA_PLATE[0], hy + 2, ARENA_PLATE[2]};
            if (aw_put(me, on, "on the plate")) g_aw_state = 2, g_aw_since = GetTickCount();
            return;
        }
        float w[3];
        if (aw_world(above, w) && p[1] < w[1] - 5) aw_put(me, above, "held again (never in free fall)");
        return;
    }
    // on the tile
    if (have && l[1] < ARENA_PLATE[1] - ARENA_KILL_M) {
        logf("arena-world: off the tile: arena-tile local %.1f %.1f %.1f, %.1f m below the plate", l[0], l[1], l[2], ARENA_PLATE[1] - l[1]);
        aw_kill(me, "off the tile");
        g_aw_next = GetTickCount() + 200;
        return;
    }
    float up[3] = {p[0], p[1] + 1, p[2]}, down[3] = {0, -60, 0};
    int g = aw_ray(up, down, hit, &id);
    float dx = l[0] - ARENA_PLATE[0], dz = l[2] - ARENA_PLATE[2];
    logf("arena-world: %3lu s block %08x HP %d downed %u | arena-tile local %s%.1f %.1f %.1f (%.1f m from the plate's middle, %.1f m above it) | ground "
         "%s %.2f m below the feet (id %08x)",
         (GetTickCount() - g_aw_since) / 1000, at, hp, (unsigned char)me[0x710], have ? "" : "(none) ", l[0], l[1], l[2], __builtin_sqrtf(dx * dx + dz * dz),
         l[1] - ARENA_PLATE[1], g == 1 ? "hit" : g == 0 ? "NONE in 60 m" : "no physics", g == 1 ? p[1] - hit[1] : 0, g == 1 ? id : 0);
    static DWORD loaded_next;
    if ((int)(GetTickCount() - loaded_next) >= 0) {
        char loaded[200];
        aw_loaded(loaded, sizeof loaded);
        loaded_next = GetTickCount() + 10000, logf("arena-world: field tiles loaded:%s", loaded);
    }
}

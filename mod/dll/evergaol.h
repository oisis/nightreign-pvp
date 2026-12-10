// evergaol-test (measurement, analysis 18): 30 s into an own expedition the player is put on the evergaol the launcher
// copied onto the sea tile m60_46_38 (build_evergaol_test: the bowl plate AEG001_169 with its own collision, its middle
// at (0, EG_PLATE_Y, 0) of the tile, and the seal AEG099_170). The tile's block id gets the variant the game would load
// (0x1406ab7a0, mode 0, as the loader). The way in is the day flow's (df_arena_load): the world manager's load queue
// 0x140639760, as the death restart, which puts the player at the queued position of that block at once; he is held
// EG_HOLD_Y above the tile's origin (setter 0x1403daa70, no-fall-damage SpEffect 90071613) until the load is done and a
// ray down at the middle meets the plate, then put 2 m above that hit. Then every second for EG_LOG_S: block, position
// (getter 0x3d0fd0), HP, the ground under him (a ray 50 m down) and the nearest hit in 8 directions at 1 m over his feet
// (walls), and what the sea does: below y 0 for 10 s and still alive, he is put back on the plate (logged).
#define EG_TILE     0x3c2e2600u  // m60_46_38_00
#define EG_PLATE_Y  1.0f         // launcher EG_Y
#define EG_HOLD_Y   30.0f
#define EG_START_MS 30000
#define EG_LOG_S    180
static int g_eg_state;  // 0 idle, 1 waiting for the load / the plate, 2 measuring, 3 over
static unsigned g_eg_block;
static DWORD g_eg_since, g_eg_next, g_eg_wet;
// Ray from l (block-local) by d in block b's frame: 1 and the hit (block-local) and its id, 0 nothing hit, -1 no physics.
// As hub_rocks_check: 0x140631530 block-local -> physics frame, 0x140dac580 the cast, 0x140631740 back.
static int eg_ray(unsigned b, const float l[3], const float d[3], float hit[3], unsigned *id) {
    char *pa = *(char **)(g_base + RVA_PLAY_AREA_PTR), *pw = *(char **)(g_base + 0x3c1e028);
    pw = pw && !IsBadReadPtr(pw + 0x98, 8) ? *(char **)(pw + 0x98) : NULL;
    if (!pw) return -1;
    _Alignas(16) float local[4] = {l[0], l[1], l[2], 0}, from[4], by[4] = {d[0], d[1], d[2], 0}, at[4], nrm[4], hw[4], hh[4];
    if (!((unsigned char (*)(float *, float *, unsigned *))(g_base + 0x631530))(from, local, &b)) return -1;
    from[3] = 0;
    unsigned other = 0;
    *id = 0xffffff, at[1] = 1e30f;
    ((void *(*)(char *, unsigned *, unsigned, float *, float *, float *, float *, unsigned *))(g_base + 0xdac580))(
        pw, id, pa ? *(unsigned *)(pa + 0x328) : 0, from, by, at, nrm, &other);
    if (at[1] >= 1e29f) return 0;
    hw[0] = at[0], hw[1] = at[1], hw[2] = at[2], hw[3] = 0;
    if (!((unsigned char (*)(float *, float *, unsigned *))(g_base + 0x631740))(hh, hw, &b)) return -1;
    hit[0] = hh[0], hit[1] = hh[1], hit[2] = hh[2];
    return 1;
}
static void eg_put(char *me, float y, const char *why) {
    _Alignas(16) float pos[4] = {0.0f, y, 0.0f, 1.0f}, rot[4];
    memcpy(rot, g_base + 0x46a9490, 16);  // the default rotation, as the queue's
    ((void (*)(void *, int, unsigned char))(g_base + RVA_ADD_SPEFFECT))(me, 90071613, 0);
    ((void (*)(char *, float *, float *))(g_base + 0x3daa70))(me, pos, rot);
    logf("evergaol-test: put at 0 %.1f 0 of block %08x (%s)", y, g_eg_block, why);
}
static void eg_begin(char *me) {
    char *mgr = *(char **)(g_base + 0x3c123f8);
    unsigned id = EG_TILE, b;
    ((unsigned *(*)(unsigned *, unsigned *, unsigned long long))(g_base + 0x6ab7a0))(&b, &id, 0);
    g_eg_block = b;
    if (!mgr) return (void)(g_eg_state = 3, logf("evergaol-test: no world manager, not started"));
    int loaded = ((char (*)(char *, unsigned *))(g_base + 0x639150))(mgr, &b) != 0;
    b = g_eg_block;
    _Alignas(16) float pos[4] = {0.0f, EG_HOLD_Y, 0.0f, 1.0f};
    ((void (*)(char *, unsigned *, void *, void *))(g_base + 0x639760))(mgr, &b, pos, (void *)(g_base + 0x46a9490));
    ((void (*)(void *, int, unsigned char))(g_base + RVA_ADD_SPEFFECT))(me, 90071613, 0);
    g_eg_state = 1, g_eg_since = GetTickCount(), g_eg_next = 0;
    logf("evergaol-test: block %08x (variant %u, %s): load queued at 0 %.0f 0 as the death restart does; player block %08x, HP %d",
         g_eg_block, g_eg_block >> 4 & 0xf, loaded ? "already loaded" : "not loaded", EG_HOLD_Y, *(unsigned *)(me + CHR_BLOCK_ID), df_hp(me));
}
static void eg_wait(char *me) {
    unsigned at = *(unsigned *)(me + CHR_BLOCK_ID), id;
    int pending = df_load_pending();
    float from[3] = {0, EG_HOLD_Y, 0}, down[3] = {0, -EG_HOLD_Y - 30, 0}, hit[3] = {0, 0, 0};
    int r = !pending && at == g_eg_block ? eg_ray(at, from, down, hit, &id) : -2;
    if (r == 1 && hit[1] > EG_PLATE_Y - 1 && hit[1] < EG_PLATE_Y + 3) {
        logf("evergaol-test: plate found %.1f s after the queue: ground at the middle y %.2f (id %08x)", (GetTickCount() - g_eg_since) / 1000.0, hit[1], id);
        eg_put(me, hit[1] + 2, "on the plate");
        g_eg_state = 2, g_eg_since = GetTickCount(), g_eg_wet = 0;
        return;
    }
    if (GetTickCount() - g_eg_since > 60000) {
        logf("evergaol-test: no plate 60 s after the queue (load %s, block %08x): measuring where he is", pending ? "pending" : "done", at);
        g_eg_state = 2, g_eg_since = GetTickCount(), g_eg_wet = 0;
        return;
    }
    float p[3];
    int have = df_chr_pos(me, p);
    logf("evergaol-test: waiting: load %s, player block %08x, position %.1f %.1f %.1f, ray down at the middle: %s %.2f (id %08x)", pending ? "pending" : "done",
         at, have ? p[0] : 0, have ? p[1] : 0, have ? p[2] : 0, r == 1 ? "hit at y" : r == 0 ? "nothing" : r == -1 ? "no physics" : "not cast", hit[1],
         r >= 0 ? id : 0);
    if (at == g_eg_block && have && p[1] < EG_HOLD_Y - 10) eg_put(me, EG_HOLD_Y, "held until the plate is there");
}
static void eg_measure(char *me) {
    unsigned at = *(unsigned *)(me + CHR_BLOCK_ID), id;
    float p[3], hit[3];
    if (!df_chr_pos(me, p)) return;
    int hp = df_hp(me);
    float up[3] = {p[0], p[1] + 1, p[2]}, down[3] = {0, -50, 0};
    int g = eg_ray(at, up, down, hit, &id);
    char walls[160];
    int n = 0;
    for (int k = 0; k < 8; k++) {
        static const float D[8][2] = {{1, 0}, {.7071f, .7071f}, {0, 1}, {-.7071f, .7071f}, {-1, 0}, {-.7071f, -.7071f}, {0, -1}, {.7071f, -.7071f}};
        float by[3] = {D[k][0] * 40, 0, D[k][1] * 40}, h[3];
        unsigned wid;
        int w = eg_ray(at, up, by, h, &wid);
        float dx = h[0] - up[0], dz = h[2] - up[2];
        if (w == 1) n += snprintf(walls + n, sizeof walls - n, " %.1f", __builtin_sqrtf(dx * dx + dz * dz));
        else n += snprintf(walls + n, sizeof walls - n, " -");
        if (n >= (int)sizeof walls) n = sizeof walls - 1;
    }
    logf("evergaol-test: %3lu s block %08x position %.2f %.2f %.2f HP %d downed %u | ground %s %.2f (id %08x, %.2f below the feet) | walls at 1 m "
         "(+x, +x+z, +z, -x+z, -x, -x-z, -z, +x-z; m, '-' none in 40 m):%s",
         (GetTickCount() - g_eg_since) / 1000, at, p[0], p[1], p[2], hp, (unsigned char)me[0x710], g == 1 ? "y" : g == 0 ? "none in 50 m" : "no physics",
         g == 1 ? hit[1] : 0, g == 1 ? id : 0, g == 1 ? p[1] - hit[1] : 0, walls);
    if (p[1] < 0 && !g_eg_wet) g_eg_wet = GetTickCount() | 1, logf("evergaol-test: below the sea surface (y %.2f < 0), HP %d", p[1], hp);
    if (p[1] >= 0 && g_eg_wet) g_eg_wet = 0, logf("evergaol-test: above the sea surface again (y %.2f), HP %d", p[1], hp);
    if (hp == 0) return (void)(g_eg_state = 3, logf("evergaol-test: DEAD (HP 0) at %.2f %.2f %.2f, block %08x%s", p[0], p[1], p[2], at, g_eg_wet ? ", in the sea" : ""));
    if (g_eg_wet && GetTickCount() - g_eg_wet > 10000 && at == g_eg_block) {
        logf("evergaol-test: 10 s below the sea surface and alive (HP %d): the sea does not kill here", hp);
        g_eg_wet = 0, eg_put(me, EG_PLATE_Y + 3, "back on the plate");
    }
    if (GetTickCount() - g_eg_since > EG_LOG_S * 1000u) g_eg_state = 3, logf("evergaol-test: measurement over (%d s)", EG_LOG_S);
}
static void evergaol_test_frame(DWORD expedition_start) {
    static DWORD for_start;
    if (!setting(S_EVERGAOL_TEST) || !expedition_start) return;
    char *me = local_player();
    if (!me || IsBadReadPtr(me, 0x740)) return;
    if (for_start != expedition_start) {
        if (GetTickCount() - expedition_start < EG_START_MS) return;
        for_start = expedition_start, g_eg_state = 0;
        eg_begin(me);
        return;
    }
    if (g_eg_state == 0 || g_eg_state == 3 || (int)(GetTickCount() - g_eg_next) < 0) return;
    g_eg_next = GetTickCount() + (g_eg_state == 1 ? 500 : 1000);
    if (g_eg_state == 1) eg_wait(me);
    else eg_measure(me);
}

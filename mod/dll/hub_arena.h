// Hub join measurement (test settings, all off by default; analysis/16-arena-wybrzeze.md, variant a): can a second player
// join a host's session in the Roundtable Hold (m10_00_00_00, block 0a000000) and meet him on the Shore?
//  hub-host: in the hub (controller idle), the host makes its session as in the field (host_test_create, lobby_mark) and
//    publishes it under HUB_PROTO, so only a hub-join search takes it. Run 55/46 established that the host's sync step Host
//    (0x140dcdc60) answers a joiner's HostInitInfo request (0x51, subtype 0) only while 0x14068b5e0() is true (a field
//    map, or a small map with 0x143c12c02 set), which is false in the hub: the joiner waited 30 s and left. Under hub-host
//    that call site (0x140dcdf8a, the path for a member with +0xea set, which our joiner is) answers true; the game's own
//    value is logged with every call. The admission (host_member_sync) also takes role 4, the hub session's role.
//  hub-join: the menu's Invasion searches for HUB_PROTO lobbies only and joins with our join code; the forced map load
//    targets block 0a000000 and keeps the hub's play mode (move_force); the "load went back to the hub" guard is off.
//    Once the world sync is through, the joiner is warped to the Shore point 10002208 with the game's warp (0x1405f1a00,
//    as day_flow.h's night boss warp).
//  hub-duel: with hub-join, the joiner keeps our team effect 90071610 (team 16) as an invader does; without it the
//    effect is not put on. Every hit by or on the local character is logged (can-hit / hit received).
//  hub-fire-test: in the hub, near the Shore, a ring of the fire ring's border effect 807011 around the point.
// Logged on both sides: "hub test:" one line per change of controller step / +0x108, play mode +0xd8/+0xd9 and
// +0xdc/+0xdd, lobby_state / role, sync step, block, SpEffects 9621 / 103400 / 90071610 of every player character;
// positions every 10 s. Session steps, slot states (0x1f), leaves (0xdf19c0) come from the existing logs.
#define HUB_SHORE 10002208  // LobbyMenuParam 1080 "Shore": the beach's travel point (MSB 24.0 -8.4 -35.1)
enum { ARENA_OFF, ARENA_SEARCH, ARENA_HOST, ARENA_SWITCH, ARENA_DUEL };  // g_arena

static int hub_here(void) {  // 1 our character is in the hub, 0 elsewhere, -1 no character (a load)
    char *me = local_player();
    if (!me || IsBadReadPtr(me, 0xa0)) return -1;
    return (*(unsigned *)(me + CHR_BLOCK_ID) >> 24) == (HUB_BLOCK >> 24);
}

// HostInitInfo gate (call 0x140dcdf8a in the Host sync step, bool 0x14068b5e0(void)).
static unsigned long long hub_init_gate_hook(void) {
    unsigned long long r = ((unsigned long long (*)(void))(g_base + 0x68b5e0))();
    int forced = !(r & 0xff) && g_hub_hosting;
    static DWORD next;
    if ((int)(GetTickCount() - next) >= 0) {  // a request is asked every frame until answered: once a second
        next = GetTickCount() + 1000;
        char *pa = *(char **)(g_base + 0x3c13158);
        logf("hub test (host): HostInitInfo gate 0x14068b5e0 -> %u (byte 0x143c12c02 %u, play area +0x140 %d +0x144 %d): %s",
             (unsigned)(r & 0xff), *(unsigned char *)(g_base + 0x3c12c02), pa ? (unsigned char)pa[0x140] : -1,
             pa ? (unsigned char)pa[0x144] : -1, forced ? "answered as true (hub-host)" : "the game's own value");
    }
    return forced ? (r & ~0xffull) | 1 : r;
}

// The same Host step's other path (0x140dcdfda, a member with +0xea == 0): the answer goes only while the byte
// 0x143c12c02 is set (cmp + je 0x140dce500). 0.4.0's two-player test: both joiners showed +0xea 0 at the host
// ("host test: member 1 ... ea 0"), no gate line above was ever written, and each joiner left after the 30 s
// HostInitInfo timeout. While we host in the hub, that je goes to a stub that answers (the game's own r8 = 0 path).
// Tried at the start and then once a second for 2 minutes (the session code can still be rewritten at the start, see
// hooks_retry).
static volatile int g_hub_gate_forced;
static int g_hub_gate2_ok, g_hub_gate2_tries;
static void hub_init_gate2_install(void) {
    static const unsigned char want[13] = {0x80, 0x3d, 0x21, 0x4c, 0xe4, 0x02, 0x00, 0x0f, 0x84, 0x19, 0x05, 0x00, 0x00};
    unsigned char *site = (unsigned char *)g_base + 0xdcdfda;
    if (g_hub_gate2_ok || g_hub_gate2_tries > 120) return;
    if (memcmp(site, want, sizeof want)) {
        if (!g_hub_gate2_tries++ || g_hub_gate2_tries > 120)
            logf("hub session (host): HostInitInfo gate (+0xea 0) at dcdfda not as expected (%02x %02x %02x), %s", site[0], site[7], site[8],
                 g_hub_gate2_tries > 120 ? "NOT hooked" : "tried again for 2 minutes");
        return;
    }
    unsigned char *stub = near_alloc(64), *at = stub;
    g_hub_gate2_ok = 1;
    if (!stub) return (void)logf("hub session (host): HostInitInfo gate (+0xea 0): no room for a stub, NOT hooked");
    void *hosting = &g_hub_hosting, *forced = (void *)&g_hub_gate_forced, *skip = g_base + 0xdce500, *answer = g_base + 0xdcdfe7;
    *at++ = 0x48, *at++ = 0xb8, memcpy(at, &hosting, 8), at += 8;  // mov rax, &g_hub_hosting
    *at++ = 0x83, *at++ = 0x38, *at++ = 0x00;                      // cmp dword [rax], 0
    *at++ = 0x75, *at++ = 0x0c;                                    // jne answer
    *at++ = 0x48, *at++ = 0xb8, memcpy(at, &skip, 8), at += 8;     // mov rax, 0x140dce500 (the game's skip)
    *at++ = 0xff, *at++ = 0xe0;                                    // jmp rax
    *at++ = 0x48, *at++ = 0xb8, memcpy(at, &forced, 8), at += 8;   // answer: mov rax, &g_hub_gate_forced
    *at++ = 0xff, *at++ = 0x00;                                    // inc dword [rax]
    *at++ = 0x48, *at++ = 0xb8, memcpy(at, &answer, 8), at += 8;   // mov rax, 0x140dcdfe7 (the answer)
    *at++ = 0xff, *at++ = 0xe0;                                    // jmp rax
    if (patch_rel32(site + 9, site + 13, stub)) logf("hub session (host): HostInitInfo gate (+0xea 0): hooked (dcdfe1)");
}
static void hub_gate_log(void) {  // once a second while answers are forced
    static int told;
    static DWORD next;
    if (g_hub_gate_forced == told || (int)(GetTickCount() - next) < 0) return;
    next = GetTickCount() + 1000;
    logf("hub session (host): HostInitInfo answered for a member with +0xea 0 (byte 0x143c12c02 %u; %d times so far)",
         *(unsigned char *)(g_base + 0x3c12c02), g_hub_gate_forced);
    told = g_hub_gate_forced;
}

static void hub_host_frame(int step, int here) {
    static int was_here;
    if (here >= 0) was_here = here;  // a load keeps the last answer
    int want = hub_host_mode() && step == QM_STEP_NONE && was_here && !g_searching && !g_party && g_join != 4;
    if (!want) {
        if (!g_hub_hosting) return;
        g_hub_hosting = 0;
        logf("hub test (host): hub session ends (step %s, in the hub %d, searching %d, party %d)", STEP_NAMES[step], was_here, g_searching, g_party);
        if (host_test_leave()) g_stop_pending = GetTickCount();
        else if (g_network_on && !g_searching) set_network(0);
        g_lobby = 0;
        return;
    }
    if (!g_hub_hosting) {
        g_hub_hosting = 1;
        host_test_start();
        g_host_test = 1;  // whatever the menu's last choice was
        if (g_stop_pending) finish_pending_stop(1);
        if (!g_network_on) set_network(1);
        logf("hub test (host): in the Roundtable Hold: opening a session for hub-join (network %s)", g_network_on ? "up" : "NOT up");
        play_state_log("hub test (host)");
    }
    if (g_host_test == 1) host_test_create();
    if (g_host_test == 3) {
        static DWORD told;
        if (GetTickCount() - told > 10000) told = GetTickCount(), logf("hub test (host): a session already existed, none made");
    }
    if (g_host_test == 2) lobby_mark(), lobby_position();
}

static void hub_watch(int step) {
    static char last[600];
    static DWORD pos_next;
    char line[600];
    char *sm = *(char **)(g_base + RVA_SESSION_MAN_PTR), *pd = *(char **)(g_base + 0x3c078d0), *me = local_player();
    char *sync = sm ? *(char **)(sm + SM_INIT_SYNC) : NULL;
    if (sync && IsBadReadPtr(sync, 0xe8)) sync = NULL;
    if (me && IsBadReadPtr(me, 0xa0)) me = NULL;
    int at = snprintf(line, sizeof line, "controller step %d +0x108 %d | play mode %d (req %d) +dc %d (req %d) | lobby_state %d role %d sync step %d | "
                      "block %08x | us: 9621 %d 103400 %d 90071610 %d", step, g_qm_ctrl ? (unsigned char)g_qm_ctrl[0x108] : -1,
                      pd ? (unsigned char)pd[0xd8] : -1, pd ? (unsigned char)pd[0xd9] : -1, pd ? (unsigned char)pd[0xdc] : -1,
                      pd ? (unsigned char)pd[0xdd] : -1, sm ? (int)*(unsigned *)(sm + SM_LOBBY_STATE) : -1, sm ? *(int *)(sm + 0x10) : -1,
                      sync ? *(int *)(sync + INIT_SYNC_STEP) : -1, me ? *(unsigned *)(me + CHR_BLOCK_ID) : 0, me ? speffect_on(me, 9621) : -1,
                      me ? speffect_on(me, 103400) : -1, me ? speffect_on(me, TEAM_TEST_SPEFFECT) : -1);
    char *wcm = *(char **)(g_base + RVA_WORLD_CHR_MAN), *other[8];
    void **set = wcm ? (void **)(wcm + 0x9a40) : NULL;
    int n = 0;
    if (set && !IsBadReadPtr(set, 8) && !IsBadReadPtr(*(void ***)set, 16)) {
        void **vt = *(void ***)set;
        int count = ((int (*)(void *))vt[0])(set);
        for (int k = 0; k < count && k < 8; k++) {
            char *c = ((char *(*)(void *, unsigned long long))vt[1])(set, (unsigned long long)k);
            if (!c || c == me || IsBadReadPtr(c, 0x200)) continue;
            other[n++] = c;
            at += snprintf(line + at, sizeof line - at, " | other %d: base team %u 9621 %d 103400 %d 90071610 %d", k,
                           (unsigned char)c[CHR_BASE_TEAM], speffect_on(c, 9621), speffect_on(c, 103400), speffect_on(c, TEAM_TEST_SPEFFECT));
        }
    }
    if (strcmp(line, last)) snprintf(last, sizeof last, "%s", line), logf("hub test: %s", line);
    if ((int)(GetTickCount() - pos_next) < 0) return;
    pos_next = GetTickCount() + 10000;
    float p[3], q[3];
    if (!me || !df_chr_pos(me, p)) return;
    at = snprintf(line, sizeof line, "us %.1f %.1f %.1f", p[0], p[1], p[2]);
    for (int i = 0; i < n; i++)
        if (df_chr_pos(other[i], q))
            at += snprintf(line + at, sizeof line - at, " | other %.1f %.1f %.1f (%.1f m)", q[0], q[1], q[2],
                           __builtin_sqrtf((q[0] - p[0]) * (q[0] - p[0]) + (q[1] - p[1]) * (q[1] - p[1]) + (q[2] - p[2]) * (q[2] - p[2])));
    logf("hub test: positions: %s", line);
}

// The joiner, once in the host's world (sync at StartIngame or later): the game's warp to the Shore point, as df_warp.
static void hub_join_frame(int here) {
    static DWORD done_for, tries_for, next;
    static int tries;
    if (!setting(S_HUB_JOIN) || g_join != 4 || !g_enter_world || done_for == g_enter_tick || here != 1) return;
    if (tries_for != g_enter_tick) tries_for = g_enter_tick, tries = 0, next = GetTickCount() + 3000;  // 3 s after the arrival
    if ((int)(GetTickCount() - next) < 0) return;
    next = GetTickCount() + 2000;
    char *me = local_player();
    int who = 10000, dest = HUB_SHORE, known = df_point_known(dest);
    float before[3] = {0, 0, 0};
    int had = me && df_chr_pos(me, before);
    unsigned char got = known ? (unsigned char)((unsigned long long (*)(int *, int *, char))(g_base + 0x5f1a00))(&who, &dest, 1) : 0;
    logf("hub test (joiner): warp to the Shore (point %d): point %s, %s; before: %s%.1f %.1f %.1f (try %d)", dest,
         known ? "known" : "not in the point manager", got ? "done" : "not done", had ? "" : "(none) ", before[0], before[1], before[2], tries + 1);
    if (got || ++tries >= 10) done_for = g_enter_tick;
}

// Fire ring (hub-fire-test). The game's border (0x140694580, every frame of the circle update): each border segment
// is a node of the map at play area +0x358 with its own timer (node +0x30, seconds). While the player is near, a
// segment whose timer is below 0 gets a new random timer between play area +0x338 and +0x33c (0x140f56200) and a NEW
// effect 807011: 0x140edce20(effect manager *(0x143c2a098), &ref, &id, *(0x1439b5e90) + 0x10), placed with
// 0x140ed60c0(&ref, 4x4 matrix, translation in [12..14]), its reference dropped at once (0x14069517a..0x1406951d2);
// otherwise the timer runs down by the frame time. So 807011 is a one-shot: the border stays visible because every
// segment is spawned again and again, the new one over the fading one. (dev.88: our "over" test read every effect as
// over 14 ms after the draw, and the flames faded.) The same here: 24 segments, each with its own timer; the interval
// is hub-fire-renew-ms when set, else the play area's own +0x338..+0x33c when they read as seconds (0.05..30), else
// 2000 ms. Old effects are never stopped: they end by themselves, as the game's do.
// Coordinates: the frame the effects, the point getter and the player's getter use moves with the player (dev.86);
// 0x140631530(out, local, &block) turns the hub block's own (MSB) frame into it (for the hub: plus the block's origin,
// 0x140683000 -> 0x140677d00). The centre is the Shore point's MSB position plus the offset, turned into the current
// frame for every spawn. Offsets: the owner's (dx 50, dy -5, dz -40, metres in the hub's x / y / z) unless
// hub-fire-dx / -dy / -dz in the DLL's test-settings.toml say otherwise; read every 2 s with hub-fire-renew-ms.
// Measurement: one effect (segment 0's newest) is kept with our reference until segment 0 spawns again; its reference
// count (+8) and 0x142330da0(+0x90) are logged when they change, with the time since its spawn.
#define RING_POINTS 24
#define RING_RADIUS 16.0f
static const float SHORE_MSB[3] = {24.0f, -8.4f, -35.1f};  // MSB of m10_00_00_00, region 10002208 (analysis/16)
static const float RING_OFFSET[3] = {50.0f, -8.5f, -35.0f};  // the owner's after the dev.89 run (dx, dy, dz)
#define RING_CENTRE_X (24.0f + 50.0f)  // the built-in centre in the hub frame (the launcher's ROCK_CX / ROCK_CZ)
#define RING_CENTRE_Z (-35.1f - 35.0f)
// Ground (owner, dev.89: the ground slopes, the south edge 2 m too high, the north 1 m too low). The game's border puts
// each flame on the ground with a ray straight down per segment (0x140695099..0x1406950b5): 0x140dac580(physics world
// *(*(0x143c1e028) + 0x98), u32 *hit (0xffffff when nothing is hit), u32 filter (play area +0x328), float4 *start,
// float4 *delta, float4 *hit position, float4 *normal, u32 *other); the hit position goes into the effect's matrix
// (0x14068e3d0). The same here: from RING_RAY_UP m above the planned height, RING_RAY_DOWN m down; the flame stands at
// the hit plus hub-fire-lift (m, default 0). No hit: the planned height (Shore + dy) as before.
#define RING_RAY_UP   10.0f
#define RING_RAY_DOWN 30.0f
// Height (owner, dev.90: "taller"): a scale in the matrix showed nothing (dev.91; 0x140ed60c0 copies the matrix as it is
// into a CS::CSFD4LocationMtx44Entity, the effect evidently drops the scale), so it is gone; hub-fire-layers stacks more
// flames per segment, hub-fire-layer-step m apart (built in 0 now). Density (owner, dev.91): hub-fire-rings concentric
// rings (built in 2), each hub-fire-ring-gap m further out (0.5; the inner one keeps RING_RADIUS, the arena does not
// shrink), every other ring turned by half a segment so the flames interleave; hub-fire-segments flames per ring
// (built in 24, 8..96). Each flame has its own timer and ground ray, as before.
#define RING_MAX_RINGS 4
#define RING_MAX_SEGS  96
typedef struct {
    float off[3], lift, renew_ms, step, gap;
    int layers, rings, segs;
} ring_cfg;
static float cfg_num(const char *t, size_t n, const char *key, float def, float lo, float hi) {
    char v[64];
    float x = settings_text(t, n, key, v, sizeof v) && *v ? (float)atof(v) : def;
    return x >= lo && x <= hi ? x : def;
}
static void hub_fire_read(ring_cfg *r) {
    static const char *const key[3] = {"hub-fire-dx", "hub-fire-dy", "hub-fire-dz"};
    char path[MAX_PATH], text[4096];
    next_to_dll(path, sizeof path, "test-settings.toml");
    FILE *f = fopen(path, "rb");
    size_t n = f ? fread(text, 1, sizeof text, f) : 0;
    if (f) fclose(f);
    memset(r, 0, sizeof *r);
    for (int i = 0; i < 3; i++) r->off[i] = cfg_num(text, n, key[i], RING_OFFSET[i], -200, 200);
    r->lift = cfg_num(text, n, "hub-fire-lift", 0, -20, 20);
    r->renew_ms = cfg_num(text, n, "hub-fire-renew-ms", 0, 50, 30000);  // 0: not set
    r->layers = (int)cfg_num(text, n, "hub-fire-layers", 0, 0, 5);
    r->step = cfg_num(text, n, "hub-fire-layer-step", 1.5f, 0, 10);
    r->rings = (int)cfg_num(text, n, "hub-fire-rings", 2, 1, RING_MAX_RINGS);
    r->gap = cfg_num(text, n, "hub-fire-ring-gap", 0.5f, 0, 10);
    r->segs = (int)cfg_num(text, n, "hub-fire-segments", RING_POINTS, 8, RING_MAX_SEGS);
}
static void sincos_(double a, double *s, double *c) {  // |a| <= pi: Taylor series, no libm
    double x2 = a * a, ts = a, tc = 1;
    *s = 0, *c = 0;
    for (int k = 1; k < 30; k += 2) *s += ts, ts *= -x2 / ((k + 1) * (k + 2));
    for (int k = 0; k < 30; k += 2) *c += tc, tc *= -x2 / ((k + 1) * (k + 2));
}
static void hub_fire_frame(int here) {
    static ring_cfg cfg;
    static float timer[RING_MAX_RINGS * RING_MAX_SEGS], hit_lo, hit_hi;
    static int rate_spawns;
    static DWORD rate_since;
    static int hits, misses;
    static DWORD next_read, last_tick, kept_at, next_sum;
    static void *kept;
    static int kept_r = -9, kept_t = -9, spawns, on;
    static unsigned rnd = 12345;
    if (!setting(S_HUB_FIRE_TEST) && g_arena != ARENA_DUEL) here = 0;  // the ring: in a duel only (owner), or the test setting
    if (here != 1) {
        if (kept) ((void (*)(void **))(g_base + 0x2577b0))(&kept);
        if (on) on = 0, logf("hub fire test: %s: ring off (%d effects spawned)", here == 0 ? "left the hub" : "no character (a load)", spawns);
        return;
    }
    DWORD now = GetTickCount();
    int diag = setting(S_HUB_FIRE_TEST) || g_debug_log;  // the measurements and the live settings: test / debug log only
    float dt = on ? (now - last_tick) / 1000.0f : 0;
    last_tick = now;
    char *pa = *(char **)(g_base + 0x3c13158);
    float gmin = pa ? *(float *)(pa + 0x338) : -1, gmax = pa ? *(float *)(pa + 0x33c) : -1;
    int game_ok = gmin >= 0.05f && gmax >= gmin && gmax <= 30;
    if (!on || (diag && (int)(now - next_read) >= 0)) {
        ring_cfg r;
        hub_fire_read(&r);
        next_read = now + 2000;
        if (!on || memcmp(&r, &cfg, sizeof r)) {
            if (on && (r.rings != cfg.rings || r.segs != cfg.segs)) memset(timer, 0, sizeof timer);  // a new layout: all at once
            cfg = r;
            logf("hub fire test: %s: offset %.1f %.1f %.1f from the Shore point, lift %.1f over the ground; %d ring(s) %.1f m apart from %.0f m, %d flames "
                 "each, %d extra layer(s) %.1f m apart (%d flames in all); renewal %s (play area +0x338 %.3f +0x33c %.3f, ray filter +0x328 %u)",
                 on ? "settings changed" : "ring on", cfg.off[0], cfg.off[1], cfg.off[2], cfg.lift, cfg.rings, cfg.gap, RING_RADIUS, cfg.segs, cfg.layers,
                 cfg.step, cfg.rings * cfg.segs * (cfg.layers + 1),
                 cfg.renew_ms ? "hub-fire-renew-ms" : game_ok ? "the play area's own range" : "2000 ms (built in)", gmin, gmax, pa ? *(unsigned *)(pa + 0x328) : 0);
        }
        if (!on) on = 1, spawns = 0, rate_spawns = 0, rate_since = now, memset(timer, 0, sizeof timer);
    }
    if (kept) {  // the measurement effect
        int r = *(int *)((char *)kept + 8), t = (int)(((unsigned long long (*)(char *))(g_base + 0x2330da0))((char *)kept + 0x90) & 0xff);
        if (r != kept_r || t != kept_t)
            logf("hub fire test: kept effect %lu ms after its spawn: references %d, over-test %d", now - kept_at, r, t), kept_r = r, kept_t = t;
    }
    unsigned block = HUB_BLOCK;
    float local[3] = {SHORE_MSB[0] + cfg.off[0], SHORE_MSB[1] + cfg.off[1], SHORE_MSB[2] + cfg.off[2]};
    _Alignas(16) float c[4];
    char *mgr = *(char **)(g_base + 0x3c2a098), *extra = *(char **)(g_base + 0x39b5e90);
    if (!mgr || !extra || !((unsigned char (*)(float *, float *, unsigned *))(g_base + 0x631530))(c, local, &block)) return;
    double step_s, step_c, half_s, half_c;
    sincos_(6.283185307179586 / cfg.segs, &step_s, &step_c);
    sincos_(3.141592653589793 / cfg.segs, &half_s, &half_c);
    for (int ring = 0; ring < cfg.rings; ring++) {
    float radius = RING_RADIUS + ring * cfg.gap;
    double cs = ring & 1 ? half_c : 1, sn = ring & 1 ? half_s : 0;  // every other ring half a segment on
    for (int j = 0; j < cfg.segs; j++) {
        int i = ring * RING_MAX_SEGS + j;
        if ((timer[i] -= dt) < 0) {
            rnd = rnd * 1103515245u + 12345u;
            float u = (rnd >> 8 & 0xffff) / 65535.0f;
            timer[i] = cfg.renew_ms ? cfg.renew_ms / 1000 : game_ok ? gmin + (gmax - gmin) * u : 2.0f;
            _Alignas(16) float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            m[12] = c[0] + radius * (float)cs, m[13] = c[1], m[14] = c[2] + radius * (float)sn;
            char *pw = *(char **)(g_base + 0x3c1e028);
            pw = pw && !IsBadReadPtr(pw + 0x98, 8) ? *(char **)(pw + 0x98) : NULL;
            if (pw && pa) {  // the game's ground ray
                _Alignas(16) float from[4] = {m[12], c[1] + RING_RAY_UP, m[14], 0}, by[4] = {0, -RING_RAY_UP - RING_RAY_DOWN, 0, 0}, at[4], nrm[4];
                unsigned hit = 0xffffff, other = 0;
                at[1] = 1e30f;
                ((void *(*)(char *, unsigned *, unsigned, float *, float *, float *, float *, unsigned *))(g_base + 0xdac580))(
                    pw, &hit, *(unsigned *)(pa + 0x328), from, by, at, nrm, &other);
                if (at[1] < 1e29f) {
                    m[13] = at[1] + cfg.lift, hits++;
                    float rel = at[1] - c[1];
                    if (hits == 1 || rel < hit_lo) hit_lo = rel;
                    if (hits == 1 || rel > hit_hi) hit_hi = rel;
                } else misses++;
            } else misses++;
            float ground = m[13];
            for (int k = 0; k <= cfg.layers; k++) {  // layer 0 on the ground, the others above it
                m[13] = ground + k * cfg.step;
                void *ref = NULL;
                unsigned id = 807011;
                ((void **(*)(char *, void **, unsigned *, char *))(g_base + 0xedce20))(mgr, &ref, &id, extra + 0x10);
                if (ref) ((void (*)(void **, float *))(g_base + 0xed60c0))(&ref, m), spawns++, rate_spawns++;
                if (diag && i == 0 && k == 0 && ref) {  // segment 0: keep the newest for the measurement
                    if (kept) ((void (*)(void **))(g_base + 0x2577b0))(&kept);
                    kept = ref, kept_at = now, kept_r = kept_t = -9;
                } else ((void (*)(void **))(g_base + 0x2577b0))(&ref);
            }
        }
        double t = cs * step_c - sn * step_s;
        sn = sn * step_c + cs * step_s, cs = t;
    }
    }
    if (diag && (int)(now - next_sum) >= 0) {
        next_sum = now + 30000;
        float p[3] = {0, 0, 0};
        char *me = local_player();
        int have = me && df_chr_pos(me, p);
        float secs = (now - rate_since) / 1000.0f;
        logf("hub fire test: cost: %.1f effects spawned per second over the last %.0f s (%d flames; how many are alive at once is not readable)",
             secs > 0 ? rate_spawns / secs : 0, secs, cfg.rings * cfg.segs * (cfg.layers + 1));
        rate_spawns = 0, rate_since = now;
        logf("hub fire test: %d effects spawned so far; centre hub-frame %.1f %.1f %.1f = now %.1f %.1f %.1f; us now %s%.1f %.1f %.1f; ground rays: %d hit "
             "(ground %.1f..%.1f m from the planned height), %d missed", spawns, local[0], local[1], local[2], c[0], c[1], c[2], have ? "" : "(none) ", p[0],
             p[1], p[2], hits, hit_lo, hit_hi, misses);
    }
}

// Rock probe (hub-rock-probe, measurement): which beach assets are rocks one can stand on. Every 0.5 s in the hub the
// game's ground ray (0x140dac580, as the ring) from 2 m above our feet, 10 m down; logged when the nearest asset changes or
// the ground moves by more than 0.3 m: our position and the hit in the hub's own frame (0x140631740), the ray's two id
// outputs (u32 *hit, u32 *other: what they name is not read, raw values), the normal, and the nearest assets of the hub
// MSB (m10_00_00_00, asset parts below y 0 within 40 m of the ring centre or 30 m of the Shore point: built-in table from
// analysis/gamefiles/map-nr/m10_00_00_00.msb, part positions +0x20).
typedef struct { const char *name; float x, y, z; } hub_asset;
static const hub_asset HUB_BEACH_ASSETS[] = {
    {"AEG574_205_3005", 71.86f, -17.80f, -77.00f},
    {"AEG574_782_7000", 31.42f, -10.17f, -25.05f},
    {"AEG574_050_1018", 19.33f, -14.01f, -47.35f},
    {"AEG574_206_3002", 83.20f, -17.23f, -59.33f},
    {"AEG574_050_1029", 29.63f, -16.67f, -48.15f},
    {"AEG574_050_1045", 57.62f, -26.20f, -78.88f},
    {"AEG574_232_3001", 67.88f, -18.47f, -87.82f},
    {"AEG574_192_1005", 81.82f, -19.56f, -51.49f},
    {"AEG099_065_9008", 67.38f, -15.10f, -50.74f},
    {"AEG574_051_1020", 13.99f, -19.38f, -53.45f},
    {"AEG574_192_1004", 55.32f, -18.38f, -60.71f},
    {"AEG574_056_1008", 96.04f, -21.63f, -69.14f},
    {"AEG574_051_1021", 28.97f, -21.96f, -56.73f},
    {"AEG574_736_3005", 86.76f, -20.20f, -50.54f},
    {"AEG574_192_1000", 10.02f, -18.41f, -54.21f},
    {"AEG574_186_1003", 29.82f, -15.98f, -58.33f},
    {"AEG574_192_1003", 98.87f, -21.62f, -64.25f},
    {"AEG574_056_1007", 91.46f, -21.82f, -89.53f},
    {"AEG574_056_1009", 92.94f, -21.62f, -52.07f},
    {"AEG574_233_3003", 33.24f, -15.13f, -59.62f},
    {"AEG574_234_3001", 32.33f, -16.79f, -60.04f},
    {"AEG574_050_1015", -0.79f, -10.04f, -44.04f},
    {"AEG574_770_7001", 19.10f, -2.13f, -8.91f},
    {"AEG574_205_3003", 46.73f, -15.87f, -65.28f},
    {"AEG574_779_7006", 43.88f, -11.69f, -15.64f},
    {"AEG574_051_1019", -0.50f, -16.93f, -48.33f},
    {"AEG574_734_3005", 48.08f, -17.29f, -83.93f},
    {"AEG574_206_3003", 38.92f, -15.68f, -60.50f},
    {"AEG574_056_1005", 77.74f, -21.57f, -99.88f},
    {"AEG574_777_7013", 91.72f, -19.36f, -37.98f},
    {"AEG574_205_3004", 40.81f, -18.20f, -86.55f},
    {"AEG574_232_3000", 91.31f, -19.04f, -35.44f},
};
static void hub_rock_probe(int here) {
    static DWORD next;
    static int last_near = -1;
    static float last_gy = 1e30f;
    if (!setting(S_HUB_ROCK_PROBE) || here != 1 || (int)(GetTickCount() - next) < 0) return;
    next = GetTickCount() + 500;
    char *me = local_player(), *pa = *(char **)(g_base + 0x3c13158), *pw = *(char **)(g_base + 0x3c1e028);
    pw = pw && !IsBadReadPtr(pw + 0x98, 8) ? *(char **)(pw + 0x98) : NULL;
    float p[3];
    if (!me || !df_chr_pos(me, p) || !pw) return;
    unsigned block = HUB_BLOCK;
    _Alignas(16) float w[4] = {p[0], p[1], p[2], 0}, h[4] = {0, 0, 0, 0}, from[4] = {p[0], p[1] + 2, p[2], 0}, by[4] = {0, -10, 0, 0}, at[4], nrm[4] = {0, 0, 0, 0},
                      hw[4], hh[4] = {0, 0, 0, 0};
    if (!((unsigned char (*)(float *, float *, unsigned *))(g_base + 0x631740))(h, w, &block)) return;
    unsigned hit = 0xffffff, other = 0;
    at[1] = 1e30f;
    ((void *(*)(char *, unsigned *, unsigned, float *, float *, float *, float *, unsigned *))(g_base + 0xdac580))(
        pw, &hit, pa ? *(unsigned *)(pa + 0x328) : 0, from, by, at, nrm, &other);
    int got = at[1] < 1e29f;
    if (got) hw[0] = at[0], hw[1] = at[1], hw[2] = at[2], hw[3] = 0, ((unsigned char (*)(float *, float *, unsigned *))(g_base + 0x631740))(hh, hw, &block);
    int n = sizeof HUB_BEACH_ASSETS / sizeof *HUB_BEACH_ASSETS, best[3] = {-1, -1, -1};
    float bd[3] = {1e30f, 1e30f, 1e30f};
    for (int i = 0; i < n; i++) {
        float dx = HUB_BEACH_ASSETS[i].x - h[0], dy = HUB_BEACH_ASSETS[i].y - h[1], dz = HUB_BEACH_ASSETS[i].z - h[2], d = dx * dx + dy * dy + dz * dz;
        for (int k = 0; k < 3; k++)
            if (d < bd[k]) {
                for (int j = 2; j > k; j--) bd[j] = bd[j - 1], best[j] = best[j - 1];
                bd[k] = d, best[k] = i;
                break;
            }
    }
    float gy = got ? hh[1] : -1e30f;
    if (best[0] == last_near && (gy - last_gy) * (gy - last_gy) <= 0.09f) return;
    last_near = best[0], last_gy = gy;
    char closest[300];
    int at_ = 0;
    for (int k = 0; k < 3 && best[k] >= 0; k++)
        at_ += snprintf(closest + at_, sizeof closest - at_, "%s%s %.1f m (its y %.1f)", k ? ", " : "", HUB_BEACH_ASSETS[best[k]].name, __builtin_sqrtf(bd[k]),
                        HUB_BEACH_ASSETS[best[k]].y);
    if (got)
        logf("hub rock probe: us hub-frame %.1f %.1f %.1f | ground hub-frame %.1f %.1f %.1f (%.1f m below us), ray hit %08x other %08x normal %.2f %.2f %.2f | "
             "nearest: %s", h[0], h[1], h[2], hh[0], hh[1], hh[2], h[1] - hh[1], hit, other, nrm[0], nrm[1], nrm[2], closest);
    else
        logf("hub rock probe: us hub-frame %.1f %.1f %.1f | no ground within 8 m below (ray hit %08x) | nearest: %s", h[0], h[1], h[2], hit, closest);
}

// Spectator rocks (hub-rocks): the launcher wrote them into m10_00_00_00 and their names and origins (hub / MSB frame)
// into hub-rocks.txt next to the DLL. 5 s into a hub visit and every 60 s after (dev.94 logged none of these lines;
// each step now says where it is), the ground ray at each origin (from 15 m above, 30 m
// down: the first thing hit, the rock's own collision if the copy has one) and 10 m from it towards the arena centre
// (the sand next to it), in the hub frame, against the written y; the next build corrects the heights from this.
static void hub_rocks_check(int here) {
    static DWORD since, next;
    static int runs;
    if (!setting(S_HUB_ROCK_PROBE) && !g_debug_log) return;  // the ground check: test / debug log only
    if (here != 1) { since = 0; return; }
    if (!since) since = GetTickCount() | 1, next = since + 5000, logf("hub rocks: in the hub; ground check at the rock origins in 5 s, then every 60 s");
    if ((int)(GetTickCount() - next) < 0) return;
    next = GetTickCount() + 60000;
    logf("hub rocks: ground check %d", ++runs);
    char path[MAX_PATH], text[2048], name[32];
    next_to_dll(path, sizeof path, "hub-rocks.txt");
    FILE *f = fopen(path, "rb");
    size_t n = f ? fread(text, 1, sizeof text - 1, f) : 0;
    if (f) fclose(f);
    text[n] = 0;
    if (!n) return (void)logf("hub rocks: no hub-rocks.txt next to the DLL (the launcher writes it with hub-rocks)");
    char *pa = *(char **)(g_base + 0x3c13158), *pw = *(char **)(g_base + 0x3c1e028);
    pw = pw && !IsBadReadPtr(pw + 0x98, 8) ? *(char **)(pw + 0x98) : NULL;
    if (!pw) return (void)logf("hub rocks: no physics world, no check");
    unsigned block = HUB_BLOCK;
    for (char *line = text; *line;) {
        char *end = strchr(line, '\n');
        if (end) *end = 0;
        int cx, cy, cz;  // centimetres (dev.95: the launcher's locale wrote "94,19", which "%f" read as 94)
        if (sscanf(line, "%31s %d %d %d", name, &cx, &cy, &cz) == 4) {
            float x = cx / 100.0f, y = cy / 100.0f, z = cz / 100.0f;
            float gy[2] = {0, 0};
            unsigned id[2] = {0, 0};
            int got[2] = {0, 0};
            for (int k = 0; k < 2; k++) {  // 0: the origin, 1: 10 m towards the centre (dev.96: at 5 m the ray still met the 734 copy)
                float dx = RING_CENTRE_X - x, dz = RING_CENTRE_Z - z, len = __builtin_sqrtf(dx * dx + dz * dz);
                float px = k && len > 0 ? x + 10 * dx / len : x, pz = k && len > 0 ? z + 10 * dz / len : z;
                _Alignas(16) float local[4] = {px, y + 15, pz, 0}, from[4], by[4] = {0, -30, 0, 0}, at[4], nrm[4], hw[4], hh[4];
                if (!((unsigned char (*)(float *, float *, unsigned *))(g_base + 0x631530))(from, local, &block)) continue;
                from[3] = 0;
                unsigned other = 0;
                id[k] = 0xffffff, at[1] = 1e30f;
                ((void *(*)(char *, unsigned *, unsigned, float *, float *, float *, float *, unsigned *))(g_base + 0xdac580))(
                    pw, &id[k], pa ? *(unsigned *)(pa + 0x328) : 0, from, by, at, nrm, &other);
                if (at[1] < 1e29f) {
                    hw[0] = at[0], hw[1] = at[1], hw[2] = at[2], hw[3] = 0;
                    got[k] = ((unsigned char (*)(float *, float *, unsigned *))(g_base + 0x631740))(hh, hw, &block);
                    gy[k] = hh[1];
                }
            }
            logf("hub rocks: %s written at %.1f %.1f %.1f | first hit from above at the origin: %s%.1f (%+.1f m, id %08x) | sand 10 m towards the "
                 "centre: %s%.1f (%+.1f m against the written y, id %08x)", name, x, y, z, got[0] ? "" : "none ", gy[0], gy[0] - y, id[0],
                 got[1] ? "" : "none ", gy[1], gy[1] - y, id[1]);
        }
        else logf("hub rocks: line not read: '%.60s'", line);
        if (!end) break;
        line = end + 1;
    }
}

// --- Arena (the menu's Target list row ARENA_ROW; owner, 2026-12-08) --------------------------------------------------
// A 1v1 duel on the Shore, three rounds, at level 15. Matchmaking over our Steam lobbies only: the first player to
// choose Arena searches for a lobby with proto "arena" (lobby_search_frame, role 2); none found, it hosts one in the
// hub (the hub-host path, role 1: a session in the Roundtable Hold, the HostInitInfo gate answered, admission from role
// 4); the next player finds it and joins it (the hub-join path: the invasion join, the map load of block 0a000000).
// A host that finds a lower-id arena lobby while it waits gives its own up and joins that one. arena-solo (test): no
// opponent, the duel alone (role 3). The hub join itself is still unproven: every step logs as in the hub-join test.
// The duel, on each machine for its own character:
//  - level 15 with the game's level change (level_apply, the invader / test-level path), put back at the end;
//  - SpEffect ARENA_NODEAD (90071614, launcher: noDead, +0x162 bit 0) so HP stops at 1: that is a round lost; HP is
//    refilled (ChrIns +0x1b8 module +0x140 = player data +0x18, the max level_apply computes) and both go back to
//    their spots. Whether noDead holds in the game is what the test shows (a death instead ends the duel);
//  - the game's own hub-fight state, as its Shore duel sets it (see ARENA_FLAG_FIGHT): flag 10003209 on, 103420 on,
//    9621 / 103400 and the sparring refills off, kept so every 0.5 s; at the end the flag and 103420 off, 9621 /
//    103400 back as they were; the level is held at 15 (logged if anything changes it);
//  - the joiner keeps our team effect 90071610 (team 16), as an invader; every hit is logged (can-hit / hit received);
//  - the flames: past ARENA_FIRE m from the centre (hub frame) ARENA_BURN_PCT % of max HP every 0.5 s, past ARENA_OUT
//    m HP 1, a lost round (the DLL writes HP, as the refill does);
//  - between rounds both machines (each on the score change it sees) fade to black, refill, go back to their spots and
//    fade back, as the game's own Shore duel moves the player (100009303: Fade to Black 1.0 / 1 s, warp, 0.0 / 1 s);
//    a round's end shows the game's banners (arena_banner), then the respawn; at the end the result banners 6 s, black,
//    the game's warp to the table (host / solo), fade back;
//  - spots: host (and solo) ARENA_SPOT m north (+z) of the centre, joiner as far south, 3 m up (no fall damage
//    90071613), set with the game's setter 0x1403daa70 (as the day flow's landing); the rotation is the character's
//    own (0x1403ceb20, as 0x14060b540 reads it) with y set to face the other spot, in radians (not established);
//  - score: each machine counts its own lost rounds and publishes them (host: lobby data, joiner: its lobby member
//    data, key ARENA_KEY); after ARENA_ROUNDS rounds (both machines count lost + won) the more rounds won takes it.
#define ARENA_CX 74.0f  // the ring's centre in the hub frame (RING_CENTRE_X / _Z, dy -8.5 from the Shore point)
#define ARENA_CY -16.9f
#define ARENA_CZ -70.1f
#define ARENA_SPOT 10.0f
// The flames' damage edges, in metres from the centre (arena-burn-from / arena-death-at, read again every 2 s): the
// effect 807011's drawn width is not read (its FXR), and dev.100 at 16.0 / 17.0 burned only deep inside the visible
// flames (owner), so the built-in values are wider and tuned live: ARENA_FIRE / ARENA_OUT are only the defaults.
#define ARENA_FIRE 14.5f
#define ARENA_OUT 18.5f
#define ARENA_BURN_PCT 10 // HP lost per half second in the flames, percent of max HP (SpEffect 99811 never stayed on in the hub, dev.98)
#define ARENA_NODEAD 90071614
// How the game itself runs a fight in the hub: its Shore duel (m10 event 100009303, scenario 4) sets event flag
// 10003209 and SpEffect 103420, clears 9621 and 103400 and the sparring HP / FP / stamina refills 103530 / 103540 /
// 103550, and at its end clears 10003209 and 103420. Why each, from the data and code:
// - 9621 (stateInfo 457) is "outside the Sparring Grounds": m10 event 1000002220 sets it whenever the player is in the
//   region 10002220 (the area around the Sparring Grounds, beach included) without it and flags 10003209 / 10003113 are
//   off; 1000002221 clears it in 10002221 (the Sparring Grounds) and shows tutorial 1905. State 457 refuses attacks and
//   items (0x140509520 / 0x140509630).
// - without 457 the game is in sparring mode (0x1408262b0: no 457 and no 103420; it gates the sparring menu calls
//   0x140ac0550..0x140ac0790 and the sparring hero apply 0x1407fb130). dev.98 took 9621 off without 103420: the sparring
//   menu came up and the sparring level (8) replaced ours a second later.
#define ARENA_FLAG_FIGHT 10003209  // on: event 1000002220 does not put 9621 back
#define ARENA_FLAG_SCENARIO_DUEL 10003204  // the game's own Shore duel running
#define ARENA_NO_SPARRING 103420
static const int ARENA_CLEARED[] = {9621, 103400, 103530, 103540, 103550};
#define ARENA_ROUNDS 3  // always all three (owner, 2026-12-08: for fun); the duel goes to whoever won more
#define ARENA_KEY "nrpvp_arena"
static unsigned g_arena_from;  // the lobby list request count when the search began
static DWORD g_arena_tick, g_arena_round_at, g_arena_end_at;
static int g_arena_lost, g_arena_theirs, g_arena_seen, g_arena_hub_fx, g_arena_flag_was;
static u64 g_arena_switch_to;
static DWORD g_arena_begun, g_arena_move_at, g_arena_fade_back_at, g_arena_fade_at, g_arena_after_at;
static int g_arena_after, g_arena_after2, g_arena_final;
static DWORD g_arena_reshow_at, g_arena_round_start, g_arena_edges_read;  // duel start tick; the flame edges read for it
// The result stays ARENA_RESULT_MS (owner: 10-15 s) before the table; how long the game keeps a banner up is its
// layout's (not read), so the two result banners are shown once more halfway.
#define ARENA_RESULT_MS 12000  // the banners after the respawn
static void arena_rem(char *me, int id) { ((unsigned char (*)(void *, int))(g_base + 0x3cdd40))(me, id); }
static void arena_add(char *me, int id) { ((void (*)(void *, int, unsigned char))(g_base + RVA_ADD_SPEFFECT))(me, id, 0); }
static char *arena_other(void) {  // the other player's character in our world, if any
    char *wcm = *(char **)(g_base + RVA_WORLD_CHR_MAN), *me = local_player();
    void **set = wcm ? (void **)(wcm + 0x9a40) : NULL;
    if (!set || IsBadReadPtr(set, 8) || IsBadReadPtr(*(void ***)set, 16)) return NULL;
    void **vt = *(void ***)set;
    int count = ((int (*)(void *))vt[0])(set);
    for (int k = 0; k < count && k < 8; k++) {
        char *c = ((char *(*)(void *, unsigned long long))vt[1])(set, (unsigned long long)k);
        if (c && c != me && !IsBadReadPtr(c, 0x200)) return c;
    }
    return NULL;
}
static void arena_level_up(void) {
    char *ps = *(char **)(g_base + 0x3c078d0), *pd = ps ? *(char **)(ps + 8) : NULL;
    if (g_level_set || !pd || IsBadReadPtr(pd, 0x110)) return;
    g_own_level = *(int *)(pd + 0x68), g_own_top_level = *(int *)(pd + 0x10c);
    if (level_apply(15, "arena: level 15 for the duel") >= 0) g_level_set = 1;
}
static void arena_refill(char *me) {
    char *ps = *(char **)(g_base + 0x3c078d0), *pd = ps ? *(char **)(ps + 8) : NULL;
    char **m = me && !IsBadReadPtr(me + 0x1b8, 8) ? *(char ***)(me + 0x1b8) : NULL;
    if (!pd || !m || !*m || IsBadReadPtr(*m + 0x140, 4)) return;
    int was = *(int *)(*m + 0x140);
    *(int *)(*m + 0x140) = *(int *)(pd + 0x18);
    logf("arena: HP refilled %d -> %d (downed %u)", was, *(int *)(*m + 0x140), (unsigned char)me[0x710]);
}
// The table: LobbyMenuParam 1000 (text 102000, the hub travel menu's first row) moves the player to point 10002200
// ("マッチングメニュー用ワープポイント", MSB 1.8 10.7 69.0), the expedition table. Placed there the same way as the spots.
static const float ARENA_TABLE[3] = {1.8f, 10.7f + 1, 69.0f};
#define ARENA_TABLE_POINT 10002200
// The fade is the one event 2004[77] makes (the game's Shore duel 100009303 uses it in the hub): case 0x1405891e4 ->
// 0x14061d490(*(0x143c117c8)+8, {colour 0x14015de60(.., 8), ratio}, time, freeze, delay), which hands the colour and
// time to the fade manager *(0x143c1abc0) (0x140c794c0, layer 6) and keeps +0x30 (ratio > 0), +0x28 (freeze), +0x2c
// (delay) in its object: df_fade makes the same call. Logged as an arena line with that object read back.
static void arena_fade(float ratio, float time, int freeze, const char *why) {
    char *m = *(char **)(g_base + 0x3c117c8), *o = m && !IsBadReadPtr(m + 8, 8) ? *(char **)(m + 8) : NULL;
    df_fade(ratio, time, freeze);
    if (!o || IsBadReadPtr(o, 0x34)) return (void)logf("arena: fade %s (%s): NO fade object (*(0x143c117c8) %p)", ratio > 0 ? "to black" : "back", why, (void *)m);
    logf("arena: fade %s over %.1f s (%s): object +0x30 %u +0x28 %u +0x2c %.2f, fade manager %s", ratio > 0 ? "to black" : "back", time, why,
         (unsigned char)o[0x30], (unsigned char)o[0x28], *(float *)(o + 0x2c), *(void **)(g_base + 0x3c1abc0) ? "there" : "NOT there");
}
// The game's big on-screen banners (FeTextEffectParam), the way it shows its own: 0x1408b4c30(HUD *(0x143c14a70)
// + 0xebd0, row id) (0x1407c52f0 shows 4200 so; the game's Shore duel shows 1060 "RIVAL FELLED" with 2007[19]). The
// summon-message box (notice_with) took our lines in the hub (on screen priority 99) but drew nothing (dev.101).
// Game rows: 3000 "YOU DIED", 1060 "RIVAL FELLED", 1200 "COMMENCE", 4000 "VICTORY", 4010 "DEFEAT"; ours (launcher,
// layout of 4200): ARENA_TEXT_ROW + 0..5 the rounds (1 won 1:0, 1 lost 0:1, 2 won 2:0, 2 won 1:1, 2 lost 1:1, 2 lost
// 0:2), + 6..9 the duel: "You won N of 3 rounds" N = 0..3 (won the duel from 2).
#define ARENA_TEXT_ROW 9600
static void arena_banner(int id, const char *what) {
    char *hud = *(char **)(g_base + 0x3c14a70);
    if (!hud) return (void)logf("arena: banner %d (%s): no HUD", id, what);
    ((void (*)(char *, int))(g_base + 0x8b4c30))(hud + 0xebd0, id);
    logf("arena: banner %d shown (%s)", id, what);
}
static void arena_place(char *me, const float *local, int turn, float yaw, const char *what) {  // turn 0: own rotation kept
    float before[3] = {0, 0, 0};
    _Alignas(16) float pos[4] = {0, 0, 0, 0}, rot[4] = {0, 0, 0, 0};
    unsigned block = HUB_BLOCK;
    if (!me || !((unsigned char (*)(float *, float *, unsigned *))(g_base + 0x631530))(pos, (float *)local, &block))
        return (void)logf("arena: warp: no character or the hub block not there");
    df_chr_pos(me, before);
    pos[3] = 1;
    ((void (*)(char *, float *))(g_base + 0x3ceb20))(me, rot);
    float was = rot[1];
    if (turn) rot[1] = yaw, rot[3] = 0;
    arena_add(me, 90071613);
    ((void (*)(char *, float *, float *))(g_base + 0x3daa70))(me, pos, rot);
    logf("arena: warped to %s (hub frame %.1f %.1f %.1f = now %.1f %.1f %.1f; before %.1f %.1f %.1f), rotation y %.3f -> %.3f", what,
         local[0], local[1], local[2], pos[0], pos[1], pos[2], before[0], before[1], before[2], was, rot[1]);
}
// To the table with the game's own warp to a point, the path of 2004[41] "Issue Short Warp Request" (0x1405f1a00(&10000,
// &entity, 1); the day flow's warp, and the game's Shore duel moves the player with that instruction); the raw placement
// (dev.100: unloaded surroundings seen) only if the point manager does not know the point.
static void arena_to_table(char *me) {
    int who = 10000, dest = ARENA_TABLE_POINT, known = df_point_known(dest);
    unsigned char got = known ? (unsigned char)((unsigned long long (*)(int *, int *, char))(g_base + 0x5f1a00))(&who, &dest, 1) : 0;
    logf("arena: to the expedition table with the game's warp (point %d): point %s, %s", dest, known ? "known" : "NOT known", got ? "done" : "not done");
    if (!got) arena_place(me, ARENA_TABLE, 0, 0, "the expedition table (placed, the game's warp did not take it)");
}
static void arena_warp(char *me) {
    int north = g_arena_role != 2;
    float local[3] = {ARENA_CX, ARENA_CY + 3, ARENA_CZ + (north ? ARENA_SPOT : -ARENA_SPOT)};
    arena_place(me, local, 1, north ? 3.14159265f : 0.0f, north ? "the north spot" : "the south spot");
}
// A number for the other machine: host in its lobby's data, joiner in its member data of the host's lobby (key). The
// island duel (arena_duel.h) uses the same, with its own role.
static void arena_set(const char *key, int v) {
    char t[12];
    int role = g_aw_role ? g_aw_role : g_arena_role;
    snprintf(t, sizeof t, "%d", v);
    if (role == 1 && g_lobby) lobby_set(key, t);
    else if (role == 2 && g_diag.set_member && g_steam.mm && g_candidate) g_diag.set_member(g_steam.mm, g_candidate, key, t);
}
static int arena_get(const char *key, int def) {  // the other machine's number, def when none is there
    int role = g_aw_role ? g_aw_role : g_arena_role;
    if (!g_steam.mm) return def;
    if (role == 2 && g_candidate) {
        const char *v = g_steam.get_data(g_steam.mm, g_candidate, key);
        return v && *v ? atoi(v) : def;
    }
    if (role == 1 && g_lobby && g_diag.member && g_diag.get_member && g_diag.self && g_diag.user) {
        u64 me = g_diag.self(g_diag.user);
        int n = g_steam.members(g_steam.mm, g_lobby);
        for (int i = 0; i < n && i < 8; i++) {
            u64 id = g_diag.member(g_steam.mm, g_lobby, i);
            const char *v = id && id != me ? g_diag.get_member(g_steam.mm, g_lobby, id, key) : NULL;
            if (v && *v) return atoi(v);
        }
    }
    return def;
}
static void arena_publish(void) { arena_set(ARENA_KEY, g_arena_lost); }
static int arena_their_losses(void) { return arena_get(ARENA_KEY, g_arena_theirs); }
static void arena_weapons(const char *why) {  // the 6 weapon handles (ChrAsm pd+0x270, 0x140381890 as death_drop): sparring gear kept?
    char *ps = *(char **)(g_base + 0x3c078d0), *pd = ps ? *(char **)(ps + 8) : NULL;
    if (!pd || IsBadReadPtr(pd, 0x400)) return;
    unsigned h[6] = {0};
    for (int i = 0; i < 6; i++) ((void *(*)(char *, unsigned *, int))(g_base + 0x381890))(pd + 0x270, &h[i], i);
    logf("arena: %s: weapon handles %08x %08x %08x %08x %08x %08x, level %d", why, h[0], h[1], h[2], h[3], h[4], h[5], *(int *)(pd + 0x68));
}
static void arena_duel_begin(const char *why) {
    char *me = local_player();
    g_arena = ARENA_DUEL, g_arena_lost = g_arena_theirs = 0, g_arena_seen = 0, g_arena_end_at = 0, g_arena_final = 0;
    g_arena_hub_fx = (me && speffect_on(me, 9621) ? 1 : 0) | (me && speffect_on(me, 103400) ? 2 : 0);
    clear_notices();
    g_arena_flag_was = two_flag(ARENA_FLAG_FIGHT, 0, 0);
    two_flag(ARENA_FLAG_FIGHT, 1, 1);
    if (me) {
        arena_add(me, ARENA_NO_SPARRING);
        for (size_t k = 0; k < sizeof ARENA_CLEARED / sizeof *ARENA_CLEARED; k++) arena_rem(me, ARENA_CLEARED[k]);
    }
    arena_level_up();
    if (me) arena_add(me, ARENA_NODEAD);
    arena_weapons("duel begins");
    arena_publish();
    arena_warp(me);
    g_arena_round_at = g_arena_begun = g_arena_round_start = GetTickCount() | 1;
    arena_banner(1200, "COMMENCE");
    logf("arena: duel begins (%s; role %s): hub effects before 9621 %d 103400 %d; flag %d %d -> %d (effects added now show from the next frame)",
         why, g_arena_role == 1 ? "host" : g_arena_role == 2 ? "joiner" : "solo", g_arena_hub_fx & 1, g_arena_hub_fx >> 1 & 1, ARENA_FLAG_FIGHT,
         g_arena_flag_was, two_flag(ARENA_FLAG_FIGHT, 0, 0));
}
static void arena_stop(const char *why, int cancelled) {
    char *me = local_player();
    int role = g_arena_role, was = g_arena;
    logf("arena: over (%s), state %d role %d, score lost %d / won %d", why, was, role, g_arena_lost, g_arena_theirs);
    g_arena = ARENA_OFF;
    if (g_arena_move_at) g_arena_move_at = 0, g_arena_fade_back_at = GetTickCount() | 1;  // stopped while the screen was black
    g_arena_fade_at = g_arena_after_at = g_arena_reshow_at = 0;
    if (me && was == ARENA_DUEL) {
        arena_rem(me, ARENA_NODEAD), arena_rem(me, ARENA_NO_SPARRING);
        arena_weapons("duel over");
        if (role == 2) arena_rem(me, TEAM_TEST_SPEFFECT);
        if (g_arena_hub_fx & 1) arena_add(me, 9621);
        if (g_arena_hub_fx & 2) arena_add(me, 103400);
    }
    if (was == ARENA_DUEL && g_arena_flag_was == 0) two_flag(ARENA_FLAG_FIGHT, 1, 0);
    if (role == 2 && g_searching && (g_join == 1 || g_join == 2 || g_join == 4)) join_over(why);  // level back, session left
    else if (role == 2 && g_searching) toggle_search(why);
    level_restore();  // host / solo (a joiner's was put back in join_over)
    g_arena_role = 0;  // a host's session goes in hub_host_frame
    clear_notices();
    if (cancelled) notice(11);
}
static void arena_start(void) {
    if (hub_here() != 1) return (void)logf("arena: not in the Roundtable Hold: not started");
    if (g_searching) toggle_search("Arena chosen");
    if (g_party) party_end("Arena chosen");
    if (g_stop_pending) finish_pending_stop(1);
    g_arena_tick = GetTickCount(), g_arena_lost = g_arena_theirs = 0;
    clear_notices();
    if (setting(S_ARENA_SOLO)) {
        g_arena_role = 3;
        logf("arena: arena-solo (test): the duel alone, no opponent search");
        arena_duel_begin("arena-solo");
        return;
    }
    g_arena_role = 2, g_arena = ARENA_SEARCH;
    join_test_start();
    g_searching = 1;
    lobby_search_reset();
    set_network(1);
    g_arena_from = g_list_count;
    notice(10);
    logf("arena: searching for an opponent (our lobbies with proto arena; network %s)", g_network_on ? "up" : "NOT up");
}
static void arena_toggle(void) {
    if (g_arena || g_arena_role) arena_stop("cancelled by the player", 1);
    else arena_start();
}
// The copies on the Shore (hub-rocks, entity ids from hub-rocks.txt) are shown only during a duel: the event
// instruction 2005[3] "Change Asset Enable State" (bank 2005 0x1405950e0, case 3) calls 0x1405f49e0(&entity, state) and
// 0x1405f4b60(&entity, state) with the entity id as is (0x1405df4c0 changes it only on small maps); both true once the
// asset is found. Applied every second until every copy answered, again on each change and on each hub visit.
static void arena_rocks_shown(int here) {
    static int applied = -1;
    static DWORD next;
    if (here != 1) { applied = -1; return; }
    int want = g_arena == ARENA_DUEL;
    if (applied == want || (int)(GetTickCount() - next) < 0) return;
    next = GetTickCount() + 1000;
    char path[MAX_PATH], text[2048], name[32];
    next_to_dll(path, sizeof path, "hub-rocks.txt");
    FILE *f = fopen(path, "rb");
    size_t n = f ? fread(text, 1, sizeof text - 1, f) : 0;
    if (f) fclose(f);
    text[n] = 0;
    int all = 0, done = 0;
    for (char *line = text; *line;) {
        char *end = strchr(line, '\n');
        if (end) *end = 0;
        int x, y, z;
        unsigned id;
        if (sscanf(line, "%31s %d %d %d %u", name, &x, &y, &z, &id) == 5) {
            all++;
            int a = (int)(((unsigned long long (*)(unsigned *, unsigned char))(g_base + 0x5f49e0))(&id, (unsigned char)want) & 0xff);
            int b = (int)(((unsigned long long (*)(unsigned *, unsigned char))(g_base + 0x5f4b60))(&id, (unsigned char)want) & 0xff);
            done += a && b;
        }
        if (!end) break;
        line = end + 1;
    }
    static int told = -9;
    if (done != told) told = done, logf("arena: rocks %s: %d of %d copies answered (entity enable / collision)", want ? "shown" : "hidden", done, all);
    if (done == all) applied = want;  // all answered (none listed: no rocks built, nothing to do)
}
static void arena_frame(int step, int here) {
    (void)step;
    char *me = local_player();
    DWORD now = GetTickCount();
    if (me && IsBadReadPtr(me, 0x740)) me = NULL;
    if (g_arena == ARENA_SEARCH) {
        if (g_join == 3) return arena_stop("the join did not work out", 0);
        static DWORD in_world;
        if (g_join == 4 && g_enter_world && here == 1) {  // joiner: in the host's world (sync at StartIngame or later)
            if (!in_world) in_world = now | 1, logf("arena (joiner): in the host's world; the duel begins in 3 s");
            if (now - in_world > 3000) in_world = 0, arena_duel_begin("in the host's world");
            return;
        }
        in_world = 0;
        if (!g_candidate && g_join == 0 && g_list_count > g_arena_from && !g_list_call) {  // a search finished, nobody there: host
            g_searching = 0;
            lobby_search_reset();
            g_arena_role = 1, g_arena = ARENA_HOST, g_arena_tick = now;
            arena_level_up();
            logf("arena: no opponent waiting: hosting one in the Roundtable Hold (hub session, proto arena)");
        }
        return;
    }
    if (g_arena == ARENA_SWITCH) {  // our own lobby going, then the other host's joined
        char *sm = *(char **)(g_base + RVA_SESSION_MAN_PTR);
        unsigned state = sm ? *(unsigned *)(sm + SM_LOBBY_STATE) : 0;
        if (g_hub_hosting || g_stop_pending || (state != 0 && state != 2 && state != 5)) return;
        join_test_start();
        g_candidate = g_arena_switch_to, g_searching = 1, g_arena = ARENA_SEARCH, g_arena_from = ~0u;
        set_network(1);
        logf("arena: joining the other host's lobby %llu", g_candidate);
        return;
    }
    if (g_arena == ARENA_HOST) {
        char *o = arena_other();
        if (o && !g_arena_seen) g_arena_seen = now | 1, logf("arena (host): the opponent's character is in our world");
        if (!o) g_arena_seen = 0;
        if (g_arena_seen && now - g_arena_seen > 2000) return arena_duel_begin("the opponent arrived");
        static DWORD next;
        if (!o && g_lobby && (int)(now - next) >= 0) {  // two hosts at the same moment: the lower lobby id stays
            if (lobby_search_frame("arena check")) {
                next = now + 10000;
                if (g_candidate && g_candidate < g_lobby) {
                    g_arena_switch_to = g_candidate, g_arena_role = 2, g_arena = ARENA_SWITCH;
                    logf("arena: another arena host with a lower lobby id (%llu < ours %llu): ours goes, joining that one", g_candidate, g_lobby);
                }
                g_candidate = 0;
            }
        }
        return;
    }
    if (g_arena != ARENA_DUEL) {
        if (g_arena_role == 2 && g_join == 3 && !g_searching) arena_stop("our part of the session is over", 0);
        return;
    }
    // --- the duel
    if (g_arena_role == 2 && g_join != 4) return arena_stop("no longer in the host's world", 0);
    if (g_arena_role == 1) {
        static DWORD gone;
        if (arena_other()) gone = 0;
        else if (!gone) gone = now | 1;
        else if (now - gone > 10000) return arena_stop("the opponent is gone", 0);
    }
    if (g_arena_end_at) {  // decided: the result on screen 6 s, then black, the table, the end, the fade back (arena_fade_frame)
        if ((int)(now - g_arena_end_at) >= 0 && !g_arena_move_at) {
            arena_fade(1.0f, 1.0f, 1, "the duel is decided: to the table");
            g_arena_move_at = (now + 1200) | 1;
        } else if (g_arena_move_at && (int)(now - g_arena_move_at) >= 0) {
            g_arena_move_at = 0;
            if (me && g_arena_role != 2) arena_to_table(me);
            arena_stop("the duel is decided", 0);
            g_arena_fade_back_at = (now + 1500) | 1;  // the game's warp streams the table's surroundings in first
        }
        return;
    }
    if (!me) return;
    if (g_arena_move_at) {  // a round is over: the banner, then black, full HP at the spot, the light back
        if (g_arena_fade_at && (int)(now - g_arena_fade_at) >= 0) g_arena_fade_at = 0, arena_fade(1.0f, 0.5f, 1, "the round is over");
        if ((int)(now - g_arena_move_at) < 0) return;
        g_arena_move_at = 0;
        arena_refill(me);
        arena_warp(me);
        g_arena_round_at = now, g_arena_fade_back_at = (now + 800) | 1, g_arena_after_at = (now + 1300) | 1;
        if (g_arena_final) g_arena_end_at = (now + 1300 + ARENA_RESULT_MS) | 1, g_arena_reshow_at = (now + 1300 + ARENA_RESULT_MS / 2) | 1;
        return;
    }
    static DWORD next_fx, next_round;
    if ((int)(now - next_fx) >= 0) {
        next_fx = now + 500;
        static int fx_told, level_told;
        for (size_t k = 0; k < sizeof ARENA_CLEARED / sizeof *ARENA_CLEARED; k++)
            if (speffect_on(me, ARENA_CLEARED[k])) {
                arena_rem(me, ARENA_CLEARED[k]);
                if (fx_told++ < 20) logf("arena: effect %d came back during the duel: taken off again", ARENA_CLEARED[k]);
            }
        if (!speffect_on(me, ARENA_NO_SPARRING)) {
            if (fx_told++ < 20) logf("arena: 103420 (no sparring mode) not on: added again");
            arena_add(me, ARENA_NO_SPARRING);
        }
        if (!speffect_on(me, ARENA_NODEAD)) {
            if (fx_told++ < 20) logf("arena: noDead (%d) not on: added again", ARENA_NODEAD);
            arena_add(me, ARENA_NODEAD);
        }
        char *ps = *(char **)(g_base + 0x3c078d0), *pd = ps ? *(char **)(ps + 8) : NULL;
        if (pd && !IsBadReadPtr(pd, 0x110) && *(int *)(pd + 0x68) != 15 && level_told < 10) {
            level_told++;
            logf("arena: the level changed to %d during the duel (not by us): set back to 15", *(int *)(pd + 0x68));
            level_apply(15, "arena: level 15 again");
        }
        if (g_arena_begun && now - g_arena_begun > 1500) {  // once a duel, 1.5 s in: what stayed on
            g_arena_begun = 0;
            logf("arena: 1.5 s in: 9621 %d 103400 %d 103420 %d noDead %d, level %d, flag %d", speffect_on(me, 9621), speffect_on(me, 103400),
                 speffect_on(me, ARENA_NO_SPARRING), speffect_on(me, ARENA_NODEAD), pd ? *(int *)(pd + 0x68) : -1, two_flag(ARENA_FLAG_FIGHT, 0, 0));
        }
    }
    // The ring, every frame, in the hub frame for both (us through 0x631740, the centre a hub-frame constant): the
    // first step into the flames burns ARENA_BURN_PCT of max HP at once, then every half second; past them HP 1, which
    // the round check below counts as a lost round.
    {
        static DWORD next_burn, next_read, next_dist;
        static float fire = ARENA_FIRE, out = ARENA_OUT;
        if (g_arena_edges_read != g_arena_round_start || (g_debug_log && (int)(now - next_read) >= 0)) {  // each duel; live with debug-log
            g_arena_edges_read = g_arena_round_start, next_read = now + 2000;
            char path[MAX_PATH], text[4096];
            next_to_dll(path, sizeof path, "test-settings.toml");
            FILE *f = fopen(path, "rb");
            size_t n = f ? fread(text, 1, sizeof text, f) : 0;
            if (f) fclose(f);
            float a = cfg_num(text, n, "arena-burn-from", ARENA_FIRE, 5, 40), b = cfg_num(text, n, "arena-death-at", ARENA_OUT, 5, 60);
            if (b <= a) b = a + 0.5f;
            if (a != fire || b != out) logf("arena: flame edges now: burn from %.2f m, death past %.2f m", a, b);
            fire = a, out = b;
        }
        char *ps = *(char **)(g_base + 0x3c078d0), *pd = ps ? *(char **)(ps + 8) : NULL;
        _Alignas(16) float w[4] = {0, 0, 0, 0}, h[4] = {0, 0, 0, 0};
        unsigned block = HUB_BLOCK;
        char **m = !IsBadReadPtr(me + 0x1b8, 8) ? *(char ***)(me + 0x1b8) : NULL;
        if (m && *m && pd && !IsBadReadPtr(pd, 0x20) && df_chr_pos(me, w) && ((unsigned char (*)(float *, float *, unsigned *))(g_base + 0x631740))(h, w, &block)) {
            float dx = h[0] - ARENA_CX, dz = h[2] - ARENA_CZ, d = __builtin_sqrtf(dx * dx + dz * dz);
            int *hp = (int *)(*m + 0x140), was = *hp, burn = *(int *)(pd + 0x18) * ARENA_BURN_PCT / 100;
            if (g_debug_log && d > 12 && d < 20 && (int)(now - next_dist) >= 0) next_dist = now + 250, logf("arena: ring distance %.2f m (HP %d)", d, was);
            if (d <= fire) next_burn = 0;
            else if (d > out && was > 1) *hp = 1, logf("arena: out of the ring (%.1f m): HP %d -> 1, the round is lost", d, was);
            else if (was > 1 && (!next_burn || (int)(now - next_burn) >= 0)) {
                *hp = was - burn > 1 ? was - burn : 1;
                if (!next_burn) logf("arena: into the flames (%.1f m): HP %d -> %d at once, then every 0.5 s", d, was, *hp);
                next_burn = (now + 500) | 1;
            }
        }
    }
    if ((int)(now - next_round) < 0 || now - g_arena_round_at < 3000) return;
    next_round = now + 200;
    int hp = chr_hp(me), down = me[0x710] == 1, theirs = arena_their_losses(), mine = g_arena_lost;
    if (hp >= 0 && (hp <= 1 || down)) mine++, logf("arena: round lost here (HP %d, downed %d)", hp, down);
    if (mine == g_arena_lost && theirs == g_arena_theirs) return;
    int round = mine + theirs, i_lost = mine > g_arena_lost;
    g_arena_lost = mine, g_arena_theirs = theirs;
    arena_publish();
    logf("arena: round %d to %s, score %d:%d", round, i_lost ? "the opponent" : "us", theirs, mine);
    // Both machines, each on the change it sees: the loser's "YOU DIED" / the winner's "RIVAL FELLED" at once, 2 s
    // later black, then full HP at the start spot and the light back (the last round too); then the round's banner,
    // or the duel's result with VICTORY / DEFEAT, held 6 s before the table.
    arena_banner(i_lost ? 3000 : 1060, i_lost ? "YOU DIED: round lost" : "RIVAL FELLED: round won");
    int final = round >= ARENA_ROUNDS, won = theirs > mine;  // theirs = rounds we won
    if (final) {
        g_arena_after = ARENA_TEXT_ROW + 6 + (theirs < 3 ? theirs : 3), g_arena_after2 = won ? 4000 : 4010;
        logf("arena: the duel is decided: %s, rounds won %d of %d", won ? "won" : "lost", theirs, round);
    } else
        g_arena_after = ARENA_TEXT_ROW + (round == 1 ? (i_lost ? 1 : 0) : theirs == 2 ? 2 : theirs == 1 ? (i_lost ? 4 : 3) : 5), g_arena_after2 = 1200;
    g_arena_final = final;
    g_arena_fade_at = (now + 2000) | 1, g_arena_move_at = (now + 2700) | 1;
}
static void arena_fade_frame(void) {  // the fade back, also after arena_stop; the banners after a respawn
    if (g_arena_fade_back_at && (int)(GetTickCount() - g_arena_fade_back_at) >= 0) g_arena_fade_back_at = 0, arena_fade(0.0f, 0.5f, 0, "back");
    if (g_arena_after_at && (int)(GetTickCount() - g_arena_after_at) >= 0) {
        g_arena_after_at = 0;
        if (g_arena == ARENA_DUEL) arena_banner(g_arena_after2, g_arena_final ? "VICTORY / DEFEAT" : "COMMENCE"), arena_banner(g_arena_after, g_arena_final ? "the duel's result" : "the round's result");
    }
    if (g_arena_reshow_at && (int)(GetTickCount() - g_arena_reshow_at) >= 0) {
        g_arena_reshow_at = 0;
        if (g_arena == ARENA_DUEL) arena_banner(g_arena_after2, "VICTORY / DEFEAT again"), arena_banner(g_arena_after, "the duel's result again");
    }
}

// A duel cut short (the game closed mid-duel) would leave ARENA_FLAG_FIGHT on, and 9621 would no longer come back around
// the Sparring Grounds: once per hub visit with no duel and the game's own Shore duel not running, it is put off.
static void arena_flag_check(void) {
    static int visit_done;
    static DWORD since;  // 5 s in the hub first: the hub's flag blocks are laid out at its map load
    int here = hub_here();
    if (here != 1) { since = 0, visit_done = here == 0 ? 0 : visit_done; return; }
    if (!since) since = GetTickCount() | 1;
    if (visit_done || GetTickCount() - since < 5000 || g_arena == ARENA_DUEL) return;
    visit_done = 1;
    if (two_flag(ARENA_FLAG_FIGHT, 0, 0) == 1 && two_flag(ARENA_FLAG_SCENARIO_DUEL, 0, 0) == 0)
        two_flag(ARENA_FLAG_FIGHT, 1, 0), logf("arena: flag %d was left on (no duel running): put off", ARENA_FLAG_FIGHT);
}
// Quit to the title screen (owner, 0.4.0: an Arena search was still running after the title and back): every search
// and session of ours ends there. Play state +0xd8 == 4 is the title list (Deck 0.4.0, 19:22:02: "play mode 4" with
// block 00000000 as the game left the session from 0xc42c03). Once per title visit.
static void title_reset_check(void) {
    char *pd = *(char **)(g_base + 0x3c078d0);
    int title = pd && !IsBadReadPtr(pd + 0xd8, 1) && (unsigned char)pd[0xd8] == 4;
    static int was;
    if (title == was) return;
    was = title;
    if (!title) return;
    char what[200];
    snprintf(what, sizeof what, "arena state %d role %d, search %d (join %d), party %d (summon %d), hub session %d, leave pending %d",
             g_arena, g_arena_role, g_searching, g_join, g_party, g_summon_only, g_hub_hosting, g_stop_pending != 0);
    if (g_arena || g_arena_role) arena_stop("quit to the title screen", 0);  // flag 10003209 back, effects, level, its search
    if (g_aw_entry || g_aw_role) aw_cancel("quit to the title screen", 0);  // the island host search (arena_duel.h)
    if (g_searching) toggle_search("quit to the title screen");
    if (g_party) party_end("quit to the title screen");
    if (g_hub_hosting) {  // as hub_host_frame ends it
        g_hub_hosting = 0;
        if (host_test_leave()) g_stop_pending = GetTickCount();
        else if (g_network_on && !g_searching) set_network(0);
        g_lobby = 0;
    }
    g_invasion_pending = 0;
    clear_notices();
    logf("menu: all searches reset (%s)", what);
}
static void hub_frame(int step) {
    title_reset_check();
    static DWORD gate_next;
    if (!g_hub_gate2_ok && (int)(GetTickCount() - gate_next) >= 0) gate_next = GetTickCount() + 1000, hub_init_gate2_install();
    arena_flag_check();
    int here = hub_here();
    arena_rocks_shown(here);  // the spectator rocks: hidden in the hub, shown in a duel (always built)
    arena_fade_frame();       // also after a duel ended (the fade back after the table)
    int tests = setting(S_HUB_HOST) || setting(S_HUB_JOIN) || setting(S_HUB_DUEL) || setting(S_HUB_FIRE_TEST) || setting(S_HUB_ROCK_PROBE);
    if (!tests && !g_arena && !g_arena_role && !g_hub_hosting) return;  // a session still up goes in hub_host_frame
    hub_host_frame(step, here);
    hub_gate_log();
    if ((tests || g_debug_log) && (here == 1 || g_hub_hosting || (hub_join_mode() && g_join == 4))) hub_watch(step);  // diagnostics
    hub_join_frame(here);
    hub_fire_frame(here);
    hub_rock_probe(here);
    hub_rocks_check(here);
    arena_frame(step, here);
}

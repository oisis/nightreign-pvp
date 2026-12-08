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

static void hub_host_frame(int step, int here) {
    static int was_here;
    if (here >= 0) was_here = here;  // a load keeps the last answer
    int want = setting(S_HUB_HOST) && step == QM_STEP_NONE && was_here && !g_searching && !g_party && g_join != 4;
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
    if (!setting(S_HUB_FIRE_TEST)) return;
    if (here != 1) {
        if (kept) ((void (*)(void **))(g_base + 0x2577b0))(&kept);
        if (on) on = 0, logf("hub fire test: %s: ring off (%d effects spawned)", here == 0 ? "left the hub" : "no character (a load)", spawns);
        return;
    }
    DWORD now = GetTickCount();
    float dt = on ? (now - last_tick) / 1000.0f : 0;
    last_tick = now;
    char *pa = *(char **)(g_base + 0x3c13158);
    float gmin = pa ? *(float *)(pa + 0x338) : -1, gmax = pa ? *(float *)(pa + 0x33c) : -1;
    int game_ok = gmin >= 0.05f && gmax >= gmin && gmax <= 30;
    if (!on || (int)(now - next_read) >= 0) {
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
                if (i == 0 && k == 0 && ref) {  // segment 0: keep the newest for the measurement
                    if (kept) ((void (*)(void **))(g_base + 0x2577b0))(&kept);
                    kept = ref, kept_at = now, kept_r = kept_t = -9;
                } else ((void (*)(void **))(g_base + 0x2577b0))(&ref);
            }
        }
        double t = cs * step_c - sn * step_s;
        sn = sn * step_c + cs * step_s, cs = t;
    }
    }
    if ((int)(now - next_sum) >= 0) {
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
    if (!setting(S_HUB_ROCKS)) return;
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

static void hub_frame(int step) {
    if (!setting(S_HUB_HOST) && !setting(S_HUB_JOIN) && !setting(S_HUB_FIRE_TEST) && !setting(S_HUB_ROCK_PROBE) && !setting(S_HUB_ROCKS)) return;
    int here = hub_here();
    hub_host_frame(step, here);
    if (here == 1 || g_hub_hosting || (setting(S_HUB_JOIN) && g_join == 4)) hub_watch(step);
    hub_join_frame(here);
    hub_fire_frame(here);
    hub_rock_probe(here);
    hub_rocks_check(here);
}

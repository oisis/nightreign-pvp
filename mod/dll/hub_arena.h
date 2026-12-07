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

// Fire ring probe. The game's border segment (0x140694580, at 0x14069517a): 0x140edce20(effect manager *(0x143c2a098),
// &ref, &id (u32 807011), *(0x1439b5e90) + 0x10) creates the effect into ref; 0x140ed60c0(&ref, 4x4 float matrix, rows,
// translation in [12..14], [15] = 1) places it; the game then drops its reference (0x1402577b0(&ref)). The same here,
// identity rotation, at RING_POINTS points RING_RADIUS m around the Shore point (the point manager's position, the frame
// the player's setter takes). Drawn when we stand within RING_NEAR m of the point, up to RING_DRAWS times RING_GAP_MS
// apart per hub visit, so the log and the screen show whether the effects stay (looping) or end by themselves.
#define RING_POINTS 24
#define RING_RADIUS 16.0f
#define RING_NEAR   40.0f
#define RING_DRAWS  3
#define RING_GAP_MS 20000
static void hub_fire_frame(int here) {
    static int draws, told;
    static DWORD next;
    if (!setting(S_HUB_FIRE_TEST)) return;
    if (here == 0) draws = told = 0, next = 0;  // a new hub visit draws again
    if (here != 1 || draws >= RING_DRAWS || (int)(GetTickCount() - next) < 0) return;
    char *pm = *(char **)(g_base + 0x3c11848), *me = local_player();
    char **pt = pm && df_point_known(HUB_SHORE) ? ((char **(*)(char *, unsigned))(g_base + 0x5fc6f0))(pm, HUB_SHORE) : NULL;
    if (!pt || IsBadReadPtr(pt, 8) || IsBadReadPtr(*(void **)pt, 0x28)) {
        if (!told++) logf("hub fire test: Shore point %d not in the point manager: no ring", HUB_SHORE);
        return;
    }
    _Alignas(16) float c[4], p[3];
    ((void (*)(char **, float *))(*(void ***)pt)[0x18 / 8])(pt, c);
    if (!me || !df_chr_pos(me, p)) return;
    float dx = p[0] - c[0], dz = p[2] - c[2];
    if (dx * dx + dz * dz > RING_NEAR * RING_NEAR) {
        if (told < 2) told = 2, logf("hub fire test: Shore point at %.1f %.1f %.1f; we are %.0f m away: drawn within %.0f m", c[0], c[1], c[2],
                                     __builtin_sqrtf(dx * dx + dz * dz), RING_NEAR);
        return;
    }
    char *mgr = *(char **)(g_base + 0x3c2a098), *extra = *(char **)(g_base + 0x39b5e90);
    if (!mgr || !extra) {
        draws = RING_DRAWS;
        return (void)logf("hub fire test: effect manager %p / allocator %p missing: no ring", (void *)mgr, (void *)extra);
    }
    next = GetTickCount() + RING_GAP_MS;
    draws++;
    int made = 0;
    void *first = NULL;
    double cs = 1, sn = 0, step_c = 0.96592582628906829, step_s = 0.25881904510252076;  // 15 degrees (24 points)
    for (int i = 0; i < RING_POINTS; i++) {
        _Alignas(16) float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        m[12] = c[0] + RING_RADIUS * (float)cs, m[13] = c[1], m[14] = c[2] + RING_RADIUS * (float)sn;
        void *ref = NULL;
        unsigned id = 807011;
        ((void **(*)(char *, void **, unsigned *, char *))(g_base + 0xedce20))(mgr, &ref, &id, extra + 0x10);
        if (ref) {
            made++;
            if (!first) first = ref;
            ((void (*)(void **, float *))(g_base + 0xed60c0))(&ref, m);
        }
        ((void (*)(void **))(g_base + 0x2577b0))(&ref);
        double t = cs * step_c - sn * step_s;
        sn = sn * step_c + cs * step_s, cs = t;
    }
    logf("hub fire test: draw %d of %d: effect 807011 at %d points, %.0f m around %.1f %.1f %.1f (we are %.1f m from the centre): %d created "
         "(first %p)", draws, RING_DRAWS, RING_POINTS, RING_RADIUS, c[0], c[1], c[2], __builtin_sqrtf(dx * dx + dz * dz), made, first);
}

static void hub_frame(int step) {
    if (!setting(S_HUB_HOST) && !setting(S_HUB_JOIN) && !setting(S_HUB_FIRE_TEST)) return;
    int here = hub_here();
    hub_host_frame(step, here);
    if (here == 1 || g_hub_hosting || (setting(S_HUB_JOIN) && g_join == 4)) hub_watch(step);
    hub_join_frame(here);
    hub_fire_frame(here);
}

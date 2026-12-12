// Team Arena (0.5.1-teams1/2; owner 2026-12-11): 2v2 or 3v3 on the tile m60_42_39_60 (launcher build_team_tile: fort A,
// the seaside fort with its bridge, north-east; fort B on its hill south-west; a bridge from fort A's gate to fort B's;
// the ground AEG584_904 between; no enemy, no event, no generator spot on it). The Arena entry with the Arena type 2v2 / 3v3
// (teams6: the MatchingDialog's row in place of "No. of Password Players", invasion.c) starts it the Arena's way
// (arena_duel.h: the island host search, else host the island), with the lobby proto "arena-team2" / "arena-team3"
// (a 2v2 never meets a 3v3); the host takes 3 / 5 joiners (lobby_mark), each joins as the Arena's joiner does. 3v3
// takes the 6-player session of capacity.h (5 remote slots; the session limit 6 only then: session_players_max).
// Teams, drawn by the host once all are on the island and ready: A = the host and the first 1 / 2 other lobby members,
// B = the rest. B carries the invader's team effect 90071610 (team 16, hostile to the host's 2), A none (the arrival
// effect is not put on in the Team Arena: invasion.c); while it runs, the relation tables (attack 0x398d410, enemy
// 0x399a120) say 16 -> 16 Friend, so team B's members do not hurt each other; restored once the island is left.
// Lobby data: every machine its member data AT_READY_KEY (weapon level, once on the island) and AT_OUT_KEY (the round
// it is out in); the host its lobby data AT_TEAMS_KEY (the other members' Steam ids in team order) and AT_GAME_KEY
// (the players' highest weapon level, only logged: every weapon goes to AW_WEAPON_TIER; the rounds' winners 'A' / 'B' /
// 'D', '.' undecided). Each machine runs the rounds for its own character as the duel does (its fort's spot, HP, flasks, level 15, the countdown with HP held, COMMENCE); out (HP 1,
// downed, a death, off the island) it shows YOU DIED and goes to its fort's bench, held there with HP full; the host
// decides a round once a whole team is out ('D' both). Always three rounds; VICTORY / DEFEAT (none on a tie) and "You
// won N of 3 rounds", then home as the duel goes. Fewer others in the world than the teams have, 10 s: "Your opponent
// has left the Arena", home; meanwhile the countdown is held.
#define AT_READY_KEY "nrpvp_atr"
#define AT_OUT_KEY "nrpvp_ato"
#define AT_TEAMS_KEY "nrpvp_atm"
#define AT_GAME_KEY "nrpvp_atg"
enum { AT_WAIT, AT_COUNT, AT_FIGHT, AT_ROUND_OVER, AT_RESULT, AT_OVER };
// Tile-local spots, inside the forts (owner: each team in its own fort, at every round's start; the benches too). Heights
// from the launcher's collision meshes laid out (the assets' _h collision, rays down): fort A (m30_30 at 50 -11 50 turned
// 45) has its walled yard at y 28.3..28.4 (x 66..90, z 52..64, walls 33); fort B (m30_00 at -26.05 -2.07 -12.54 turned
// -45, 0.5.1-teams5: 36 m nearer) its yard at y 15.4 and the bench's level at 18.9 (the spots moved with the fort). A1..A3, B1..B3,
// the benches A / B, the middle ground (the joiners' arrival before the draw). A ray down at each placement decides the
// height.
#define AT_SPOT_COUNT 9
static const float AT_SPOTS[AT_SPOT_COUNT][3] = {{72.0f, 28.0f, 62.0f},  {78.0f, 28.0f, 58.0f},  {84.0f, 28.0f, 62.0f},  // A1..A3
                                                 {-38.74f, 15.9f, -8.34f}, {-33.14f, 15.9f, -13.94f}, {-38.74f, 15.9f, -13.94f}, // B1..B3
                                                 {82.0f, 28.0f, 49.0f},  {-48.64f, 19.9f, -21.04f}, {0.0f, 1.0f, 0.0f}};    // benches, middle
static int g_at_st, g_at_slot = -1, g_at_out, g_at_cd, g_at_wlvl, g_at_won, g_at_lost, g_at_rel, g_at_fell, g_at_final;
static char g_at_res[4] = "...", g_at_teams[96], g_at_game[24];  // host: its own published values
static DWORD g_at_at, g_at_seen, g_at_gone, g_at_wait0, g_at_wait_ms, g_at_next, g_at_check, g_at_bench_at, g_at_move_at, g_at_fade_at;
static void *g_at_rel_old[2];

static int at_open(void) { return g_at_st == AT_WAIT && !g_at_teams[0]; }  // the host still takes joiners
static void at_spot(float out[3]) {  // the own spot: before the draw the host A1, a joiner the middle; out: the bench
    int b = g_at_slot >= g_at, i = g_at_slot < 0 ? (g_aw_role == 1 ? 0 : 8) : g_at_out ? 6 + b : b ? 3 + g_at_slot - g_at : g_at_slot;
    out[0] = AT_SPOTS[i][0], out[1] = AT_SPOTS[i][1], out[2] = AT_SPOTS[i][2];
}
static void at_place(char *me, const float s[3], const char *why) {  // on the ground under the spot (a ray down), else 2 m above it
    float top[3] = {s[0], s[1] + 15, s[2]}, down[3] = {0, -40, 0}, on[3] = {s[0], s[1] + 2, s[2]}, f[3], hit[3], hl[3];
    unsigned id;
    if (aw_world(top, f) && aw_ray(f, down, hit, &id) == 1 && aw_local(hit, hl) && hl[1] > s[1] - 6 && hl[1] < s[1] + 8) on[1] = hl[1] + 1.5f;
    aw_put(me, on, why);
}
static void at_bridge_log(void) {  // the bridge deck (y 14.9): from fort A's gate (t 0) south-west to fort B's gate (t 111)
    static const float G[2] = {56.68f, 77.26f}, C = 0.70711f;  // t 0: fort A's gate tower, on the bridge's centre line
    float down[3] = {0, -10, 0}, hit[3], hl[3], f[3];
    unsigned id;
    char line[600];
    size_t n = 0;
    int off = 0;
    for (int i = 0; i < 24; i++) {  // every 5 m, the span's end at 108.5 and fort B's floor at 111; three rays 0.3 m apart
        float t = i < 22 ? 5.0f * i : i == 22 ? 108.5f : 111.0f, best = -1e9f;  // across (a paving joint is no hole), the highest
        for (int k = -1; k <= 1; k++) {
            float at[3] = {G[0] - C * t + C * 0.3f * k, 18, G[1] - C * t - C * 0.3f * k};
            if (aw_world(at, f) && aw_ray(f, down, hit, &id) == 1 && aw_local(hit, hl) && hl[1] > best) best = hl[1];
        }
        off += best < 13.9f || best > 16.4f;
        if (n + 16 < sizeof line)
            n += best > -1e8f ? snprintf(line + n, sizeof line - n, " %g:%.1f", t, best) : snprintf(line + n, sizeof line - n, " %g:NONE", t);
    }
    logf("team arena: bridge deck (rays down from y 18 to 8, t m from fort A's gate along the bridge to fort B's gate; t:y), %d of 24 off the deck "
         "(13.9..16.4):%s", off, line);
}
static void at_grid_log(void) {  // the collision over the layout: a ray down every 50 m and at the spots
    static const float R[5] = {-100, -50, 0, 50, 100};
    float down[3] = {0, -80, 0}, hit[3], hl[3], f[3];
    unsigned id;
    char line[900];
    size_t n = 0;
    for (int i = 0; i < 25 + AT_SPOT_COUNT; i++) {
        float at[3] = {i < 25 ? R[i % 5] : AT_SPOTS[i - 25][0], 45, i < 25 ? R[i / 5] : AT_SPOTS[i - 25][2]};
        int g = aw_world(at, f) ? aw_ray(f, down, hit, &id) : -2;
        if (n + 28 < sizeof line)
            n += g == 1 && aw_local(hit, hl) ? snprintf(line + n, sizeof line - n, " %.0f/%.0f:%.1f", at[0], at[2], hl[1])
                                             : snprintf(line + n, sizeof line - n, " %.0f/%.0f:NONE", at[0], at[2]);
    }
    logf("team arena: ground (ray down from tile-local y 45; x/z:y; the 5 x 5 grid, then A1..A3 B1..B3 bench A bench B middle):%s", line);
    at_bridge_log();
}
static const char *at_rel_name(void *r) {
    return r == g_base + 0x398d3f0 ? "Friend" : r == g_base + 0x398d3f8 ? "Enemy" : r == g_base + 0x398d400 ? "Rival" : r == g_base + 0x398d408 ? "Neutral" : "?";
}
static void at_relation(int on) {  // 16 -> 16 Friend in both relation tables while the Team Arena runs (as finish_relation_patch)
    if (on == g_at_rel) return;
    g_at_rel = on;
    void **at = (void **)(g_base + 0x398d410);
    if (on) logf("team arena: attack relations before: 2 -> 2 %s, 2 -> 16 %s, 16 -> 2 %s", at_rel_name(at[2 * 0x51 + 2]), at_rel_name(at[2 * 0x51 + 16]),
                 at_rel_name(at[16 * 0x51 + 2]));
    for (int t = 0; t < 2; t++) {
        void **e = (void **)(g_base + (t ? 0x399a120 : 0x398d410)) + 16 * 0x51 + 16, *was = *e, *want = on ? (void *)(g_base + 0x398d3f0) : g_at_rel_old[t];
        DWORD old;
        if (on) g_at_rel_old[t] = *at_rel_name(was) != '?' ? was : NULL;
        if (!want || (on && !g_at_rel_old[t]) || !VirtualProtect(e, 8, PAGE_READWRITE, &old)) {
            logf("team arena: %s relation 16 -> 16 (%p, %s) not changed", t ? "enemy" : "attack", was, at_rel_name(was));
            continue;
        }
        *e = want;
        VirtualProtect(e, 8, old, &old);
        logf("team arena: %s relation 16 -> 16: %s -> %s", t ? "enemy (lock-on)" : "attack", at_rel_name(was), at_rel_name(want));
    }
}
static int at_others(void) {  // the other players' characters in our world
    char *wcm = *(char **)(g_base + RVA_WORLD_CHR_MAN), *me = local_player();
    void **set = wcm ? (void **)(wcm + 0x9a40) : NULL;
    if (!set || IsBadReadPtr(set, 8) || IsBadReadPtr(*(void ***)set, 16)) return 0;
    void **vt = *(void ***)set;
    int count = ((int (*)(void *))vt[0])(set), n = 0;
    for (int k = 0; k < count && k < 8; k++) {
        char *c = ((char *(*)(void *, unsigned long long))vt[1])(set, (unsigned long long)k);
        n += c && c != me && !IsBadReadPtr(c, 0x200);
    }
    return n;
}
static u64 at_self(void) { return g_diag.self && g_diag.user ? g_diag.self(g_diag.user) : 0; }
static void at_mine(const char *key, int v) {  // own member data in the island's lobby
    char t[12];
    u64 lobby = our_lobby();
    snprintf(t, sizeof t, "%d", v);
    if (g_diag.set_member && g_steam.mm && lobby) g_diag.set_member(g_steam.mm, lobby, key, t);
}
static int at_theirs(u64 id, const char *key, int def) {  // a member's number (the host reads)
    const char *v = g_diag.get_member && g_steam.mm && g_lobby && id ? g_diag.get_member(g_steam.mm, g_lobby, id, key) : NULL;
    return v && *v ? atoi(v) : def;
}
static const char *at_host(const char *key) {  // the host's lobby data: the host its own copy
    if (g_aw_role == 1) return !strcmp(key, AT_TEAMS_KEY) ? g_at_teams : g_at_game;
    const char *v = g_steam.mm && g_candidate ? g_steam.get_data(g_steam.mm, g_candidate, key) : NULL;
    return v ? v : "";
}
static void at_publish(void) {  // host: the game key from the weapon target and g_at_res
    snprintf(g_at_game, sizeof g_at_game, "%d,%.3s", g_at_wlvl, g_at_res);
    lobby_set(AT_GAME_KEY, g_at_game);
}
// The forts' 12 chests (launcher build_team_tile: Treasure + ObjAct, ObjAct flags AT_CHEST_FLAG + 0..11), not offered
// outside a round's fight and all closed again at its COMMENCE, on every machine (chest_offer_hook, at_chests_frame).
#define AT_CHEST_FLAG 1042397200
#define AT_CHESTS 12
// Arena chests (arena2, owner: they open, nothing drops). An opened treasure box (CSObjActTreasureBoxState, update
// 0x1405d83e0) asks the session at 0x1405d847d (0x140df0e50(session manager [0x143c21ec8], &map block)) whether the
// chest's block is ours: in a session (lobby state 3 or 6) only a block in the "owned by me" set drops its lot
// (0x140576f00 -> the ItemLot chain, 0x14056a5b0); no session: always. The Arena opens a host session at once, and its
// tile (m60_42_39 variant 6 / 8) is owned by nobody, so no chest ever dropped. In an Arena world the host's machine
// drops for its tile (the game hands map items to the members itself); a joiner's stays the game's answer. At most
// AT_CHESTS forced drops a round (arena3: 11 drops in 3 min, three in 2 s: one per chest, the guard against a repeat).
// arena4 (Deck 18:24-18:35, solo, no fight ever started: drops kept coming): a hook on the box state's flag reads
// (0x1405d6750) did not stop the opening, and its flag set (0x1405d6770) never ran for these chests. So: (1) no drop
// while locked, the owner check refuses (the drop is bound to it, verified: 0x1405d847d -> return on 0); (2) arena6:
// no offer while locked, opened chests set back at COMMENCE (chest_offer_hook). Locked = not in a round's fight.
// The chest talisman (lot 1102000016: 8 accessory entries, 125 points each, launcher) gets 8 new talismans from the
// entry talismans' 61 before every drop, so each chest's talisman is uniform over the 61.
static int g_at_chest_drops, g_at_chest_open;  // this round: forced drops; chests opened (bit per chest)
static int at_chests_locked(void) { return g_at_st != AT_FIGHT; }
static void at_chest_talismans(void) {
    static char *row;
    if (!row) {
        char *f = df_param_with("ITEMLOT_PARAM_ST", 1102000016);
        row = f ? df_param_row(f, 1102000016) : NULL;
        if (!row) return (void)logf("arena chests: the talisman lot 1102000016 not found: its 8 talismans stay");
    }
    if (*(int *)(row + 0x20) != 4) return (void)logf("arena chests: lot 1102000016 is not the accessory row (category %d): left", *(int *)(row + 0x20));
    unsigned used[8], n = 0, t = (unsigned)__rdtsc();
    while (n < 8) {
        t = t * 1103515245u + 12345u;
        unsigned id = AW_TALISMANS[(t >> 8) % AW_TAL_N], dup = 0;
        for (unsigned j = 0; j < n; j++) dup |= used[j] == id;
        if (!dup) used[n] = id, *(int *)(row + 4 * n) = (int)id, n++;
    }
    logf("arena chests: the chest talisman from %u %u %u %u %u %u %u %u", used[0], used[1], used[2], used[3], used[4], used[5], used[6], used[7]);
}
static unsigned char chest_owner_hook(char *sm, unsigned *block) {
    unsigned char r = ((unsigned char (*)(char *, unsigned *))(g_base + 0xdf0e50))(sm, block);
    int arena = g_arena_world && block && (*block >> 8) == 0x3c2a27u;
    if (!arena) return r;
    if (g_at && at_chests_locked()) {
        logf("arena chests: a chest's lot on block %08x refused: the chests are locked until the fight is on (state %d)", *block, g_at_st);
        return 0;
    }
    if (!r && g_aw_role != 2 && g_at_chest_drops < AT_CHESTS) r = 1, g_at_chest_drops++;
    if (r) at_chest_talismans();
    logf("arena chests: a chest's lot on block %08x: %s (forced drops this round %d, chests opened mask %03x)", *block,
         r ? "drops here" : "not dropped here (the game's owner check)", g_at_chest_drops, g_at_chest_open);
    return r;
}
// arena6 (owner, 0.5.4: before the fight a chest still opened, dropped nothing, and stayed spent): the flags never gated
// it. A chest is an ObjAct (MSB StateType 5, CSObjActTreasureBoxState vtable 0x142c290e0, its flag AT_CHEST_FLAG + k at
// state +0x10, the state at ObjAct +0xa0, the block at ObjAct +0). The player's loop (0x1405db000) offers only ObjActs
// whose status +0x58 is not 3 (opening) or 4 (done) and that 0x1405d4ef0(ObjAct, character) accepts (call 0x1405db01d):
// refused there while locked, no prompt and no open. The game sets the flag at the open and status 4 at its end
// (0x1405d6429) and never takes a box back to 0; at each COMMENCE every opened chest is set back as the game does for a
// door (status 0, timers +0x48 / +0x68 0, the drop timer state +0x14 -1) and its flag to 0, so it opens and drops again.
static char *g_at_chest_oa[AT_CHESTS];  // each chest's ObjAct, seen by the offer check (checked again before use)
static int at_chest_k(char *oa) {
    if (!oa || IsBadReadPtr(oa, 0xc0) || (*(unsigned *)oa >> 8) != 0x3c2a27u) return -1;
    char *st = *(char **)(oa + 0xa0);
    if (!st || IsBadReadPtr(st, 0x18) || *(void **)st != (void *)(g_base + 0x2c290e0)) return -1;
    unsigned k = *(unsigned *)(st + 0x10) - AT_CHEST_FLAG;
    return k < AT_CHESTS ? (int)k : -1;
}
static unsigned char chest_offer_hook(char *oa, char *chr) {
    int k = g_arena_world ? at_chest_k(oa) : -1;
    if (k >= 0) {
        g_at_chest_oa[k] = oa;
        if (g_at && at_chests_locked()) {
            static DWORD told;
            if (GetTickCount() - told > 10000) told = GetTickCount(), logf("arena chests: chest %d not offered: locked until the fight is on (state %d)", k, g_at_st);
            return 0;
        }
    }
    return ((unsigned char (*)(char *, char *))(g_base + 0x5d4ef0))(oa, chr);
}
static void at_chests_install(void) {
    hook_call(0x5d847d, 0xdf0e50, (void *)chest_owner_hook, "arena chests: the treasure box's owner check");
    hook_call(0x5db01d, 0x5d4ef0, (void *)chest_offer_hook, "arena chests: the ObjAct offer check");
}
static void at_chests_frame(void) {  // opens logged; at COMMENCE the opened chests set back (see above)
    static DWORD next;
    static int phase = -1;  // 1 locked, 0 open for the fight
    DWORD now = GetTickCount();
    char *man = flag_man();
    if ((int)(now - next) < 0 || !man) return;
    next = now + 250;
    int lock = at_chests_locked(), none = 0, rearmed = 0, seen = 0;
    if (!lock && phase == 1)
        for (int k = 0; k < AT_CHESTS; k++) {
            char *oa = g_at_chest_oa[k];
            if (at_chest_k(oa) != k) continue;
            seen++;
            if (*(int *)(oa + 0x58) == 4) {
                *(int *)(oa + 0x58) = 0, *(float *)(oa + 0x48) = 0, *(float *)(oa + 0x68) = 0, *(float *)(*(char **)(oa + 0xa0) + 0x14) = -1.0f, rearmed++;
                logf("arena chests: chest %d was opened outside the fight (or last round): closed again, its lot armed", k);
            }
        }
    for (int k = 0; k < AT_CHESTS; k++) {
        int st = flag_state_in(man, AT_CHEST_FLAG + k);
        if (st < 0) { none++; continue; }
        if (!lock && phase == 1 && st == 1) two_flag(AT_CHEST_FLAG + k, 1, 0);
        else if (st == 1 && !(g_at_chest_open >> k & 1))
            g_at_chest_open |= 1 << k, logf("team arena: chest %d opened (flag %d)%s", k, AT_CHEST_FLAG + k, lock ? " while locked" : "");
    }
    if (lock != phase) {
        if (!lock) g_at_chest_drops = g_at_chest_open = 0;
        logf("team arena: the forts' chests %s (%d chest objects known, %d set back, %d flags without a block)", lock ? "locked until the fight is on" : "open: the fight is on",
             seen, rearmed, none);
        phase = lock;
    }
}
static void at_round_start(char *me, int first) {
    float s[3];
    g_at_out = 0, g_at_fell = 0, g_aw_died = 0;
    at_spot(s);
    at_place(me, s, g_at_slot < g_at ? "team arena round start: fort A" : "team arena round start: fort B");
    arena_refill(me);
    ((void (*)(void))(g_base + 0x60ad60))();  // the flasks filled, as a church does
    aw_pouch_refill("team round start: refill");
    aw_level15("team arena: level 15 at the round start");
    g_at_st = AT_COUNT, g_at_cd = 0, g_at_at = (GetTickCount() + (first ? 500 : 2500)) | 1;
    logf("team arena: round %d: slot %d on its spot, HP and flasks full; the countdown in %d ms", g_at_won + g_at_lost + 1, g_at_slot, first ? 500 : 2500);
}
static void at_begin(char *me, int target) {
    char *pd = aw_pd(), line[200] = "";
    int own = -1;
    g_at_won = g_at_lost = g_at_final = 0, memcpy(g_at_res, "...", 4);
    g_awd_after = g_awd_after2 = 0, g_awd_back_at = g_awd_show_at = g_awd_reshow_at = g_awd_end_at = 0;
    clear_notices();
    at_relation(1);
    if (g_at_slot >= g_at) ((void (*)(void *, int, unsigned char))(g_base + RVA_ADD_SPEFFECT))(me, TEAM_TEST_SPEFFECT, 0);
    aw_level15("team arena: level 15");
    arena_add(me, ARENA_NODEAD);
    if (pd) own = aw_weapon_top(pd, line, sizeof line);
    logf("team arena: begins: slot %d (team %c, %s), own weapons (id:shown level)%s, own highest %d, the players' highest %d; every hand weapon to %d (purple)",
         g_at_slot, g_at_slot < g_at ? 'A' : 'B', g_aw_role == 1 ? "host" : "joiner", line, own, target, AW_WEAPON_TIER);
    if (pd) aw_weapons_tier(pd, 1);
    at_round_start(me, 1);
}
static void at_upkeep(char *me) {  // every 0.5 s in the match: noDead, level 15, team B's effect
    DWORD now = GetTickCount();
    if ((int)(now - g_at_next) < 0) return;
    g_at_next = now + 500;
    if (!speffect_on(me, ARENA_NODEAD)) arena_add(me, ARENA_NODEAD);
    aw_level15("team arena: level 15 again");
    if (g_at_slot >= g_at && our_speffect_active(me) == 0) {
        ((void (*)(void *, int, unsigned char))(g_base + RVA_ADD_SPEFFECT))(me, TEAM_TEST_SPEFFECT, 0);
        logf("team arena: team effect %d was off: put on again", TEAM_TEST_SPEFFECT);
    }
}
static int at_fell(char *me) {  // off the island: out when fighting; put back on the own spot (or the bench)
    if (g_at_st < AT_COUNT) return 0;
    if (g_at_st == AT_FIGHT && !g_at_out) g_at_fell = 1, logf("team arena: off the island: out");
    float s[3];
    at_spot(s);
    at_place(me, s, "back on the own spot (off the island)");
    return 1;
}
static void at_end(const char *why) {
    g_awd_won = g_at_won, g_awd_lost = g_at_lost, g_at_st = AT_OVER;
    aw_end(why);
}
static int at_wait(char *me, DWORD now, int alive) {
    if (!g_at_wait0) {
        char path[MAX_PATH], text[4096];
        next_to_dll(path, sizeof path, "test-settings.toml");
        FILE *f = fopen(path, "rb");
        size_t n = f ? fread(text, 1, sizeof text, f) : 0;
        if (f) fclose(f);
        g_at_wait0 = now | 1, g_at_wait_ms = (DWORD)(cfg_num(text, n, "arena-wait", AW_WAIT_S, 10, 3600) * 1000);
        logf("team arena: waiting for the players (role %s; the host gives up after %lu s)", g_aw_role == 1 ? "host" : "joiner", g_at_wait_ms / 1000);
    }
    static DWORD again;
    if (alive && !g_at_seen) {  // the ready: on the island
        char *pd = aw_pd(), line[200];
        g_at_seen = now | 1, g_at_wlvl = pd ? aw_weapon_top(pd, line, sizeof line) : -1, again = now + 5000;
        at_mine(AT_OUT_KEY, 0), at_mine(AT_READY_KEY, g_at_wlvl);
        logf("team arena: on the island, ready published (weapon level %d)", g_at_wlvl);
    } else if (g_at_seen && (int)(now - again) >= 0)
        again = now + 5000, at_mine(AT_OUT_KEY, 0), at_mine(AT_READY_KEY, g_at_wlvl);  // again every 5 s while waiting
    int others = at_others();
    if (g_aw_role == 1 && g_at_seen && !g_at_teams[0] && (int)(now - g_at_check) >= 0) {  // the host: all four there and ready?
        u64 self = at_self(), ids[5] = {0};
        int n = g_steam.mm && g_lobby ? g_steam.members(g_steam.mm, g_lobby) : 0, k = 0, ready = 0, top = g_at_wlvl;
        g_at_check = now + 500;
        for (int i = 0; g_diag.member && i < n && i < 8; i++) {
            u64 id = g_diag.member(g_steam.mm, g_lobby, i);
            int r = id && id != self ? at_theirs(id, AT_READY_KEY, -100) : -100;
            if (!id || id == self) continue;
            if (k < 5) ids[k] = id;
            k++, ready += r != -100;
            if (r > top) top = r;
        }
        static int told;
        if (told != (k | ready << 4 | others << 8)) told = k | ready << 4 | others << 8, logf("team arena: host: %d other lobby members, %d ready, %d characters in the world", k, ready, others);
        int want = 2 * g_at - 1;  // the others: 3 for 2v2, 5 for 3v3
        if (k == want && ready == want && others >= want && (int)(now - g_at_seen) > 2000) {
            snprintf(g_at_teams, sizeof g_at_teams, "%llx,%llx,%llx,%llx,%llx", ids[0], ids[1], ids[2], ids[3], ids[4]);
            g_at_wlvl = top, memcpy(g_at_res, "...", 4);
            lobby_set(AT_TEAMS_KEY, g_at_teams);
            at_publish();
            g_marked_squad = ~0u;  // lobby_mark again: no more joiners
            logf("team arena: host: %dv%d, teams drawn (lobby order): A = host + the first %d of %s, B = the rest; weapon target %d", g_at, g_at, g_at - 1,
                 g_at_teams, top);
        }
    }
    const char *teams = at_host(AT_TEAMS_KEY), *game = at_host(AT_GAME_KEY);
    int target = -100;
    if (teams[0] && sscanf(game, "%d,", &target) == 1) {
        u64 ids[5] = {0}, self = at_self();
        int slot = g_aw_role == 1 ? 0 : -1;
        sscanf(teams, "%llx,%llx,%llx,%llx,%llx", &ids[0], &ids[1], &ids[2], &ids[3], &ids[4]);
        for (int i = 0; i < 2 * g_at - 1 && slot < 0; i++) if (self && ids[i] == self) slot = i + 1;
        if (slot < 0) {
            notice(11);
            at_end("not in the host's teams");
            return 0;
        }
        g_at_slot = slot;
        at_begin(me, target);
        return 1;
    }
    if (g_aw_role == 1 && (int)(now - g_at_wait0) > (int)g_at_wait_ms) {
        notice(11);  // "Arena search cancelled"
        char why[48];
        snprintf(why, sizeof why, "not all %d players came", 2 * (g_at > 0 ? g_at : 1));
        at_end(why);
    } else if (notices_idle())
        notice(10);  // "Searching for an opponent..."
    return 0;
}
// The host: a round is decided once a whole team is out (its own out flag, the others' member data).
static void at_decide(int round) {
    u64 ids[5] = {0};
    sscanf(g_at_teams, "%llx,%llx,%llx,%llx,%llx", &ids[0], &ids[1], &ids[2], &ids[3], &ids[4]);
    int a = g_at_out, b = 1;  // ids[0 .. g_at-2] the host's team, the rest team B
    for (int i = 0; i < 2 * g_at - 1; i++)
        if (at_theirs(ids[i], AT_OUT_KEY, 0) != round) *(i < g_at - 1 ? &a : &b) = 0;
    if (!a && !b) return;
    g_at_res[round - 1] = a && b ? 'D' : a ? 'B' : 'A';
    at_publish();
    logf("team arena: host: round %d decided: %s", round, a && b ? "both teams out (a draw)" : a ? "team B" : "team A");
}
static int at_frame(char *me) {
    DWORD now = GetTickCount();
    int alive = df_hp(me) > 0, round = (g_at_res[0] != '.') + (g_at_res[1] != '.') + (g_at_res[2] != '.') + 1;
    aw_shows(now);
    aw_down_frame(me);
    at_chests_frame();
    if (g_at_st == AT_OVER) return 0;
    if (g_at_st == AT_WAIT) return at_wait(me, now, alive);
    int others = g_at_st <= AT_ROUND_OVER ? at_others() : 0;
    if (g_at_st <= AT_ROUND_OVER) {
        if (others >= 2 * g_at - 1) g_at_gone = 0;
        else if (!g_at_gone) g_at_gone = now | 1;
        else if ((int)(now - g_at_gone) > 10000) {
            notice(12);  // "Your opponent has left the Arena"
            at_end("a player is gone (10 s with fewer others than the teams have)");
            return 0;
        }
    }
    if (alive) at_upkeep(me);
    if (alive && (g_at_st != AT_FIGHT || g_at_out)) aw_hold_hp(me);
    switch (g_at_st) {
    case AT_COUNT:
    case AT_FIGHT: {
        if (g_at_st == AT_COUNT && aw_count_held(others < 2 * g_at - 1, &g_at_at, g_at_cd, now)) return 0;
        if (g_at_st == AT_COUNT && (int)(now - g_at_at) >= 0)
            for (int k = (int)((now - g_at_at) / 1000); g_at_cd <= k && g_at_cd < 4; g_at_cd++) {
                static const char *const DIGIT[3] = {"countdown 3", "countdown 2", "countdown 1"};
                if (g_at_cd < 3) arena_banner(AW_COUNT_ROW + g_at_cd, DIGIT[g_at_cd]);
                else arena_banner(1200, "COMMENCE: the round is on"), g_at_st = AT_FIGHT, g_at_at = now, g_aw_died = 0, g_at_fell = 0, g_aw_floor = 0,
                     logf("team arena: round %d: fight (HP no longer held)", round);
            }
        if ((int)(now - g_at_check) < 0) return 0;
        g_at_check = now + 200;
        if (g_at_st == AT_FIGHT && now - g_at_at >= 1000) {
            int hp = df_hp(me), down = me[0x710] == 1;
            if (!g_at_out && (g_aw_died || g_at_fell || g_aw_floor || (hp >= 0 && hp <= 1) || down)) {
                g_at_out = 1, g_at_bench_at = (now + AW_FADE_MS) | 1;  // teams7: the scene seen as long as the duel's (was 2 s)
                at_mine(AT_OUT_KEY, round);
                arena_banner(3000, "YOU DIED: out for this round");
                logf("team arena: round %d: out (HP %d, downed %d, died %d, off the island %d, HP floor hit %d): to the bench in %d s", round, hp, down, g_aw_died,
                     g_at_fell, g_aw_floor, AW_FADE_MS / 1000);
                if (hp == 1 && !down && !g_aw_died && !g_at_fell) aw_go_down(me, "team arena");
            }
            g_aw_died = g_at_fell = g_aw_floor = 0;
            if (g_at_out && g_at_bench_at && (int)(now - g_at_bench_at) >= 0 && alive) {
                float s[3], p[3], l[3];
                at_spot(s);
                if (!df_chr_pos(me, p) || !aw_local(p, l) || (l[0] - s[0]) * (l[0] - s[0]) + (l[2] - s[2]) * (l[2] - s[2]) > 9)
                    at_place(me, s, "team arena: out: on the bench");
            }
            if (g_aw_role == 1 && g_at_res[round - 1] == '.') at_decide(round);
        }
        // the round's winner, as the host published it
        char res[4] = "...";
        int target;
        if (sscanf(at_host(AT_GAME_KEY), "%d,%3s", &target, res) != 2 || res[round - 1] == '.' || !res[round - 1]) return 0;
        memcpy(g_at_res, res, 4);
        char mine = g_at_slot < g_at ? 'A' : 'B', w = res[round - 1];
        int i_lost = w != 'D' && w != mine, draw = w == 'D', draws = (res[0] == 'D') + (res[1] == 'D') + (res[2] == 'D');
        g_at_won += !draw && !i_lost, g_at_lost += i_lost;
        g_at_final = round >= ARENA_ROUNDS;
        logf("team arena: round %d to %s, rounds won %d, lost %d, drawn %d", round, draw ? "nobody (a draw)" : i_lost ? "the other team" : "our team", g_at_won,
             g_at_lost, draws);
        if (!draw && (!i_lost || !g_at_out)) arena_banner(i_lost ? 3000 : 1060, i_lost ? "YOU DIED: round lost" : "RIVAL FELLED: round won");
        if (g_at_final)
            g_awd_after = ARENA_TEXT_ROW + 6 + (g_at_won < 3 ? g_at_won : 3), g_awd_after2 = g_at_won > g_at_lost ? 4000 : g_at_won < g_at_lost ? 4010 : 0;
        else  // the duel's round texts, as long as no round was drawn
            g_awd_after = draws ? 0 : ARENA_TEXT_ROW + (round == 1 ? i_lost : g_at_won == 2 ? 2 : g_at_won == 1 ? (i_lost ? 4 : 3) : 5), g_awd_after2 = 0;
        g_awd_final = g_at_final;
        g_at_st = AT_ROUND_OVER, g_at_fade_at = (now + AW_FADE_MS) | 1, g_at_move_at = (now + AW_FADE_MS + 700) | 1;
        return 0;
    }
    case AT_ROUND_OVER:
        if (g_at_fade_at && (int)(now - g_at_fade_at) >= 0) g_at_fade_at = 0, arena_fade(1.0f, 0.5f, 1, "the round is over");
        if ((int)(now - g_at_move_at) < 0 || !alive) return 0;  // a dead one waits for the game's revive
        g_awd_back_at = (now + 800) | 1, g_awd_show_at = (now + 1300) | 1;
        if (!g_at_final) return at_round_start(me, 0), 1;
        {
            float s[3];
            g_at_out = 0;
            at_spot(s);
            at_place(me, s, "team arena: decided: the own spot");
            arena_refill(me);
        }
        g_at_st = AT_RESULT, g_awd_reshow_at = (now + 1300 + AW_RESULT_MS / 2) | 1, g_awd_end_at = (now + 1300 + AW_RESULT_MS) | 1;
        return 1;
    case AT_RESULT:
        if ((int)(now - g_awd_end_at) >= 0) at_end("the match is decided");
        return 0;
    }
    return 0;
}
// arena2 (Deck 17:09-17:12: a second Team Arena entry kept the first one's wait start, 600 s from 17:02:12): one match's
// state, cleared when the island is left, when the Arena is called off (aw_cancel) and when a new Arena world begins.
static void at_reset(void) {
    g_at_st = AT_WAIT, g_at_slot = -1, g_at_out = g_at_cd = g_at_fell = g_at_won = g_at_lost = g_at_final = 0;
    g_at_seen = g_at_gone = g_at_wait0 = g_at_at = g_at_next = g_at_check = 0, g_at_teams[0] = g_at_game[0] = 0;
    g_at_fade_at = g_at_move_at = g_at_bench_at = 0, g_at_chest_drops = g_at_chest_open = 0;
    memset(g_at_chest_oa, 0, sizeof g_at_chest_oa);
    memcpy(g_at_res, "...", 4);
}
static void at_left(void) {  // the island is left (aw_duel_left)
    if (g_aw_role == 2 && g_at_st >= AT_COUNT && g_at_st <= AT_ROUND_OVER) notice(12), logf("team arena: the host's world is gone mid-match");
    logf("team arena: left the island (role %d, slot %d, state %d, rounds won %d, lost %d)", g_aw_role, g_at_slot, g_at_st, g_at_won, g_at_lost);
    at_relation(0);
    at_reset();
}
// arena5 (0.5.4 Deck 19:27:02: a hit stopped at HP 1 and the round went on, a flask before the 0.2 s check): the floor hit
// itself is the out, and in a round's fight the down starts in the same frame (aw_go_down); the round's check counts it.
static void arena_floor_hit(char *me) {
    if (!g_arena_world || !me) return;
    g_aw_floor = 1;
    if (g_at ? g_at_st == AT_FIGHT && !g_at_out : g_awd == AWD_FIGHT) aw_go_down(me, g_at ? "team arena (HP floor)" : "arena-world duel (HP floor)");
}

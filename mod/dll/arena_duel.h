// arena-world duel (0.4.3-arena7; owner 2026-12-11): two players, 1v1 on the island of arena_world.h, three rounds.
// Entry (both players: the Arena entry, row 103): the start request is held (step set back to None)
// and Steam is asked once for lobbies with proto AW_PROTO and our version (lobby_search_frame, as an invasion search).
//  - one found: role 2, the joiner. The invasion's own way in: join_frame joins it, move_force takes the host's start
//    block and generator results and goes to MoveMapStart (no SingleStart, no intro cutscene), the team effect 90071610
//    (changeTeamType 16, the invader's hostility) is put on at arrival as for every invader;
//  - none: role 1, the host. The held start is let go as the party host's is (context mode 1, set-step 12 SingleStart);
//    the island world of arena_world.h; the host session opens as a "Solo + invaders" host's (g_players_choice 1: one
//    invader slot) and its lobby carries proto AW_PROTO. No opponent within arena-wait seconds (test-settings.toml,
//    default AW_WAIT_S): the notice "Arena search cancelled" and the game's game over back to the Roundtable Hold.
// The duel, each machine for its own character (the hub Arena's pieces: hub_arena.h):
//  - level 15 at the arrival and at every round start (arena_level_up / level_apply);
//  - noDead 90071614 (HP stops at 1); HP 1 or downed, a death that came anyway (the game's revive) or a fall off the
//    island is a lost round; the count goes to the other machine (arena_set / arena_get, key ARENA_KEY);
//  - round start: the own spot (host north, joiner south, 10 m from the middle), HP full (arena_refill), flasks
//    filled (0x60ad60, as a church), then the countdown 3, 2, 1 (FeTextEffectParam AW_COUNT_ROW..+2) and COMMENCE
//    (1200); until it ends HP is held at its maximum every frame, so no hit takes anything off;
//  - always three rounds; after each the game's YOU DIED (3000) / RIVAL FELLED (1060), black, the spot, the round's
//    banner (ARENA_TEXT_ROW..+5); after the third VICTORY (4000) / DEFEAT (4010) and "You won N of 3 rounds"
//    (ARENA_TEXT_ROW+6+N) held AW_RESULT_MS (shown again halfway), then back to the Roundtable Hold: the joiner by
//    join_over (the invasion's way home: Unregister, gm+0xaf1), the host by the game's game over (0x6af900, arena6);
//  - weapons: the hub's weapons are kept through the start's loadout reset (aw_setup_hook); every hand weapon goes to
//    purple (aw_weapons_tier, AW_WEAPON_TIER; the key AW_LVL_KEY is only the ready now);
//  - the opponent gone 10 s (its character not in our world): a notice, then back to the Roundtable Hold; while it is
//    gone the countdown is held (aw_count_held).
#define AW_WAIT_S 180
#define AW_RESULT_MS 12000
#define AW_COUNT_ROW (ARENA_TEXT_ROW + 10)  // launcher (AW_COUNT_ROWS): "3", "2", "1"
#define AW_LVL_KEY "nrpvp_awlvl"
#define AW_FADE_MS 5000  // a round's end: our fade to black this long after YOU DIED / RIVAL FELLED (teams6: the death is seen first)
#define AW_EMPTY_WEAPON 110000  // the game's empty weapon slot (0x1401f46f0)
#define AW_WEAPON_TIER 2        // owner (teams7): every hand weapon purple, raised or lowered (0 grey, 1 blue, 2 purple, 3 gold)
enum { AWD_WAIT, AWD_COUNT, AWD_FIGHT, AWD_ROUND_OVER, AWD_RESULT, AWD_OVER };
static int g_awd, g_awd_cd, g_awd_lost, g_awd_won, g_awd_final, g_awd_after, g_awd_after2, g_awd_fell, g_awd_wlvl, g_awd_wlvl_done;
static DWORD g_awd_at, g_awd_seen, g_awd_gone, g_awd_wait0, g_awd_wait_ms, g_awd_next, g_awd_round_next;
static DWORD g_awd_fade_at, g_awd_move_at, g_awd_back_at, g_awd_show_at, g_awd_reshow_at, g_awd_end_at;
static unsigned g_aw_from;  // the lobby list request count when the island host search began
static unsigned g_aw_hub_weapons[6];         // the hub's hand weapons at the Arena entry (aw_hub_snapshot)
static int g_aw_hub_kept, g_aw_hub_restore;  // taken; to be equipped again once back in the hub
static void aw_hub_snapshot(void);

// --- Entry ------------------------------------------------------------------------------------------------------------
static void aw_entry_reset(void) { g_awd_wait0 = g_awd_seen = g_awd_gone = 0, g_aw_down = 0, at_reset(); }
static void aw_cancel(const char *why, int shown) {
    logf("arena-world: the Arena is called off (%s): role %d, entry %d, search %d, join %d", why, g_aw_role, g_aw_entry, g_searching, g_join);
    g_aw_entry = 0;
    if (g_aw_role == 2 && g_searching) {
        if (g_join == 1 || g_join == 2) join_over(why);  // a joined session is left (and the search ended)
        else toggle_search(why);
    }
    if (g_aw_role == 1) g_level_set = 0;  // a host's level: the next start sets it anew
    g_aw_hub_restore = g_aw_hub_kept;     // no change in the hub: nothing to equip
    g_aw_role = 0, g_arena_world = 0, g_awd = AWD_WAIT, g_awd_wait0 = g_awd_seen = g_awd_gone = 0;
    at_reset();
    clear_notices();
    if (shown) notice(11);
}
static void aw_entry_request(int team) {  // fill_context_hook: the Arena entry; team = the Arena type (0 1v1, 2 / 3 the Team Arena)
    int again = g_aw_entry == 2 && g_searching;
    g_aw_entry = again ? 3 : 1;
    if (!again) g_at = team;
    if (!again && team) {  // test: team-test-size = 1 makes the 2v2 / 3v3 types 1v1 on the forts (the host A, one joiner B)
        char path[MAX_PATH], text[4096];
        next_to_dll(path, sizeof path, "test-settings.toml");
        FILE *f = fopen(path, "rb");
        size_t n = f ? fread(text, 1, sizeof text, f) : 0;
        if (f) fclose(f);
        if (cfg_num(text, n, "team-test-size", 0, 1, 1) == 1) g_at = 1;
        logf("team arena: team size %d (%dv%d)%s", g_at, g_at, g_at, g_at == 1 ? ", team-test-size = 1 in the test settings" : "");
    }
    logf("arena-world: the %s entry: %s%s%s", g_at ? "Team Arena" : "Arena", again ? "chosen again while the search runs: it is called off"
                                                   : "an island host is searched for first (proto ", again ? "" : AW_ROLE_PROTO,
         again ? "" : "); none: this player starts the island and hosts");
}
static void aw_search_start(void) {  // the Nightfarer chosen: the search begins
    if (g_party) party_end("Arena chosen");
    if (g_stop_pending) finish_pending_stop(1);
    g_aw_entry = 2, g_aw_role = 2;
    aw_hub_snapshot();
    join_test_start();  // the invasion's search state: no candidate yet, an invader (not an ally)
    g_searching = 1;
    lobby_search_reset();
    set_network(1);
    g_aw_from = g_list_count;
    clear_notices();
    notice(10);
    logf("arena-world: searching for an island host (lobby proto %s, version %s; network %s)", AW_ROLE_PROTO, MOD_VERSION, g_network_on ? "up" : "NOT up");
}
// The Nightfarer first (owner, teams6: no hero select before the Arena; the game has none for a solo start either, the
// hub's "Change Nightfarer" is the Roundtable's talk t601001000 -> OpenChangeCharacterMenu, 0x140fd3fe0): that talk
// command's own function opens the menu here. It asks no talk of its own: 0x140869f00 queues the menu job on the menu
// manager *(0x143c149d8)+0xa0 and gives back its handle (16 bytes; 0x140fd3fe0 adds the menu type 0x23 at +0x10 and in
// 0x144433be8, as for the talk's "is menu open"). 0x140867550(handle): the menu is the manager's current one (+0x100,
// +0x180). Once it was open and is closed (or it never opened in 5 s), the search begins (g_aw_entry 4 meanwhile).
static unsigned long long g_aw_hero_menu[3];
static DWORD g_aw_hero_at;
static int g_aw_hero_seen;
static void aw_entry_start(void) {  // the start set back to None (or the machine stayed idle): the Nightfarer menu
    if (g_aw_entry == 3) return aw_cancel("the Arena chosen again", 1);
    if (memcmp(g_base + 0xfd3fe0, "\x40\x53\x48\x83\xec\x30\x48\x8b\xd9\x48\x8d\x4c\x24\x20\xe8", 15) ||
        memcmp(g_base + 0x867550, "\x48\x8b\x11\x48\x85\xd2", 6)) {
        logf("arena-world: the Nightfarer menu: code not as expected, not opened");
        return aw_search_start();
    }
    memset(g_aw_hero_menu, 0, sizeof g_aw_hero_menu);
    ((void (*)(void *))(g_base + 0xfd3fe0))(g_aw_hero_menu);
    g_aw_entry = 4, g_aw_hero_at = GetTickCount() | 1, g_aw_hero_seen = 0;
    logf("arena-world: the Nightfarer menu requested (handle %llx %llx, type %u); the search begins once it is closed", g_aw_hero_menu[0],
         g_aw_hero_menu[1], (unsigned)g_aw_hero_menu[2]);
}
static void aw_hero_frame(void) {  // the idle step while g_aw_entry is 4
    int open = ((unsigned char (*)(void *))(g_base + 0x867550))(g_aw_hero_menu) != 0;
    if (open && !g_aw_hero_seen) g_aw_hero_seen = 1, logf("arena-world: the Nightfarer menu is open");
    if (open || (!g_aw_hero_seen && GetTickCount() - g_aw_hero_at < 5000)) return;
    logf("arena-world: the Nightfarer menu %s", g_aw_hero_seen ? "is closed" : "did not open within 5 s");
    aw_search_start();
}
// The idle step while the search runs (hub). 1 = the step was changed (the game's step is not run this frame).
static int aw_entry_idle(char *ctrl) {
    if (g_join == 3) return aw_cancel("the join did not work out", 1), 0;
    if (!g_searching) return aw_cancel("the search was ended", 1), 0;
    if (g_join >= 1 || g_candidate) return 0;  // joining: join_frame / move_force carry on, as an invasion's
    if (g_list_count <= g_aw_from || g_list_call) return 0;  // the first answer not in yet
    // a search finished, nobody there: host
    g_searching = 0;
    lobby_search_reset();
    set_network(0);  // the island's host_expedition brings it up again with the host session, as a normal start
    char *ctx = party_ctx(ctrl);
    if (!ctx) return aw_cancel("the start context not as expected", 1), 0;
    g_aw_role = 1, g_aw_entry = 0;
    g_players_choice = 1;  // Solo + invaders: host_test_start opens a host session, one invader slot (lobby_mark)
    ((void (*)(void *, unsigned char))(*(void ***)ctx)[0x48 / 8])(ctx, 1);  // the solo path, as the party host's start
    clear_notices();
    logf("arena-world: no island host waiting: this player starts the island (SingleStart, context mode %u) and hosts the duel (lobby proto %s)",
         (unsigned char)ctx[0x9d], AW_ROLE_PROTO);
    ((void (*)(void *, int))(*(void ***)ctrl)[QM_CTRL_VT_SET_STEP])(ctrl, 12);
    return 1;
}

// --- Weapons ----------------------------------------------------------------------------------------------------------
// ChrAsm (player data +0x270): 0x1403818c0(asm, i) the weapon id of hand slot i (0..5, the ids at +0x9c, the slot through
// 0x140381220 as 0x140381890 reads the handles). An id is the EquipParamWeapon row (a multiple of 100) + the level:
// 0x140ea7fc0(ref, id) puts the row at ref+8 and the ReinforceParamWeapon row (reinforceTypeId +0xda + level) at
// ref+0x20 (0x140ea9a60). The weapon's level as the game shows it: rarity (row +0x240) + level (0x1406a4c00, the
// colour: 0 grey [Common], 1 blue [Uncommon], 2 purple [Rare], 3 gold [Legendary], as the rows' names); the reinforce
// rows go to rarity + level 3 (legendary).
static int aw_weapon_valid(unsigned id) { return (int)id > 0 && id != AW_EMPTY_WEAPON; }
static unsigned aw_weapon_id(char *pd, int i) { return ((unsigned (*)(char *, int))(g_base + 0x3818c0))(pd + 0x270, i); }
static char *aw_weapon_row(unsigned id, int *reinforced) {
    _Alignas(16) unsigned ref[16] = {0};
    ((void (*)(unsigned *, unsigned))(g_base + 0xea7fc0))(ref, id);
    if (reinforced) *reinforced = *(void **)(ref + 8) != NULL;
    return *(char **)(ref + 2);
}
static char *aw_pd(void) {
    char *ps = *(char **)(g_base + 0x3c078d0), *pd = ps ? *(char **)(ps + 8) : NULL;
    return pd && !IsBadReadPtr(pd, 0x400) ? pd : NULL;
}
static int aw_weapon_top(char *pd, char *line, size_t cap) {  // the highest shown level of the 6 hand weapons, -1 none
    int top = -1;
    size_t n = 0;
    line[0] = 0;
    for (int i = 0; i < 6; i++) {
        unsigned id = aw_weapon_id(pd, i);
        char *row = aw_weapon_valid(id) ? aw_weapon_row(id, NULL) : NULL;
        int lv = row ? (unsigned char)row[0x240] + (int)(id % 100) : -1;
        if (lv > top) top = lv;
        if (n + 24 < cap) n += snprintf(line + n, cap - n, " %u:%d", id, lv);
    }
    return top;
}
// Each hand weapon to the shown level AW_WEAPON_TIER (raised or lowered), as the smithing table's commit does:
// 0x1408093b0 -> 0x1401f3500(EquipGameData pd+0x1d8, inventory index, new id) swaps the item's id and equips it again,
// then 0x14066eff0(local character) refreshes the character. The inventory index of slot i: 0x1401f2130(pd+0x1d8, i).
// A level without a reinforce row: the nearest one towards the tier. A rarity above the tier (gold base, level 0
// already) cannot go lower: kept, logged.
// Gold-base weapons shown purple (arena2, owner): EquipParamWeapon rarity +0x240 3 -> 2 in memory for the 34 rows with
// rarity 3 (the 26 [Legendary] and the heroes' 8 [Libra] copies; reinforce types 400 / 3400 with level 0 only) while in
// an Arena, back to 3 in the hub. The rarity is the shown colour and level (rarity + level, 0x1406a4c00); attack comes
// from the row's base values and its reinforce type (unchanged), so the PvP damage cut for gold weapons (GOLD_PVP_PCT,
// invasion.c) stays the one difference and is applied once (aw_gold_purpled tells it the row was gold).
static const unsigned AW_GOLD_IDS[] = {2140000,  3090000,  3100000,  3140000,  3150000,  3170000,  4020000,  4050000,  4080000,
                                       4100000,  6040000,  7100000,  8100000,  9020000,  11150000, 12200000, 13030000, 15040000,
                                       15110000, 16090000, 17010000, 20060000, 21060000, 23050000, 33090000, 35090000, 42000000,
                                       70214000, 70315000, 70902000, 71115000, 71504000, 71609000, 72305000};
#define AW_GOLD_COUNT (sizeof AW_GOLD_IDS / sizeof *AW_GOLD_IDS)
static char *g_aw_gold_rows[AW_GOLD_COUNT];  // rows set to purple (NULL: not changed)
// arena4 (owner: the frame went purple, the damage stayed gold): the base attack too, x 100 / 114 (GOLD_PVP_PCT's
// purple -> gold step) while in an Arena: physical, magic, fire, lightning (+0xc8..+0xce, u16) and holy (+0x18c),
// checked against the regulation's rows (4050000: 117 61 0 0). The shown AR and every hit (PvE too) follow; the PvP
// cut no longer applies to these rows there (gold_hit). Back with the rarity.
static const unsigned short AW_GOLD_ATK[5] = {0xc8, 0xca, 0xcc, 0xce, 0x18c};
static unsigned short g_aw_gold_atk[AW_GOLD_COUNT][5];
// arena6 (owner: still too strong): the factor per weapon instead of 100 / 114, so its AR (level 15 heroes' stats, the
// ER formula with CalcCorrectGraph / AttackElementCorrectParam) is the median tier-2 purple's of its weapon type,
// capped at 1000 (Mohgwyn, the scepter: below the median already). And the gold reinforce rows 400 / 3400 (only these
// 34 weapons) take the flat part of their skills (isAddBaseAtk) at baseAtkRate 1.8 where a purple's row has 1.5.
#define REINFORCE_BASE_ATK_RATE 0x7c  // ReinforceParamWeapon baseAtkRate (f32; rows 300 1.5, 400 / 3400 1.8 in the regulation)
static const unsigned short AW_GOLD_FBASE[AW_GOLD_COUNT] = {843, 984, 849, 854, 851, 866, 849, 882, 871, 845, 869, 859, 908, 805, 820, 821, 795, 843, 843, 842, 1000, 807, 803, 838, 1000, 1000, 963, 843, 851, 805, 820, 843, 842, 838};
static unsigned aw_gold_fbase(int weapon) {
    for (unsigned i = 0; i < AW_GOLD_COUNT; i++)
        if ((unsigned)weapon == AW_GOLD_IDS[i] && g_aw_gold_rows[i]) return AW_GOLD_FBASE[i];
    return 1000;
}
static int aw_gold_on(void) {
    for (unsigned i = 0; i < AW_GOLD_COUNT; i++)
        if (g_aw_gold_rows[i]) return 1;
    return 0;
}
static float g_aw_gold_rate[2];  // the reinforce rows' baseAtkRate before (0: not changed)
static void aw_gold_rate(int on) {
    static const int ROWS[2] = {400, 3400};
    char *f = df_param_with("REINFORCE_PARAM_WEAPON_ST", 400);
    for (int i = 0; i < 2; i++) {
        char *r = f ? df_param_row(f, ROWS[i]) : NULL;
        if (!r || IsBadWritePtr(r + REINFORCE_BASE_ATK_RATE, 4)) continue;
        float *v = (float *)(r + REINFORCE_BASE_ATK_RATE);
        if (on && *v > 1.5f) {  // again after a param reload
            if (!g_aw_gold_rate[i]) g_aw_gold_rate[i] = *v;
            logf("arena-world: reinforce row %d: baseAtkRate %.2f -> 1.50", ROWS[i], *v), *v = 1.5f;
        }
        if (!on && g_aw_gold_rate[i]) *v = g_aw_gold_rate[i], g_aw_gold_rate[i] = 0, logf("arena-world: reinforce row %d: baseAtkRate back to %.2f", ROWS[i], *v);
    }
}
static int aw_gold_purpled(const char *row) {
    for (unsigned i = 0; row && i < AW_GOLD_COUNT; i++)
        if (g_aw_gold_rows[i] == row) return 1;
    return 0;
}
static void aw_gold_purple(int on, const char *why) {
    int n = 0;
    for (unsigned i = 0; i < AW_GOLD_COUNT; i++) {
        char *row = on ? aw_weapon_row(AW_GOLD_IDS[i], NULL) : g_aw_gold_rows[i];
        if (!row || IsBadWritePtr(row + 0x240, 1)) continue;
        if (on && (unsigned char)row[0x240] == 3) {
            row[0x240] = 2, g_aw_gold_rows[i] = row, n++;
            for (int k = 0; k < 5; k++) {
                unsigned short *a = (unsigned short *)(row + AW_GOLD_ATK[k]);
                g_aw_gold_atk[i][k] = *a, *a = (unsigned short)((*a * AW_GOLD_FBASE[i] + 500) / 1000);
            }
        }
        if (!on && (unsigned char)row[0x240] == 2) {
            row[0x240] = 3, n++;
            for (int k = 0; k < 5; k++) *(unsigned short *)(row + AW_GOLD_ATK[k]) = g_aw_gold_atk[i][k];
        }
        if (!on) g_aw_gold_rows[i] = NULL;
    }
    aw_gold_rate(on);
    if (n) logf("arena-world: %s: %d gold weapon rows %s", why, n, on ? "purple (rarity 3 -> 2, base attack x the weapon's factor)" : "gold again (rarity 2 -> 3, base attack back)");
}
// refresh 0: in a map load (no live character); 1: a reset / round; 2: the check every second (arena4, owner: weapons
// from the chests too), logged only when it changes a level
static void aw_weapons_tier(char *pd, int refresh) {
    int changed = 0;
    for (int i = 0; i < 6; i++) {
        unsigned id = aw_weapon_id(pd, i);
        char *row = aw_weapon_valid(id) ? aw_weapon_row(id, NULL) : NULL;
        if (!row) continue;
        int rarity = (unsigned char)row[0x240], lv = (int)(id % 100), want = AW_WEAPON_TIER - rarity, ok = 0;
        if (want < 0) {
            if (refresh != 2) logf("arena-world: weapon slot %d: %u (rarity %d + level %d) above the tier %d: kept (no lower level)", i, id, rarity, lv, AW_WEAPON_TIER);
            continue;
        }
        while (want != lv && (aw_weapon_row(id - lv + want, &ok), !ok)) want += want > lv ? -1 : 1;  // a level with a reinforce row only
        if (want == lv) continue;
        int idx = ((int (*)(char *, int))(g_base + 0x1f2130))(pd + 0x1d8, i);
        if (idx < 0) {
            logf("arena-world: weapon slot %d (%u): no inventory index, level not changed", i, id);
            continue;
        }
        ((void (*)(char *, int, unsigned))(g_base + 0x1f3500))(pd + 0x1d8, idx, id - lv + want);
        changed = 1;
        logf("arena-world: weapon slot %d: %u (rarity %d + level %d) -> %u (shown level %d), now %u", i, id, rarity, lv, id - lv + want, rarity + want,
             aw_weapon_id(pd, i));
    }
    char *me = local_player();
    if (changed && me && refresh) ((void (*)(char *))(g_base + 0x66eff0))(me);
    if (refresh != 2 || changed) logf("arena-world: hand weapons at the tier %d: now %u %u %u %u %u %u", AW_WEAPON_TIER, aw_weapon_id(pd, 0), aw_weapon_id(pd, 1), aw_weapon_id(pd, 2),
         aw_weapon_id(pd, 3), aw_weapon_id(pd, 4), aw_weapon_id(pd, 5));
}
// The start's loadout reset, 0x140202aa0(GameDataMan, player data, CharaInitParam id), called by SingleSetup (step 18,
// 0x140b4c54e / 0x140b4c679) and HeroReSelectWait (15, 0x140b4c778): 0x14020d090 empties the inventory and ChrAsm (the
// borrowed Sparring Grounds gear goes back here: TutorialBody 301905), then 0x1402057b0 equips the class's weapons. For
// an arena-world start the 6 hand weapons from before are added and equipped again the way 0x1402057b0 does it:
// 0x1406a04f0(gaitem manager *(0x143c131c8), &tmp, id, 1), 0x1406c1b90 (move), 0x1401f0160 (EquipGameData::
// AddInventoryEquip) -> inventory index, 0x1401f3430(pd+0x1d8, slot, index, 0, 1), 0x1406c1c80 (release).
// Equip the 6 hand weapons of keep where the slot holds another id (keep[i] valid), as 0x1402057b0 equips; logged.
static int aw_equip_kept(char *pd, const unsigned keep[6], const char *why, int refresh) {  // refresh 0: in a map load (no live character)
    char *gm = *(char **)(g_base + 0x3c131c8), line[600];  // arena7: 300 cut the 6th slot's part off the log
    size_t n = 0;
    int added = 0;
    for (int i = 0; i < 6; i++) {
        unsigned now = aw_weapon_id(pd, i);
        if (n + 48 < sizeof line) n += snprintf(line + n, sizeof line - n, " %d: %u -> %u", i, keep[i], now);
        if (!aw_weapon_valid(keep[i]) || keep[i] == now || !gm) continue;
        unsigned tmp = 0, h = 0;
        void *r = ((void *(*)(char *, unsigned *, unsigned, int))(g_base + 0x6a04f0))(gm, &tmp, keep[i], 1);
        ((void *(*)(unsigned *, void *))(g_base + 0x6c1b90))(&h, r);
        ((void (*)(unsigned *))(g_base + 0x6c1c80))(&tmp);
        int idx = ((int (*)(char *, unsigned *, int, int, int, int, int))(g_base + 0x1f0160))(pd + 0x1d8, &h, 1, 0, 1, 0, 0);
        if (idx >= 0) ((void (*)(char *, int, int, int, int))(g_base + 0x1f3430))(pd + 0x1d8, i, idx, 0, 1), added++;
        ((void (*)(unsigned *))(g_base + 0x6c1c80))(&h);
        if (n + 48 < sizeof line) n += snprintf(line + n, sizeof line - n, " (kept: index %d, now %u)", idx, aw_weapon_id(pd, i));
    }
    char *me = local_player();
    if (added && me && refresh) ((void (*)(char *))(g_base + 0x66eff0))(me);
    logf("arena-world: %s (gaitem manager %s): hand weapons wanted -> found:%s; %d equipped again; now %u %u %u %u %u %u", why, gm ? "there" : "NOT there",
         line, added, aw_weapon_id(pd, 0), aw_weapon_id(pd, 1), aw_weapon_id(pd, 2), aw_weapon_id(pd, 3), aw_weapon_id(pd, 4), aw_weapon_id(pd, 5));
    return added;
}
// The pouch (teams7, owner: the Sparring Grounds' goods do not come along). The resets empty the inventory and the 18
// quick item slots (0x14020d090: 0x1401f6660, 0x1401f7620), as every expedition start and the hub's load do (vanilla:
// borrowed goods stay in the Sparring Grounds). For an Arena the goods in the quick slots are put back after a reset the
// way the start's class goods are (0x140204e80): 0x1406a02f0(gaitem manager, &handle, goods id), 0x1401f0160(pd+0x1d8,
// &handle, count, handle byte 4, 0, 0) -> inventory index, 0x1406c1c80 (release), 0x1401f3960(pd+0x1d8, slot, index),
// then 0x1401f3990 (the chosen slot). The slots: EquipItemData pd+0x420, slot s (0x20..0x31) {handle, inventory index}
// at +8 + (s - 0x20) * 8 (0x1401f7840), its inventory at +0x98; a goods handle 0xb0000000 | id; the count 0x1401f5ca0(
// inventory, index). Only goods the Sparring Grounds lend (EquipParamGoods +0x49 bit 3, 0x140e8d840): no flask twice.
typedef struct { unsigned id[18], n[18]; } aw_pouch;
static void aw_pouch_read(char *pd, aw_pouch *p) {
    char *eid = pd + 0x420, *inv = *(char **)(eid + 0x98);
    for (int s = 0; s < 18; s++) {
        unsigned h = *(unsigned *)(eid + 8 + s * 8);
        int idx = *(int *)(eid + 12 + s * 8);
        _Alignas(16) int ref[4] = {-1, 0, 0, 0};
        p->id[s] = p->n[s] = 0;
        if (h >> 28 != 0xb || idx < 0 || !inv) continue;
        ((void (*)(int *, unsigned))(g_base + 0xe8d840))(ref, h & 0xfffffff);
        char *row = *(char **)(ref + 2);
        if (row && (row[0x49] & 8)) p->id[s] = h & 0xfffffff, p->n[s] = ((unsigned (*)(char *, int))(g_base + 0x1f5ca0))(inv, idx);
    }
}
// A good still in its slot but used (arena2, owner: a death / a round gives everything back): its count is the
// inventory entry's u32 +8 (0x1401f5ca0 -> 0x1401f6d80(inventory, index) -> 0x140753f00 -> 0x140754040), set back to
// the count at the Arena entry; a used-up one (slot emptied) is put back whole.
static void aw_pouch_put(char *pd, const aw_pouch *want, const char *why) {
    char *gm = *(char **)(g_base + 0x3c131c8), *eid = pd + 0x420, *inv = *(char **)(eid + 0x98), line[400];
    size_t n = 0;
    int added = 0, topped = 0;
    line[0] = 0;
    for (int s = 0; gm && s < 18; s++) {
        if (!want->id[s] || !want->n[s]) continue;
        unsigned h = *(unsigned *)(eid + 8 + s * 8);
        int at = *(int *)(eid + 12 + s * 8);
        if (h >> 28 == 0xb && (h & 0xfffffff) == want->id[s] && at >= 0) {  // still there: its count back
            char *e = inv ? ((char *(*)(char *, int))(g_base + 0x1f6d80))(inv, at) : NULL;
            unsigned have = e && !IsBadWritePtr(e + 8, 4) ? *(unsigned *)(e + 8) : want->n[s];
            if (have < want->n[s]) {
                *(unsigned *)(e + 8) = want->n[s], topped++;
                if (n + 40 < sizeof line) n += snprintf(line + n, sizeof line - n, " slot %d: %u %u -> %u", s, want->id[s], have, want->n[s]);
            }
            continue;
        }
        _Alignas(16) unsigned hd[4] = {0};  // the handle (byte 4 goes to 0x1401f0160, as at 0x1402051ac)
        ((void *(*)(char *, unsigned *, unsigned))(g_base + 0x6a02f0))(gm, hd, want->id[s]);
        int idx = ((int (*)(char *, unsigned *, int, unsigned char, unsigned char, unsigned char))(g_base + 0x1f0160))(pd + 0x1d8, hd, (int)want->n[s],
                                                                                                           ((unsigned char *)hd)[4], 0, 0);
        ((void (*)(unsigned *))(g_base + 0x6c1c80))(hd);
        if (idx >= 0) ((void (*)(char *, int, int))(g_base + 0x1f3960))(pd + 0x1d8, 0x20 + s, idx), added++;
        if (n + 32 < sizeof line) n += snprintf(line + n, sizeof line - n, " slot %d: %u x%u (index %d)", s, want->id[s], want->n[s], idx);
    }
    if (added) ((void (*)(char *))(g_base + 0x1f3990))(pd + 0x1d8);
    if (added || topped || !strstr(why, "refill")) logf("arena-world: %s: the pouch's lent goods put back: %d, counts back: %d%s", why, added, topped, line);
}
// The item slots (arena3, owner: the perfume never showed though put back in slot 4): an expedition has
// 0x1401f2370(pd + 0x1d8) = min(PlayerCommonParam[0] +0xe (4) + o[+0xd8] + o[+0xd9], +0xf (8)) + o[+0xe4], at most 10,
// o = *(pd + 0x1d8 + 0x2f8) (the merchant's Small Pouch raises it); the hub's Sparring Grounds pouch held 8, so slots
// 4..7 were there but hidden. In an Arena the extra-slot byte o[+0xe4] is raised until every carried good's slot shows,
// and set back once the island is left (aw_duel_left).
static int g_aw_slots_was = -1;  // o[+0xe4] before the Arena raised it
static void aw_pouch_slots(char *pd, const aw_pouch *want, const char *why) {
    int need = 0;
    for (int s = 0; s < 18; s++)
        if (want->id[s] && want->n[s]) need = s + 1;
    char *o = pd ? *(char **)(pd + 0x4d0) : NULL;
    if (!need || !o || IsBadWritePtr(o + 0xe4, 1)) return;
    int have = ((int (*)(char *))(g_base + 0x1f2370))(pd + 0x1d8), was = (unsigned char)o[0xe4];
    if (need > 10) need = 10;
    if (have >= need) return;
    if (g_aw_slots_was < 0) g_aw_slots_was = was;
    o[0xe4] = (char)(was + need - have);
    logf("arena-world: %s: item slots %d -> %d (the extra-slot byte %d -> %d) for the lent goods up to slot %d", why, have,
         ((int (*)(char *))(g_base + 0x1f2370))(pd + 0x1d8), was, (unsigned char)o[0xe4], need - 1);
}
static void aw_pouch_slots_back(void) {
    char *pd = aw_pd(), *o = pd ? *(char **)(pd + 0x4d0) : NULL;
    if (g_aw_slots_was < 0) return;
    if (o && !IsBadWritePtr(o + 0xe4, 1)) logf("arena-world: the island left: the extra-slot byte %d -> %d", (unsigned char)o[0xe4], g_aw_slots_was), o[0xe4] = (char)g_aw_slots_was;
    g_aw_slots_was = -1;
}
// Two random talismans for every Arena entry (arena3, owner), equipped in ChrAsm slots 21 and 22 (the handle array
// pd + 0x28c + 4 s: hands 0..5, protectors 16..19 (0x9...), talismans 21..24, relics 26..31; read on the Deck). The pool:
// EquipParamAccessory's named talismans (rarity 1 / 2, isDrop 1; not the unique 7000 Symbol of Avarice, not the
// unnamed 9xxx rows). Made as the goods are, with the accessory handle 0xa0000000 | n (0x14069fc90(gaitem manager,
// &handle, id), the twin of 0x1406a02f0), into the inventory (0x1401f0160), then 0x1401f3430(pd + 0x1d8, slot, index,
// 0, 1). Drawn once per entry and put on after both loadout resets. A death / round puts back what is still owned
// (the inventory entry at its index: handle +0, count +8, as the goods' count); a discarded one is gone for good.
static const unsigned short AW_TALISMANS[] = {1000, 1010, 1020, 1040, 1100, 1110, 1150, 1160, 1170, 1180, 1190, 1200, 1210, 1230, 1250, 2000,
                                              2010, 2020, 2030, 2040, 2050, 2060, 2070, 2080, 2090, 2100, 2120, 2130, 2150, 2160, 2170, 2180,
                                              2190, 2200, 2210, 2220, 3000, 3040, 3060, 3070, 3080, 3090, 4000, 4010, 4020, 4030, 4040, 4050,
                                              4070, 4080, 4090, 4100, 5000, 5020, 5030, 5040, 5050, 5060, 6020, 6070, 6110};
#define AW_TAL_N (sizeof AW_TALISMANS / sizeof *AW_TALISMANS)
static struct { unsigned id, handle; int idx, gone; } g_aw_tal[2];  // id 0: not drawn for this entry
static void aw_tal_draw(void) {
    unsigned a = (unsigned)(__rdtsc() % AW_TAL_N), b = (unsigned)((a + 1 + (GetTickCount() ^ (unsigned)__rdtsc() >> 7) % (AW_TAL_N - 1)) % AW_TAL_N);
    memset(g_aw_tal, 0, sizeof g_aw_tal);
    g_aw_tal[0].id = AW_TALISMANS[a], g_aw_tal[1].id = AW_TALISMANS[b];
    logf("arena-world: the entry's two talismans: %u and %u", g_aw_tal[0].id, g_aw_tal[1].id);
}
static void aw_tal_equip(char *pd, int refresh, const char *why) {  // after a loadout reset: made anew and put on
    char *gm = *(char **)(g_base + 0x3c131c8);
    if (!pd || !gm || !g_aw_tal[0].id) return;
    for (int k = 0; k < 2; k++) {
        _Alignas(16) unsigned hd[4] = {0};
        ((void *(*)(char *, unsigned *, unsigned))(g_base + 0x69fc90))(gm, hd, g_aw_tal[k].id);
        int idx = ((int (*)(char *, unsigned *, int, unsigned char, unsigned char, unsigned char))(g_base + 0x1f0160))(pd + 0x1d8, hd, 1, ((unsigned char *)hd)[4], 0, 0);
        ((void (*)(unsigned *))(g_base + 0x6c1c80))(hd);
        if (idx >= 0) ((void (*)(char *, int, int, int, int))(g_base + 0x1f3430))(pd + 0x1d8, 21 + k, idx, 0, 1);
        g_aw_tal[k].idx = idx, g_aw_tal[k].handle = *(unsigned *)(pd + 0x28c + 4 * (21 + k)), g_aw_tal[k].gone = 0;
    }
    char *me = local_player();
    if (refresh && me) ((void (*)(char *))(g_base + 0x66eff0))(me);
    logf("arena-world: %s: talismans %u (index %d, handle %08x) and %u (index %d, handle %08x) on, slots 21..24 now %08x %08x %08x %08x", why,
         g_aw_tal[0].id, g_aw_tal[0].idx, g_aw_tal[0].handle, g_aw_tal[1].id, g_aw_tal[1].idx, g_aw_tal[1].handle, *(unsigned *)(pd + 0x2e0),
         *(unsigned *)(pd + 0x2e4), *(unsigned *)(pd + 0x2e8), *(unsigned *)(pd + 0x2ec));
}
static void aw_tal_keep(char *pd, const char *why) {  // a death / a round: back on if still owned and its slot is free
    char *inv = pd ? *(char **)(pd + 0x420 + 0x98) : NULL;
    int on = 0;
    for (int k = 0; inv && k < 2; k++) {
        if (!g_aw_tal[k].id || g_aw_tal[k].gone || !g_aw_tal[k].handle || g_aw_tal[k].idx < 0) continue;
        unsigned *slot = (unsigned *)(pd + 0x28c + 4 * (21 + k));
        if (*slot == g_aw_tal[k].handle) continue;
        char *e = ((char *(*)(char *, int))(g_base + 0x1f6d80))(inv, g_aw_tal[k].idx);
        if (!e || IsBadReadPtr(e, 12) || *(unsigned *)e != g_aw_tal[k].handle || !*(unsigned *)(e + 8)) {
            g_aw_tal[k].gone = 1, logf("arena-world: %s: talisman %u was discarded: not given back", why, g_aw_tal[k].id);
            continue;
        }
        if (*slot && *slot != 0xffffffffu) continue;  // another talisman chosen there
        ((void (*)(char *, int, int, int, int))(g_base + 0x1f3430))(pd + 0x1d8, 21 + k, g_aw_tal[k].idx, 0, 1), on++;
        logf("arena-world: %s: talisman %u on again (slot %d)", why, g_aw_tal[k].id, 21 + k);
    }
    char *me = local_player();
    if (on && me) ((void (*)(char *))(g_base + 0x66eff0))(me);
}
static void aw_setup_hook(void *gdm, char *pd, unsigned init_id) {
    unsigned keep[6] = {0};
    int on = g_arena_world && pd && !IsBadReadPtr(pd, 0x400);
    aw_pouch pouch = {0};
    for (int i = 0; on && i < 6; i++) keep[i] = aw_weapon_id(pd, i);
    if (on) aw_pouch_read(pd, &pouch);
    ((void (*)(void *, char *, unsigned))(g_base + 0x202aa0))(gdm, pd, init_id);
    if (!on) return aw_gold_purple(0, "not an Arena start"), (void)logf("arena-world: the start's loadout reset ran (init %u), not an Arena start: left as the game's", init_id);
    char why[64];
    snprintf(why, sizeof why, "the start's loadout reset (init %u)", init_id);
    aw_gold_purple(1, why);
    aw_equip_kept(pd, keep, why, 1);
    aw_weapons_tier(pd, 1);
    aw_pouch_put(pd, &pouch, why);
    aw_pouch_slots(pd, &pouch, why);
    if (!g_aw_tal[0].id) aw_tal_draw();
    aw_tal_equip(pd, 1, why);
}
// The second reset (arena8 Deck run, 01:47:35-36: ChrAsm ids pd+0x30c.. back to 110000 after our SingleSetup re-equip,
// the flask line "set at 200ed7" is inside it): GameDataMan::Reset_forEnterIngameTutorial 0x140200af0 (void; the player
// data from GameDataMan +8), called only by 0x1406afa60 (0x1406afa6a), which the map request 0x140c27870 calls for the
// requested play modes 1..3 (0x140c27992 / 0x140c279ba: an expedition's load, the host's and a joiner's alike; mode 0,
// the hub, goes to 0x1406afc10). It empties the inventory and equips the class's loadout again, as 0x140202aa0 does. For
// an arena-world load the hand weapons from before are equipped again after it, without the character refresh (the
// world's character is made from the player data after the load).
static void aw_enter_reset_hook(void) {
    char *pd = aw_pd();
    unsigned keep[6] = {0};
    int on = g_arena_world && pd;
    aw_pouch pouch = {0};
    for (int i = 0; on && i < 6; i++) keep[i] = aw_weapon_id(pd, i);
    if (on) aw_pouch_read(pd, &pouch);
    unsigned rel[6] = {0};  // teams7 check: the relics (ChrAsm slots 26..31, pd+0x2f4) stay through it unless GameDataMan +0xd8 is 1
    for (int i = 0; on && i < 6; i++) rel[i] = *(unsigned *)(pd + 0x2f4 + 4 * i);
    ((void (*)(void))(g_base + 0x200af0))();
    char *gdm = *(char **)(g_base + 0x3c078d0);
    if (on)
        logf("arena-world: relics through the map load's reset (GameDataMan +0xd8 %u +0xda %u): %x %x %x %x %x %x -> %x %x %x %x %x %x",
             gdm ? (unsigned char)gdm[0xd8] : 255, gdm ? (unsigned char)gdm[0xda] : 255, rel[0], rel[1], rel[2], rel[3], rel[4], rel[5],
             *(unsigned *)(pd + 0x2f4), *(unsigned *)(pd + 0x2f8), *(unsigned *)(pd + 0x2fc), *(unsigned *)(pd + 0x300), *(unsigned *)(pd + 0x304),
             *(unsigned *)(pd + 0x308));
    if (on) {
        aw_gold_purple(1, "the map load's loadout reset");
        aw_equip_kept(pd, keep, "the map load's loadout reset (0x140200af0)", 0);
        aw_weapons_tier(pd, 0);
        aw_pouch_put(pd, &pouch, "the map load's loadout reset");
        aw_pouch_slots(pd, &pouch, "the map load's loadout reset");
        aw_tal_equip(pd, 0, "the map load's loadout reset");
    }
}
// The hub's loadout (arena8, owner: after any Arena it must be what it was): the 6 hand weapons at the Arena entry,
// equipped again once back in the Roundtable Hold (3 s after our character is there) wherever a slot holds another id.
// Back from an expedition the hub had the class's weapon only (Deck arena7 01:29:29: 5 of 6 slots 110000): the
// borrowed Sparring Grounds weapons (EquipParamWeapon enableSparringGrounds 1, flag 0) do not come back by themselves.
static aw_pouch g_aw_hub_pouch;  // the hub's lent goods in the quick slots at the Arena entry
static void aw_pouch_refill(const char *why) {  // a round start / a revive: the goods as at the Arena entry
    char *pd = aw_pd();
    if (pd && g_arena_world) aw_pouch_put(pd, &g_aw_hub_pouch, why), aw_pouch_slots(pd, &g_aw_hub_pouch, why), aw_tal_keep(pd, why);
}
static void aw_hub_snapshot(void) {
    char *pd = aw_pd();
    g_aw_hub_kept = pd != NULL, g_aw_hub_restore = 0;
    g_aw_tal[0].id = g_aw_tal[1].id = 0;  // a new entry: two new talismans at its first reset
    for (int i = 0; pd && i < 6; i++) g_aw_hub_weapons[i] = aw_weapon_id(pd, i);
    if (pd) aw_pouch_read(pd, &g_aw_hub_pouch);
    logf("arena-world: the hub's hand weapons at the Arena entry: %u %u %u %u %u %u", g_aw_hub_weapons[0], g_aw_hub_weapons[1], g_aw_hub_weapons[2],
         g_aw_hub_weapons[3], g_aw_hub_weapons[4], g_aw_hub_weapons[5]);
}
static void aw_hub_restore_frame(void) {  // every frame out of the island (arena_world_frame)
    static DWORD since;
    if (!g_aw_hub_restore || hub_here() != 1) return (void)(since = 0);
    if (!since) since = GetTickCount() | 1;
    char *pd = aw_pd();
    if ((int)(GetTickCount() - since) < 3000 || !pd) return;
    g_aw_hub_restore = 0, since = 0;
    aw_equip_kept(pd, g_aw_hub_weapons, "back in the Roundtable Hold: the hub's loadout from before the Arena", 1);
    aw_pouch_put(pd, &g_aw_hub_pouch, "back in the Roundtable Hold");
}

// --- The duel ---------------------------------------------------------------------------------------------------------
static void aw_level15(const char *why) {
    char *pd = aw_pd();
    if (!pd) return;
    if (!g_level_set) arena_level_up();  // the own level kept for the joiner's join_over (level_restore)
    else if (*(int *)(pd + 0x68) != 15) level_apply(15, why);
}
static void aw_hold_hp(char *me) {  // HP at its maximum (the countdown, between rounds): no hit takes anything off
    char *pd = aw_pd();
    char **m = !IsBadReadPtr(me + 0x1b8, 8) ? *(char ***)(me + 0x1b8) : NULL;
    if (pd && m && *m && !IsBadReadPtr(*m + 0x140, 4) && *(int *)(*m + 0x140) > 0 && *(int *)(*m + 0x140) < *(int *)(pd + 0x18))
        *(int *)(*m + 0x140) = *(int *)(pd + 0x18);
}
// arena5 (owner: out of a round he kept standing and attacking for 5 s at HP 1): out = the game's down, with no way up
// until our end of it. The down is the behaviour script's (c0000.hks ExecNearDeath, from every state's passive action):
// HP 0 with no direct death, i.e. not [[chr+0x1b8]]+0x189 bit 2, the debug bytes 0x143c0f2fb / 0x143c0f2f4, SpEffects
// 102130 / 102145, and the multiplayer context (GameDataMan +0xdc 2) or a play mode +0xd8 other than 0, 2, 3; then
// 0x140674eb0 sets state 1 (0x14066f3b0) and sends the down event to the others. noDead held HP at 1, so it goes and
// HP is set to 0. While down: no attack (the down states have none), every gauge hit skipped (finish_hit_hook,
// gauge_nohit_hook), the bleed-out timer +0x718 held. After AW_FADE_MS (under the round's fade / the bench move) the
// gauge goes to 0 with the hit grace +0x71c (as 0x66dec0 does when hits empty it): the game's own stand-up (HP half,
// event 2) and our bench / round start after it. Not down 3 s later: the bleed-out (timer 0) ends it as a death.
static DWORD g_aw_down_at, g_aw_down_end;
static int g_aw_down_state;  // 1 waiting for the down, 2 down seen, 3 stand-up asked, 4 the bleed-out asked
static void aw_go_down(char *me, const char *who) {
    char **m = me && !IsBadReadPtr(me + 0x1b8, 8) ? *(char ***)(me + 0x1b8) : NULL, *d = m && !IsBadReadPtr(m, 8) ? *m : NULL;
    char *gdm = *(char **)(g_base + 0x3c078d0);
    int ctx = gdm && !IsBadReadPtr(gdm + 0xd8, 8) ? (unsigned char)gdm[0xdc] : -1, mode = ctx >= 0 ? (unsigned char)gdm[0xd8] : -1;
    int ok = d && !IsBadReadPtr(d + 0x140, 0x50) && !(d[0x189] & 4) && !*(char *)(g_base + 0x3c0f2fb) && !*(char *)(g_base + 0x3c0f2f4) &&
             !speffect_on(me, 102130) && !speffect_on(me, 102145) && (ctx == 2 || (mode != 0 && mode != 2 && mode != 3));
    logf("%s: down (out of the round): %s (HP %d, context %d, play mode %d, +0x189 %02x, 102130 %d, 102145 %d)", who,
         ok ? "noDead off, HP 0: the game's down" : "the game would not down him here: held at HP 1 as before", d ? *(int *)(d + 0x140) : -1, ctx, mode,
         d ? (unsigned char)d[0x189] : 0, speffect_on(me, 102130), speffect_on(me, 102145));
    if (!ok || g_aw_down) return;
    arena_rem(me, ARENA_NODEAD);
    *(int *)(d + 0x140) = 0;
    g_aw_down = 1, g_aw_down_state = 1, g_aw_down_at = GetTickCount(), g_aw_down_end = (g_aw_down_at + AW_FADE_MS) | 1;
}
static void aw_down_frame(char *me) {
    if (!g_aw_down || !me || IsBadReadPtr(me, 0x740)) return;
    DWORD now = GetTickCount();
    int st = (unsigned char)me[0x710], hp = df_hp(me);
    if (st != 1) {
        if (hp > 0 && (g_aw_down_state >= 2 || now - g_aw_down_at > 3000)) {
            logf("arena down: up again after %.1f s (state %d, HP %d)%s", (now - g_aw_down_at) / 1000.0, st, hp, g_aw_down_state == 1 ? ": the down never came" : "");
            g_aw_down = g_aw_down_state = 0;
        } else if (g_aw_down_state == 1 && hp <= 0 && now - g_aw_down_at > 3000 && now - g_aw_down_at < 3300)
            logf("arena down: HP %d, still not down after 3 s (state %d): left to the game's death", hp, st);
        return;
    }
    if (g_aw_down_state == 1) g_aw_down_state = 2, logf("arena down: down (gauge %.1f, timer %.1f, down count %u)", *(float *)(me + 0x714), *(float *)(me + 0x718), (unsigned char)me[0x730]);
    if ((int)(now - g_aw_down_end) < 0) {
        *(float *)(me + 0x718) = 15.0f;  // no bleed-out before our end
        return;
    }
    if (g_aw_down_state == 2) {
        g_aw_down_state = 3, *(float *)(me + 0x714) = 0, *(float *)(me + 0x71c) = gscp_float(0x2f8);
        logf("arena down: %d s are over: gauge 0, hit grace %.1f s: the game's stand-up", AW_FADE_MS / 1000, *(float *)(me + 0x71c));
    } else if (g_aw_down_state == 3 && (int)(now - g_aw_down_end) > 3000)
        g_aw_down_state = 4, *(float *)(me + 0x718) = 0, logf("arena down: no stand-up 3 s after the gauge went to 0: bleed-out timer 0 (death and the game's revive)");
}
static void aw_end(const char *why) {
    if (g_awd == AWD_OVER) return;
    char *me = local_player();
    logf("arena-world duel: over (%s): rounds won %d, lost %d, role %s", why, g_awd_won, g_awd_lost, g_aw_role == 2 ? "joiner" : "host");
    g_awd = AWD_OVER, g_aw_over = 1;
    if (me) arena_rem(me, ARENA_NODEAD);
    if (g_aw_role == 2) {
        if (g_join == 4) join_over("arena-world: the duel is over");  // the invasion's way home (Unregister, gm+0xaf1)
        return;
    }
    ((void (*)(void))(g_base + 0x6af900))();
    char *gm = *(char **)(g_base + 0x3c13258);
    logf("arena-world duel: the game's game over requested (gm+0xaf2 = %u): back to the Roundtable Hold", gm ? (unsigned char)gm[0xaf2] : 0);
}
static void aw_round_start(char *me, int first) {
    float s[3];
    aw_spot(s);
    s[1] += 1.5f;
    aw_put(me, s, g_aw_role == 2 ? "round start: the south spot" : "round start: the north spot");
    arena_refill(me);
    ((void (*)(void))(g_base + 0x60ad60))();  // the flasks filled, as a church does
    aw_pouch_refill("round start: refill");
    aw_level15("arena-world duel: level 15 at the round start");
    g_awd = AWD_COUNT, g_awd_cd = 0, g_awd_at = (GetTickCount() + (first ? 500 : 2500)) | 1;
    logf("arena-world duel: round %d: on the spot, HP and flasks full; the countdown in %d ms", g_awd_lost + g_awd_won + 1, first ? 500 : 2500);
}
static void aw_duel_begin(char *me) {
    char *pd = aw_pd(), line[200] = "";
    g_awd_lost = g_awd_won = g_awd_final = g_awd_fell = g_awd_wlvl_done = 0, g_aw_died = 0;
    g_awd_fade_at = g_awd_move_at = g_awd_back_at = g_awd_show_at = g_awd_reshow_at = g_awd_end_at = 0;
    clear_notices();
    aw_level15("arena-world duel: level 15");
    arena_add(me, ARENA_NODEAD);
    if (pd) aw_weapon_top(pd, line, sizeof line);
    logf("arena-world duel: begins (role %s): own weapons (id:shown level)%s, highest %d (published at the ready)", g_aw_role == 2 ? "joiner" : "host", line, g_awd_wlvl);
    aw_round_start(me, 1);
}
static void aw_upkeep(char *me) {  // every 0.5 s in a duel: noDead, level 15, the joiner's team effect
    DWORD now = GetTickCount();
    if ((int)(now - g_awd_next) < 0) return;
    g_awd_next = now + 500;
    if (!speffect_on(me, ARENA_NODEAD)) arena_add(me, ARENA_NODEAD);
    aw_level15("arena-world duel: level 15 again");
    if (g_aw_role == 2 && our_speffect_active(me) == 0) {  // its 180 s run out: the invader's hostility put on again
        ((void (*)(void *, int, unsigned char))(g_base + RVA_ADD_SPEFFECT))(me, TEAM_TEST_SPEFFECT, 0);
        logf("arena-world duel: team effect %d was off: put on again", TEAM_TEST_SPEFFECT);
    }
    if (!g_awd_wlvl_done) {
        char *pd = aw_pd();
        if (!pd) return;
        g_awd_wlvl_done = 1;
        logf("arena-world duel: weapon levels: ours up to %d, the opponent's up to %d: every hand weapon to %d (purple)", g_awd_wlvl, arena_get(AW_LVL_KEY, -100),
             AW_WEAPON_TIER);
        aw_weapons_tier(pd, 1);
    }
}
static int aw_duel_fell(char *me) {  // off the island in a duel: a lost round when fighting, else just back on the spot
    if (g_awd < AWD_COUNT || g_awd > AWD_RESULT) return 0;
    if (g_awd == AWD_FIGHT) g_awd_fell = 1, logf("arena-world duel: off the island: the round is lost");
    float s[3];
    aw_spot(s);
    s[1] += 1.5f;
    aw_put(me, s, "back on the own spot (off the island in a duel)");
    return 1;
}
// The countdown is held while an opponent is missing (teams6; the 10 s give-up runs meanwhile): the next digit comes 1 s
// after they are back. 1 = held this frame.
static int aw_count_held(int missing, DWORD *at, int cd, DWORD now) {
    static int held;
    if (missing != held) held = missing, logf("arena: countdown %s", missing ? "held: an opponent is not in our world" : "goes on: the opponents are back");
    if (missing) *at = (now + 1000 - 1000u * (unsigned)cd) | 1;
    return missing;
}
static void aw_shows(DWORD now) {  // the fade back and the result banners when due (the duel's and the Team Arena's)
    if (g_awd_back_at && (int)(now - g_awd_back_at) >= 0) g_awd_back_at = 0, arena_fade(0.0f, 0.5f, 0, "back");
    if (g_awd_show_at && (int)(now - g_awd_show_at) >= 0) {
        g_awd_show_at = 0;
        if (g_awd_after2) arena_banner(g_awd_after2, "VICTORY / DEFEAT");
        if (g_awd_after) arena_banner(g_awd_after, g_awd_final ? "the duel's result" : "the round's result");
    }
    if (g_awd_reshow_at && (int)(now - g_awd_reshow_at) >= 0) {
        g_awd_reshow_at = 0;
        if (g_awd_after2) arena_banner(g_awd_after2, "VICTORY / DEFEAT again");
        if (g_awd_after) arena_banner(g_awd_after, "the duel's result again");
    }
}
static int aw_duel_frame(char *me) {
    DWORD now = GetTickCount();
    char *o = arena_other();
    int alive = df_hp(me) > 0;
    aw_shows(now);
    aw_down_frame(me);
    if (g_awd >= AWD_COUNT && g_awd <= AWD_RESULT) {
        if (o || g_awd == AWD_RESULT) g_awd_gone = 0;  // decided: each machine goes home on its own clock
        else if (!g_awd_gone) g_awd_gone = now | 1;
        else if ((int)(now - g_awd_gone) > 10000) {  // signed: the start is now | 1, one ms ahead on an even now
            notice(g_aw_role == 2 ? 12 : 5);  // "Your opponent has left the Arena" / "The invader has left"
            aw_end("the opponent is gone (10 s without its character)");
            return 0;
        }
        if (g_awd != AWD_FIGHT && alive) aw_hold_hp(me);
        if (alive) aw_upkeep(me);
    }
    switch (g_awd) {
    case AWD_WAIT:
        if (!g_awd_wait0) {
            char path[MAX_PATH], text[4096];
            next_to_dll(path, sizeof path, "test-settings.toml");
            FILE *f = fopen(path, "rb");
            size_t n = f ? fread(text, 1, sizeof text, f) : 0;
            if (f) fclose(f);
            g_awd_wait0 = now | 1, g_awd_wait_ms = (DWORD)(cfg_num(text, n, "arena-wait", AW_WAIT_S, 10, 3600) * 1000);
            logf("arena-world duel: waiting for the opponent (role %s; the host gives up after %lu s)", g_aw_role == 2 ? "joiner" : "host", g_awd_wait_ms / 1000);
        }
        // The ready: on the island with the opponent's character in our world, this machine publishes its weapon level
        // (and 0 rounds lost); round 1 starts once the opponent's is there too, so neither fights while the other is
        // still on its way (the host stands on the island long before the joiner has landed). 2 s at the least.
        if (o && alive) {
            if (!g_awd_seen) {
                char *pd = aw_pd(), line[200];
                g_awd_seen = now | 1, g_awd_wlvl = pd ? aw_weapon_top(pd, line, sizeof line) : -1;
                arena_set(ARENA_KEY, 0), arena_set(AW_LVL_KEY, g_awd_wlvl);
                logf("arena-world duel: the opponent's character is in our world; ready published (weapon level %d); the duel begins once the opponent's ready is read", g_awd_wlvl);
            } else if ((int)(now - g_awd_seen) > 2000 && arena_get(AW_LVL_KEY, -100) != -100)
                return aw_duel_begin(me), 0;
        } else
            g_awd_seen = 0;
        // the host gives up after arena-wait without an opponent, or 60 s after one came without its ready
        if (g_aw_role != 2 && (g_awd_seen ? (int)(now - g_awd_seen) > 60000 : (int)(now - g_awd_wait0) > (int)g_awd_wait_ms)) {  // arena7: signed (now | 1)
            notice(11);  // "Arena search cancelled"
            aw_end("no opponent came");
        } else if (g_aw_role != 2 && notices_idle())
            notice(10);  // "Searching for an opponent..."
        return 0;
    case AWD_COUNT:
        if (aw_count_held(!o, &g_awd_at, g_awd_cd, now)) return 0;
        if ((int)(now - g_awd_at) < 0) return 0;
        for (int k = (int)((now - g_awd_at) / 1000); g_awd_cd <= k && g_awd_cd < 4; g_awd_cd++) {
            static const char *const DIGIT[3] = {"countdown 3", "countdown 2", "countdown 1"};
            if (g_awd_cd < 3) arena_banner(AW_COUNT_ROW + g_awd_cd, DIGIT[g_awd_cd]);
            else {
                arena_banner(1200, "COMMENCE: the round is on");
                g_awd = AWD_FIGHT, g_awd_at = now, g_aw_died = 0, g_awd_fell = 0, g_aw_floor = 0;
                logf("arena-world duel: round %d: fight (HP no longer held)", g_awd_lost + g_awd_won + 1);
            }
        }
        return 0;
    case AWD_FIGHT: {
        if ((int)(now - g_awd_round_next) < 0 || now - g_awd_at < 1000) return 0;
        g_awd_round_next = now + 200;
        int hp = df_hp(me), down = me[0x710] == 1, mine = g_awd_lost, theirs = arena_get(ARENA_KEY, g_awd_won);
        if (g_aw_died || g_awd_fell || g_aw_floor || (hp >= 0 && hp <= 1) || down) {
            mine++, logf("arena-world duel: round lost here (HP %d, downed %d, died %d, off the island %d, HP floor hit %d)", hp, down, g_aw_died, g_awd_fell, g_aw_floor);
            if (hp == 1 && !down && !g_aw_died && !g_awd_fell) aw_go_down(me, "arena-world duel");
        }
        g_aw_died = g_awd_fell = g_aw_floor = 0;
        if (theirs < g_awd_won) theirs = g_awd_won;
        if (mine == g_awd_lost && theirs == g_awd_won) return 0;
        int i_lost = mine > g_awd_lost, round = mine + theirs, final = round >= ARENA_ROUNDS, won = theirs;
        g_awd_lost = mine, g_awd_won = theirs;
        arena_set(ARENA_KEY, mine);
        logf("arena-world duel: round %d to %s, rounds won %d, lost %d", round, i_lost ? "the opponent" : "us", won, mine);
        arena_banner(i_lost ? 3000 : 1060, i_lost ? "YOU DIED: round lost" : "RIVAL FELLED: round won");
        if (final) {
            g_awd_after = ARENA_TEXT_ROW + 6 + (won < 3 ? won : 3), g_awd_after2 = won > mine ? 4000 : 4010;
            logf("arena-world duel: decided after %d rounds: %s, %d:%d", round, won > mine ? "won" : "lost", won, mine);
        } else
            g_awd_after = ARENA_TEXT_ROW + (round == 1 ? (i_lost ? 1 : 0) : won == 2 ? 2 : won == 1 ? (i_lost ? 4 : 3) : 5), g_awd_after2 = 0;
        g_awd_final = final;
        g_awd = AWD_ROUND_OVER, g_awd_fade_at = (now + AW_FADE_MS) | 1, g_awd_move_at = (now + AW_FADE_MS + 700) | 1;
        return 0;
    }
    case AWD_ROUND_OVER:
        if (g_awd_fade_at && (int)(now - g_awd_fade_at) >= 0) g_awd_fade_at = 0, arena_fade(1.0f, 0.5f, 1, "the round is over");
        if ((int)(now - g_awd_move_at) < 0 || !alive) return 0;  // a dead one waits for the game's revive
        g_awd_back_at = (now + 800) | 1, g_awd_show_at = (now + 1300) | 1;
        if (!g_awd_final) return aw_round_start(me, 0), 1;
        {
            float s[3];
            aw_spot(s);
            s[1] += 1.5f;
            aw_put(me, s, "the duel is decided: the own spot");
            arena_refill(me);
        }
        g_awd = AWD_RESULT, g_awd_reshow_at = (now + 1300 + AW_RESULT_MS / 2) | 1, g_awd_end_at = (now + 1300 + AW_RESULT_MS) | 1;
        return 1;
    case AWD_RESULT:
        if ((int)(now - g_awd_end_at) >= 0) aw_end("the duel is decided");
        return 0;
    }
    return 0;
}
static void aw_duel_left(void) {  // the island expedition is over for this machine (arena_world_frame)
    if (g_at) at_left();
    if (g_aw_role == 2 && g_awd >= AWD_COUNT && g_awd <= AWD_ROUND_OVER) notice(12), logf("arena-world duel: the host's world is gone mid-duel: back in the Roundtable Hold");
    g_aw_hub_restore = g_aw_hub_kept, g_aw_result = 1, g_aw_down = 0;  // the result screen comes next (result_view_hook)
    // arena2 Deck 17:43:15: reverted on "in the hub" the rows went gold again between the start's reset and the map
    // load (the hub is still the loaded world then), so the Arena showed gold: back only once the island is left.
    aw_gold_purple(0, "the island left");
    aw_pouch_slots_back();
    g_aw_tal[0].id = g_aw_tal[1].id = 0;
    if (g_aw_role != 2) g_level_set = 0;  // the host's own level: the next start's loadout reset sets it anew (a joiner's: join_over)
    logf("arena-world duel: left the island (role %d, duel state %d, rounds won %d, lost %d)", g_aw_role, g_awd, g_awd_won, g_awd_lost);
    g_aw_role = 0, g_aw_entry = 0, g_awd = AWD_WAIT, g_awd_wait0 = g_awd_seen = g_awd_gone = 0;
    g_awd_fade_at = g_awd_move_at = g_awd_show_at = g_awd_reshow_at = g_awd_end_at = 0;
    if (g_awd_back_at) g_awd_back_at = 0, arena_fade(0.0f, 0.5f, 0, "back (the island left)");
}

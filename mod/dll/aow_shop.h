// Weapon skill variants at the field merchant (owner, 2026-12-07; analysis 15 §5; first test build). The merchant
// (t800006000: ShopLineupParam 3000-3499, 3500-3999 while flag 7800 is on) offers the weapon the player holds in the
// right hand (the same row, base + affinity) once for every OTHER skill of that row's own skill table; the variant is
// bought as a new weapon and gets the held weapon's passives. Rows (launcher, aow_rows): AOW_ROWS hidden shop rows from
// AOW_SHOP_FIRST and AOW_SHOP_FIRST + 500 sell recipes AOW_CW_FIRST + k; a one-entry AttachEffectTableParam table of
// id = the passive's id for every passive. While the player is in an expedition, the held weapon is read every
// AOW_POLL_MS and, when it changed, the rows are rewritten in memory (the shop list is built from the live params:
// 0x1408c0fc0 -> 0x140e9c370, visibility CS::ShopLineupParam::IsRelease 0x140e9c500 = row +0x14 0 or the flag's state).
// - held: ChrAsm pgd+0x270; slot 0x1403811a0(chrasm, -1 / -2) (code: -1 = ChrArmStyle +4 [1] * 2 + 1, -2 = [0] * 2; in
//   Elden Ring's layout the odd slots are the right hand: NOT measured, both are logged); handle 0x1403814f0(chrasm,
//   &h, slot) (chrasm +0x1c + slot * 4); entry 0x140578950(entry, &h, 1), filled for a weapon by 0x1406c16f0 from the
//   CSWepGaitemIns: +0 id (base + affinity), +4 skill (gaitem +0x1c), +8 / +0xc / +0x10 the passives (gaitem +0x20,
//   3 of them, 0x1406a1dd0), +0x14 / +0x18 spells, +0x1c / +0x1d two bytes (meaning not established: logged), +0x2c
//   the recipe it was made from (EquipParamCustomWeapon id, -1 none).
// - EquipParamWeapon +0x288 swordArtsTableId (read from the game's file: Longsword 2000000 -> 20000010, Fire 2000500 ->
//   20000510); SwordArtsTableParam (0x0c): a table = the rows of one id, +4 swordArtsId; every skill of a weapon table
//   has a one-entry table of id = the skill (1.3.3: 186 of 186; checked here per skill, a skill without one is skipped).
// - EquipParamCustomWeapon (0x30): +4 targetWeaponId, +8 swordArtsTableId, +0xc / +0x10 / +0x14 attachEffectTableId_1-3,
//   +0x18 weaponLevel (s8), +0x19 isCursed, +0x1a unknown, +0x1c / +0x20 magicTableId_1-2, +0x24..+0x2c
//   attachEffectTableId_4-6. A variant: target = the held id, skill = the skill's table, passives 1-3 = the held
//   passives' tables, 4-6 none; weaponLevel, isCursed, +0x1a and the magic tables from the held weapon's own recipe
//   (+0x2c) when it has one (else the launcher's template: 0, 0, 0, none). Whether the bought weapon gets exactly
//   these (and its rarity) is what the first test settles: "aow: bought" below.
// - ShopLineupParam (0x40): +0x14 release 0 shows a row, AOW_HIDDEN_FLAG (a flag in no block, always off) hides it.
#define AOW_ROWS        56
#define AOW_SHOP_FIRST  3400
#define AOW_CW_FIRST    90071800
#define AOW_HIDDEN_FLAG 50000
#define AOW_POLL_MS     250
typedef struct { unsigned h; int slot; _Alignas(16) unsigned char e[0x50]; } aow_held;
static void aow_read(char *chrasm, int which, aow_held *w) {  // which: -1 / -2 (0x1403811a0)
    memset(w, 0, sizeof *w);
    w->slot = ((int (*)(char *, int))(g_base + 0x3811a0))(chrasm, which);
    ((void *(*)(char *, unsigned *, int))(g_base + 0x3814f0))(chrasm, &w->h, w->slot);
    if (w->h) ((void (*)(void *, unsigned *, unsigned short))(g_base + 0x578950))(w->e, &w->h, 1);
    else memset(w->e, 0xff, 0x14);
}
static int aow_i(const aow_held *w, int at) { return *(const int *)(w->e + at); }
// First row index of id in a table param (rows of one id together, in id order), -1 if none.
static int aow_first(char *f, int id) {
    int n = f ? *(unsigned short *)(f + 0xa) : 0, lo = 0, hi = n - 1, at = -1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2, rid = *(int *)(f + 0x40 + mid * 0x18);
        if (rid >= id) hi = mid - 1, at = rid == id ? mid : at; else lo = mid + 1;
    }
    return at;
}
static char *aow_row_at(char *f, int i) { return f + *(unsigned long long *)(f + 0x40 + i * 0x18 + 8); }
static int aow_count(char *f, int i, int id) {  // rows of the table from i
    int n = *(unsigned short *)(f + 0xa), c = 0;
    while (i + c < n && *(int *)(f + 0x40 + (i + c) * 0x18) == id) c++;
    return c;
}
// A one-entry table of id = v whose entry (+4) is v: the table to name v by (skills, passives).
static int aow_single(char *f, int v) {
    int i = aow_first(f, v);
    return i >= 0 && aow_count(f, i, v) == 1 && *(int *)(aow_row_at(f, i) + 4) == v;
}
static int g_aow_asked[AOW_ROWS][5];  // what each recipe row asked for at the last rewrite: target, skill, passive tables 1-3
static void aow_rewrite(const aow_held *r, const aow_held *l) {
    char *wep = df_param("EQUIP_PARAM_WEAPON_ST"), *sat = df_param("SWORDARTS_TABLE_PARAM_ST"),
         *cw = df_param("EQUIP_PARAM_CUSTOM_WEAPON_ST"), *aet = df_param("ATTACHEFFECT_TABLE_PARAM_ST"),
         *shop = df_param_with("SHOP_LINEUP_PARAM", AOW_SHOP_FIRST);
    if (!wep || !sat || !cw || !aet || !shop || !df_param_row(cw, AOW_CW_FIRST) || !df_param_row(shop, AOW_SHOP_FIRST + 500)) {
        logf("aow: params not found (weapon %p, skill tables %p, recipes %p, passive tables %p, shop with row %d %p): nothing offered",
             (void *)wep, (void *)sat, (void *)cw, (void *)aet, AOW_SHOP_FIRST, (void *)shop);
        return;
    }
    int id = aow_i(r, 0) & 0xfffffff, skill = aow_i(r, 4), recipe = aow_i(r, 0x2c), pt[3];
    char *wrow = r->h && id != 110000 ? df_param_row(wep, id) : NULL, *rec = recipe > 0 ? df_param_row(cw, recipe) : NULL;
    int table = wrow ? *(int *)(wrow + 0x288) : -1, first = table > 0 ? aow_first(sat, table) : -1;
    int total = first >= 0 ? aow_count(sat, first, table) : 0, n = 0, no_single = 0, dup = 0, skills[AOW_ROWS];
    for (int k = 0; k < 3; k++) {
        int p = aow_i(r, 8 + 4 * k);
        pt[k] = p > 0 && p != 999999999 && aow_single(aet, p) ? p : -1;
        if (p > 0 && pt[k] < 0) logf("aow: passive %d of the held weapon has no one-entry table %d: left out", p, p);
    }
    for (int i = 0; i < total && n < AOW_ROWS; i++) {
        int s = *(int *)(aow_row_at(sat, first + i) + 4), seen = 0;
        if (s < 0 || s == skill) continue;
        for (int j = 0; j < n; j++) seen |= skills[j] == s;
        if (seen) { dup++; continue; }
        if (!aow_single(sat, s)) { no_single++; continue; }
        skills[n++] = s;
    }
    for (int k = 0; k < AOW_ROWS; k++) {
        char *c = df_param_row(cw, AOW_CW_FIRST + k), *s1 = df_param_row(shop, AOW_SHOP_FIRST + k),
             *s2 = df_param_row(shop, AOW_SHOP_FIRST + 500 + k);
        if (!c || !s1 || !s2) continue;
        if (k < n) {
            int *ci = (int *)c;
            ci[1] = id, ci[2] = skills[k], ci[3] = pt[0], ci[4] = pt[1], ci[5] = pt[2], ci[9] = ci[10] = ci[11] = -1;
            if (rec) memmove(c + 0x18, rec + 0x18, 0xc);  // weaponLevel, isCursed, +0x1a, magic tables 1-2
            else memset(c + 0x18, 0, 4), ci[7] = ci[8] = -1;  // the launcher's template (the game's 501000)
            int a[5] = {id, skills[k], pt[0], pt[1], pt[2]};
            memcpy(g_aow_asked[k], a, sizeof a);
        }
        *(int *)(s1 + 0x14) = *(int *)(s2 + 0x14) = k < n ? 0 : AOW_HIDDEN_FLAG;
    }
    char list[200];
    int at = 0;
    for (int k = 0; k < n && k < 8; k++) at += snprintf(list + at, sizeof list - (size_t)at, " %d", skills[k]);
    char *c0 = df_param_row(cw, AOW_CW_FIRST);
    logf("aow: rewrite: right (slot -1 = %d, handle %08x) id %d skill %d passives %d %d %d (tables %d %d %d) recipe %d%s, "
         "+1c %u +1d %u | left (slot -2 = %d, handle %08x) id %d skill %d | table %d: %d entries, %d variants offered "
         "(%d without a one-entry table, %d repeats, current skipped), first:%s | recipe rows weaponLevel %d cursed %d magic %d %d",
         r->slot, r->h, id, skill, aow_i(r, 8), aow_i(r, 12), aow_i(r, 16), pt[0], pt[1], pt[2], recipe,
         rec ? "" : recipe > 0 ? " (not found)" : "", r->e[0x1c], r->e[0x1d], l->slot, l->h, aow_i(l, 0) & 0xfffffff, aow_i(l, 4),
         table, total, n, no_single, dup, n ? list : " none", n ? (signed char)c0[0x18] : 0, n ? c0[0x19] : 0,
         n ? *(int *)(c0 + 0x1c) : 0, n ? *(int *)(c0 + 0x20) : 0);
}
// A bought variant: any of the 6 weapon slots (0x140381890, as the death drop reads them) holding a weapon made from one
// of our recipes, logged once per handle with what its recipe row asked for at the last rewrite.
static void aow_bought_scan(char *chrasm) {
    static unsigned logged[32];
    static int nlogged;
    for (int i = 0; i < 6; i++) {
        unsigned h = 0;
        _Alignas(16) unsigned char e[0x50];
        ((void *(*)(char *, unsigned *, int))(g_base + 0x381890))(chrasm, &h, i);
        if (!h) continue;
        ((void (*)(void *, unsigned *, unsigned short))(g_base + 0x578950))(e, &h, 1);
        int *w = (int *)e, k = w[11] - AOW_CW_FIRST, seen = 0;
        if (k < 0 || k >= AOW_ROWS) continue;
        for (int j = 0; j < nlogged; j++) seen |= logged[j] == h;
        if (seen) continue;
        if (nlogged < 32) logged[nlogged++] = h;
        const int *a = g_aow_asked[k];
        logf("aow: bought: slot %d handle %08x recipe %d: id %d skill %d passives %d %d %d, +1c %u +1d %u | the row asked for id %d "
             "skill %d passive tables %d %d %d -> %s",
             i, h, w[11], w[0] & 0xfffffff, w[1], w[2], w[3], w[4], e[0x1c], e[0x1d], a[0], a[1], a[2], a[3], a[4],
             (w[0] & 0xfffffff) == a[0] && w[1] == a[1] && w[2] == a[2] && w[3] == a[3] && w[4] == a[4] ? "as asked" : "DIFFERENT");
    }
}
static void aow_shop_frame(int in_world) {
    static DWORD next;
    static unsigned char last[0x14];
    static int have;
    if (!in_world) { have = 0; return; }
    DWORD now = GetTickCount();
    if (now < next) return;
    next = now + AOW_POLL_MS;
    char *ps = *(char **)(g_base + 0x3c078d0), *pd = ps ? *(char **)(ps + 8) : NULL;
    if (!pd || IsBadReadPtr(pd, 0x400)) return;
    char *chrasm = pd + 0x270;
    aow_held r, l;
    aow_read(chrasm, -1, &r);
    aow_bought_scan(chrasm);
    if (have && !memcmp(last, r.e, sizeof last)) return;  // the same weapon: id, skill, passives
    memcpy(last, r.e, sizeof last), have = 1;
    aow_read(chrasm, -2, &l);
    aow_rewrite(&r, &l);
}

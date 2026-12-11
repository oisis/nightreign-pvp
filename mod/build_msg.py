"""Add the mod's menu lines to a decompressed menu_dlc01.msgbnd and write it as a DCX.

    python3 build_msg.py <language, e.g. engus> <decompressed bundle> <out .dcx>

Polish for polpl, English for every other language.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fsformats import bnd4_read, bnd4_replace, dcx_write_deflate, fmg_read, fmg_write

# Our own lines: text table -> id -> (English, Polish). Keep in sync with launcher/core.c.
OUR_TEXT = {
    # Entries in the expedition menu's Target list (NightBossMenuParam rows 101 / 102, mod/build_regulation.py).
    "CL_MenuText.fmg": {
        # "Number of Players" (the DLL: 2 Solo, no session; 1 the game's solo start plus our host session; 0 party)
        130305: ("Solo + invaders", "Solo + najeźdźcy"),  # the start button for value 1
        130408: ("Team", "Drużyna"),  # the game's "three players" (value 0)
        130409: ("Solo", "Solo"),  # the game's "one player" (value 2)
        130417: ("Solo + invaders", "Solo + najeźdźcy"),  # the game's "two players" (value 1)
        131170: ("A newer mod version (%s) is available. Update to play with others.",
                 "Dostępna jest nowsza wersja moda (%s). Zaktualizuj, żeby grać z innymi."),  # %s: filled in by the DLL
        131171: ("Your team (same password) plays mod version %s. Everyone needs the same version.",
                 "Twoja drużyna (to samo hasło) gra na wersji moda %s. Wszyscy potrzebują tej samej wersji."),
        131172: ("Squads in an expedition: %d", "Drużyny w wyprawie: %d"),  # counts overlay, %d filled in by the DLL
        131173: ("Squads looking for a player: %d", "Drużyny szukające gracza: %d"),
        131174: ("Hosts waiting in the hub: %d", "Hosty czekające w Twierdzy: %d"),
        131160: ("Invasion", "Najazd"),
        131161: ("Enter another squad's expedition as an invader.\nDefeat its host to win.",
                 "Wejdź do wyprawy innej drużyny jako najeźdźca.\nPokonaj hosta, aby wygrać."),
        # Small notices shown by the DLL: repeated while searching, and once when the search is called off.
        131162: ("Searching for an expedition to invade...", "Szukanie wyprawy do najechania..."),
        131163: ("Invasion search cancelled", "Anulowano szukanie najazdu"),
        # The start button's label when Invasion is the chosen target: while searching, and otherwise
        # (the DLL puts them in place of "Begin expedition (n players)").
        131164: ("Cancel invasion", "Anuluj najazd"),
        131166: ("Begin invasion", "Rozpocznij najazd"),
        131167: ("Waiting for the squad's host...", "Oczekiwanie na hosta drużyny..."),  # party: the host is not in the field yet
        131168: ("The invader has left", "Najeźdźca odszedł"),  # host / allies: an invader left without dying
        131169: ("You have invaded another squad's expedition!", "Wkroczyłeś do wyprawy innej drużyny!"),  # the invader on arrival
        # "Play as a summon" (NightBossMenuParam row 102): name, description, searching / cancelled notices and the
        # start button's labels while searching / otherwise
        131175: ("Play as a summon", "Graj jako summon"),
        131176: ("Join another squad's expedition as its host's summon.\nWith a password: only that squad.",
                 "Dołącz do wyprawy innej drużyny jako summon jej hosta.\nZ hasłem: tylko do tej drużyny."),
        131177: ("Searching for a host to join...", "Szukanie hosta do dołączenia..."),
        131178: ("Summon search cancelled", "Anulowano szukanie hosta"),
        131194: ("You are offline: no host can be found", "Jesteś offline: nie można znaleźć hosta"),
        131179: ("Cancel search", "Anuluj szukanie"),
        131185: ("Begin search", "Rozpocznij szukanie"),
        131195: ("Searching for an opponent...", "Szukanie przeciwnika..."),
        131196: ("Arena search cancelled", "Anulowano szukanie przeciwnika"),
        131197: ("Arena", "Arena"),
        131198: ("Three rounds, every fighter at level 15.\nArena type: 1v1 on the Shore, 2v2 or 3v3 between two forts.",
                 "Trzy rundy, każdy walczący na poziomie 15.\nRodzaj areny: 1 na 1 na Wybrzeżu, 2 na 2 lub 3 na 3 między fortami."),
        131199: ("Round 1 won (1:0)", "Runda 1 wygrana (1:0)"),
        131200: ("Round 1 lost (0:1)", "Runda 1 przegrana (0:1)"),
        131201: ("Round 2 won (2:0)", "Runda 2 wygrana (2:0)"),
        131202: ("Round 2 won (1:1)", "Runda 2 wygrana (1:1)"),
        131203: ("Round 2 lost (1:1)", "Runda 2 przegrana (1:1)"),
        131204: ("Round 2 lost (0:2)", "Runda 2 przegrana (0:2)"),
        131205: ("You won 0 of 3 rounds\nYou lost the duel", "Wygrane rundy: 0 z 3\nPrzegrałeś pojedynek"),
        131206: ("You won 1 of 3 rounds\nYou lost the duel", "Wygrane rundy: 1 z 3\nPrzegrałeś pojedynek"),
        131207: ("You won 2 of 3 rounds\nYou won the duel", "Wygrane rundy: 2 z 3\nWygrałeś pojedynek"),
        131208: ("You won 3 of 3 rounds\nYou won the duel", "Wygrane rundy: 3 z 3\nWygrałeś pojedynek"),
        # The Arena type: the MatchingDialog's row in place of "No. of Password Players" (the DLL's g_arena_type)
        131217: ("Arena type", "Rodzaj areny"),
        131218: ("1v1", "1 na 1"),
        131219: ("2v2", "2 na 2"),
        131220: ("3v3", "3 na 3"),
    },
    # The Arena type row's help line: the game shows one of these three there (by the password and its own value)
    "CL_LineHelp.fmg": {
        i: ("Arena type for the Arena entry: 1v1 on the Shore of the Roundtable Hold, 2v2 or 3v3 between two forts.",
            "Rodzaj areny dla pozycji Arena: 1 na 1 na Wybrzeżu Twierdzy, 2 na 2 lub 3 na 3 między dwoma fortami.")
        for i in (701002, 701011, 701012)
    },
}


def patch(lang, bundle):
    files = {name.split("\\")[-1]: blob for name, blob in bnd4_read(bundle)}
    replacements = {}
    for table, lines in OUR_TEXT.items():
        texts = fmg_read(files[table])
        for text_id, (english, polish) in lines.items():
            texts[text_id] = polish if lang == "polpl" else english
        replacements["\\" + table] = fmg_write(texts)
    return bnd4_replace(bundle, replacements)


if __name__ == "__main__":
    lang, src, dst = sys.argv[1:4]
    out = patch(lang, Path(src).read_bytes())
    files = dict((n.split("\\")[-1], b) for n, b in bnd4_read(out))
    print(lang, [fmg_read(files[t])[i].split("\n")[0] for t, lines in OUR_TEXT.items() for i in lines])
    Path(dst).parent.mkdir(parents=True, exist_ok=True)
    Path(dst).write_bytes(dcx_write_deflate(out))

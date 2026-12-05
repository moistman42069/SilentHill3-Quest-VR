"""turntable.py LOG [LOG ...]: writes src/vr/sh3vr_turns.inc from the rig's "VR turn table" lines (SH3 Quest VR 0.1.12,
session 52). Run the pictures' runs with SH3_TURN_TABLE=1 in their environment, right-handed (tools/sim/pics383.txt) and
left-handed (lefty384.txt, left_handed = 1): each weapon held in both hands has every turn of its other hand on its
grip tried once (sh3vr_combat.cpp second_turned) and one line logged per row of turns round the handle. A hand and
weapon read in more than one log must read the same, or this stops."""
import os
import re
import sys

PROFILES = 10
LINE = re.compile(r"VR turn table: hand (\d) profile (\d+) \(([^,]*), (\w+)-handed\) row (\d+): ([-01]{31})")


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    table = {}
    names = {}
    for log in sys.argv[1:]:
        with open(log, encoding="utf-8", errors="replace") as f:
            for line in f:
                m = LINE.search(line)
                if not m:
                    continue
                h, p, name, _, r, row = int(m.group(1)), int(m.group(2)), m.group(3), m.group(4), int(m.group(5)), m.group(6)
                key = (h, p, r)
                if key in table and table[key] != row:
                    print(f"{log}: hand {h} profile {p} row {r} reads {row}, before {table[key]}")
                    return 1
                table[key] = row
                names[(h, p)] = name
    if not table:
        print("no turn table lines in " + ", ".join(sys.argv[1:]))
        return 1
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.join(here, "..", "src", "vr", "sh3vr_turns.inc")
    lines = [
        "// SH3 Quest VR: the other hand's turns on each weapon's second grip, as the rig tried them (sh3vr_combat.cpp",
        "// second_turned, SH3_TURN_TABLE=1). Written by tools/turntable.py from the rig's logs; not edited by hand.",
        "// kTurnTable[hand: 0 left, 1 right][profile][turn round the handle / 5 + 9]: the turns across the palm (/ 5 + 15), '1'",
        "// held, '0' not, '-' outside the grip's range; none: that row is outside it (or not read).",
        "// From: " + ", ".join(os.path.basename(a) for a in sys.argv[1:]),
        "static const char* const kTurnTable[2][kProfiles][19] = {",
    ]
    for h in range(2):
        lines.append("    {")
        for p in range(PROFILES):
            rows = [table.get((h, p, r)) for r in range(19)]
            if not any(rows):
                lines.append("        {},")
                continue
            lines.append(f"        {{  // {names[(h, p)]}, the {'left' if h == 0 else 'right'} hand")
            for r in range(19):
                lines.append(f'            "{rows[r]}",' if rows[r] else "            nullptr,")
            lines.append("        },")
        lines.append("    },")
    lines.append("};")
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    held = sum(row.count("1") for row in table.values())
    print(f"{out}: {len(names)} weapon-hands, {len(table)} rows, {held} turns held")
    for (h, p), name in sorted(names.items()):
        rows = [table[(h, p, r)] for r in range(19) if (h, p, r) in table]
        print(f"  {'left ' if h == 0 else 'right'} {name:16s} {sum(r.count('1') for r in rows):4d} of "
              f"{sum(31 - r.count('-') for r in rows):4d} held")
    return 0


sys.exit(main())

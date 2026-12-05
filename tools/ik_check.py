#!/usr/bin/env python3
"""The arms' automated checks (SH3 Quest VR 0.1.12, owner 207's brief, section 10), read from a run's log.

    python tools/ik_check.py LOG [LOG ...] [--replay]

Each frame her arms are drawn the mod checks the bones it drew (src/vr/sh3vr_ik.cpp, ik_checks) and logs the counts so
far every 3600 frames (SH3_IK_CHECK=N: every N): values not finite, a bone's length off its rest length by over 1%
(stretching), a jump (an arm bone turned over 25 degrees in a frame in her chest's axes while its hand's place there,
from her shoulder, had barely moved for 8 frames), and, with what the arm is solved from settled (her hand's place
from her shoulder,
her eyes and her pelvis in her chest's axes, within 1 mm and half a degree of where they were as it began, for 20
frames), the hand off its place by over 5 mm or 3 degrees and
the elbow (from her shoulder) or forearm moved by over 5 mm or 3 degrees; and (since build 339), with her hand held
as for the jumps, her forearm within 16 cm of the eyes (where her arm starts to fade) with her hand 25 cm from them or
more, and her elbow over 10 cm above her shoulder with her hand below it. Those must all be 0. Poses her arm cannot
take are counted apart, as identified rather than failed: hand-frames past her reach, with her wrist past its range
on the best elbow, and (since build 350) with her forearm before the eyes where no place of her elbow round its circle
keeps it 16 cm off them and hers is within a centimetre of the farthest (an arm all but straight passing under them).

--replay prints, for each "wrist bent ... at most" line (the most bent pose of each 3600 frames, with the controller's
pose in the PC rig's own terms), the sim script lines that pose the rig's hands there again (tools/sim; the rig turns
both hands by hand_yaw/pitch/roll). Exit 0: every log passed; 1: a check failed; 2: a log had no check line.
"""
import re
import sys

SUMMARY = re.compile(
    r"VR check: frame (\d+): her arms over (\d+) frames: not finite in (\d+), a bone's length off in (\d+) "
    r"\(most ([\d.]+)%\), a jump in (\d+) \(most (\d+) degrees\); settled (\d+) hand-frames: the hand off its place "
    r"in (\d+) \(most ([\d.]+) mm, ([\d.]+) degrees\), the elbow moved in (\d+) \(most ([\d.]+) mm, ([\d.]+) "
    r"degrees\); past her reach (\d+), her wrist past its range (\d+) hand-frames"
    r"(?:; her forearm before the eyes in (\d+) hand-frames \(nearest ([\d.]+) cm\), her elbow raised over her "
    r"shoulder in (\d+) \(most ([\d.]+) cm\))?"
    r"(?:; her forearm before the eyes where no elbow keeps it off them (\d+))?")
WORST = re.compile(
    r"her (left|right) wrist bent (\d+) degrees at most, (\d+) on average, over the last (\d+) frames \(([^;]*); "
    r"past its range in (\d+)\); at its most \((.*?) in hand\) the controller for the PC rig: (lh|rh)_x (-?[\d.]+) "
    r"(?:lh|rh)_y (-?[\d.]+) (?:lh|rh)_z (-?[\d.]+) hand_yaw (-?\d+) hand_pitch (-?\d+) hand_roll (-?\d+)")


def check(path, replay):
    try:
        text = open(path, encoding="utf-8", errors="replace").read()
    except OSError as e:
        print(f"{path}: cannot read ({e})")
        return 2
    sums = SUMMARY.findall(text)
    detail = [l for l in text.splitlines() if l.startswith("VR check: frame") and "her arms over" not in l]
    past_lines = text.count("past its range on any elbow") + text.count("past its range on the least strained elbow")
    reach_lines = text.count("past her arm's reach (her hand stays on the arm")
    if not sums:
        print(f"{path}: no check line (the arms were never drawn by the mod, or under SH3_IK_CHECK frames)")
        return 2
    s = sums[-1]
    (frame, frames, nonfinite, length_off, length_most, jumps, jump_most, settled, hand_off, hand_mm, hand_deg,
     elbow_moved, elbow_mm, elbow_deg, beyond, past, eyes_in, eyes_cm, raised, raised_cm, eyes_forced) = s
    fails = []
    # (session 47: the forearm before the eyes and the raised elbow; logs before build 339 have neither)
    if eyes_in and int(eyes_in):
        fails.append(f"her forearm before the eyes in {eyes_in} hand-frames (nearest {eyes_cm} cm)")
    if raised and int(raised):
        fails.append(f"her elbow raised over her shoulder in {raised} hand-frames (most {raised_cm} cm)")
    if int(nonfinite): fails.append(f"values not finite in {nonfinite} frames")
    if int(length_off): fails.append(f"a bone's length off in {length_off} frames (most {length_most}%)")
    if int(jumps): fails.append(f"a jump in {jumps} frames (most {jump_most} degrees)")
    if int(hand_off): fails.append(f"the settled hand off its place in {hand_off} (most {hand_mm} mm, {hand_deg} deg)")
    if int(elbow_moved):
        fails.append(f"the settled elbow moved in {elbow_moved} (most {elbow_mm} mm, {elbow_deg} deg)")
    verdict = "FAIL" if fails else "pass"
    print(f"{path}: {verdict}: {frames} frames checked (to frame {frame}), {settled} settled hand-frames; "
          f"lengths within {length_most}%, the largest turn in a frame {jump_most} degrees, settled hand within "
          f"{hand_mm} mm / {hand_deg} deg, elbow within {elbow_mm} mm / {elbow_deg} deg"
          + (f", the forearm at nearest {eyes_cm} cm from the eyes" if eyes_cm else ""))
    for f in fails:
        print(f"    FAIL: {f}")
    for l in detail[:40]:
        print(f"    {l}")
    print(f"    identified, not failed: past her reach {beyond} hand-frames ({reach_lines} times), her wrist past "
          f"its range {past} hand-frames ({past_lines} times)"
          + (f", her forearm before the eyes where no elbow keeps it off them {eyes_forced} hand-frames"
             if eyes_forced else ""))
    if replay:
        for w in WORST.findall(text):
            side, most, mean, n, how, past_n, weapon, s2, x, y, z, yaw, pitch, roll = w
            print(f"    # the {side} wrist bent {most} degrees ({weapon}, {how}, past its range in {past_n} frames):")
            print(f"    T hand_yaw {yaw}\n    T hand_pitch {pitch}\n    T hand_roll {roll}")
            print(f"    T {s2}_x {x}\n    T {s2}_y {y}\n    T {s2}_z {z}")
    return 1 if fails else 0


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    replay = "--replay" in sys.argv[1:]
    if not args:
        print(__doc__)
        return 2
    worst = 0
    for a in args:
        r = check(a, replay)
        worst = max(worst, r)
    return worst


if __name__ == "__main__":
    sys.exit(main())

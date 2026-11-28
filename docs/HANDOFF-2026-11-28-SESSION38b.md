# Handoff, 2026-11-28, session 38 (continued): 0.1.11 nearly ready, two left-handed holds to fix first

Read docs/HANDOFF-2026-11-27-SESSION38.md first (0.1.10's release, the rig, the fit switches). This part ran owner
messages 183-191 (logged in C:/SH3Quest/notes/owner-messages-sessions1-7.txt) and stopped at owner 191's "wrap up and
do a handoff" while the 0.1.11 release checks ran.

**Nothing is committed.** The tree is main 7c9fb64 (0.1.10's handoff) plus this session's changes, all uncommitted:
android/app/build.gradle, android/app/src/main/assets/whats_new.txt, src/game/sh3.c, src/vr/sh3vr.cpp,
src/vr/sh3vr_body.cpp, src/vr/sh3vr_combat.cpp, src/vr/sh3vr_internal.h, README.md, docs/HEADSET_CHECKLIST.md and the
new docs/RELEASE-NOTES-0.1.11.md and this file. Backups before each step: C:/SH3Quest/notes/*.bak-s38f/g/h/i.

## What 0.1.11 holds (owners 183-190)

- **Holds from the game's own hands (owners 184-187).** The game's third-person hands on each weapon (vr578, kept)
  were the guide, not copied exactly. The new places are in sh3vr_combat.cpp (fit_main, fit_second, fit_main_left,
  fit_second_left, each with its comment and the old values):
  - Right-handed main: stun {{19.5,-9.2,9.5},0,0}; knife {{10.7,-3.7,3.7},8,-8}; pipe {{4.9,-1.8,4.5},8,8};
    maul {{-2.4,0.5,2.5},-4,-4}; flamethrower {{12.0,-13.0,6.5},16,24}.
  - Kept at 0.1.10's: the handgun, shotgun and submachine gun (owner 186), the right-handed katana (its handle runs
    through her forearm at the game's turn) and the beam saber's main hand.
  - Right-handed other hand: pipe {{3.4,-8.1,-4.0},12,-40}; maul {{-2.0,-15.6,-4.1},4,-24}; the flamethrower's comment
    updated (vr586).
  - Left-handed main: stun {{19.4,-9.4,6.0},0,0}; knife {{6.9,-2.1,-0.1},-8,-4}; pipe {{10.8,-3.4,2.9},8,4};
    katana {{4.5,-1.1,-3.7},0,0}; maul {{-2.8,0.5,4.5},-8,8}; flamethrower {{10.3,-18.7,4.0},16,24}.
  - Left-handed beam saber main: 0.1.10's.
  - Left-handed other hand: pipe {{-12.3,-10.0,-1.2},0,-8}; katana {{-20.1,-12.2,-5.8},-12,-16};
    maul {{-2.5,-14.6,-1.3},12,-8}; beam saber {{-1.4,6.5,-1.2},4,32}; flamethrower {{-2.8,-7.9,4.9},0,28}.
- **From the player's 0.1.10 log (owner 187).**
  - Dynamic resolution is judged by the GPU's own time where the headset reports it, stepping back up when the GPU has
    room (sh3vr.cpp).
  - The other hand solves no new wraps while it eases on or off (sh3vr_body.cpp, combat_two_hand_ease).
- **The lock-up report (owner 189).** An Explore pass found no VR code that blocks the buttons; the report matches
  faults fixed in 0.1.7 and 0.1.8. One new way in was found and fixed: a holster's draw or put-away called the game's
  weapon change at once, even during her gestures or hit reactions.
  - It now waits (sh3.c, after sh3vr_actions). After this session's last build (321), the wait was made time-based:
    3 s of the game's step (MEMF 0x070E67AC), not 180 frames, which is 1.5 s at 120 Hz.
  - A rig switch was added: SH3_TEST_BUSY=N holds each draw or put-away N frames as if a gesture played.
  - The game's event step is logged when it holds 20 s ("the game's event step N held N s").
- **Rig switches added this part:** SH3_FIT_SKIN=mm (the whole-hand margin, 0.2 without), SH3_FIT_ARM=2 (the forearm
  also read carried with the hand, the least of both), SH3_FIT_TURN, SH3_FIT_INDEX_FREE, SH3_TEST_BUSY.
- **Versions:** versionCode 12, versionName 0.1.11.
- **Docs:**
  - whats_new.txt has a 0.1.11 section.
  - RELEASE-NOTES-0.1.11.md is written, with SIZE_TBD and SHA_TBD in "Files" until the APK is built.
  - README is at v0.1.11 (the download paragraph, the apk name, the holds and Dynamic resolution lines).
  - HEADSET_CHECKLIST has six 0.1.11 items.
  - AUDIT-2026-11-25.md: not yet (see Next).

## Release checks on build 321 (checks599.sh): what they found

- vr599 (door275): ran to its end, not yet read.
- **vr600 (every weapon, right-handed): clean.** Readings: C:/SH3Quest/notes/picsum600.txt, against picsum562.txt.
  - The guns read as on 0.1.10 (the handgun's other hand 0.5 mm, was 0.4; the trigger pulls' FIT<0 as on 0.1.10).
  - Every new hold is 0.0 mm or more off the weapon, every forearm clear. The right-handed flamethrower's forearm is
    now 24.5 mm clear (0.1.10: 5.4 to 6.4 mm in).
  - The hand's turn from the real hand: stun 0, knife 11, pipe 11, maul 5 degrees (0.1.10: 34, 34, 40, 27).
  - Still to do: read the pictures whole (C:/SH3Quest/shots/vr600) against vr578. Look hardest at the stun gun, whose
    wrist bend reads 82 degrees from her eyes and 17 to 21 in the "-2" views. Is that natural?
- **vr601 (left-handed): two faults, so build 321 is not releasable.** Readings: notes/picsum601.txt, against
  picsum563.txt.
  1. **The left-handed flamethrower's main hand is in the gun:** bone -1.5 mm, fit -3.8 mm (blended skin), in every
     view, in both stances (L9-flamethrower-*). Its place {{10.3,-18.7,4.0},16,24} read 0.5 mm in vr587, a run of that
     weapon alone. In the full list it starts from another arm pose (the wrist's blended skin follows the IK's
     history). Refit it in the full-list run (lefty384 with every weapon before it), or start the fit from the place
     with SH3_FIT_LOCAL=1 SH3_FIT_SKIN=0.4 SH3_FIT_ARM=2 in that run. Then check it in lefty384 itself.
  2. **The left-handed beam saber's other hand still has the hilt in her right forearm:** arm -5.4 to -5.9 mm at
     6.3 cm (L8-beamsaber-2*; 0.1.10: -5.1). vr598 read it clear. The release notes and whats_new say "its forearm
     about a centimetre clear", which is not true on build 321. Refit it in the full-list run as above, or go back to
     0.1.10's other hand and drop the claim (0.1.10's own -5.1 was a known fault: owner 183 asked for it fixed). Fixing
     it is the rule: no known fault left at a release.
  - Everything else left-handed reads 0.1 mm or more off: stun 0.1, knife 0.3, pipe 0.3 (0.1.10: palm 2.9), katana
    0.3, maul 0.4. Every other forearm is clear, with turns of 0 to 11 degrees.
- vr602 (reload) was stopped at owner 191 (its pictures deleted); run it again on the next build.
- The game and the script were stopped; gamedir/sh3vr.ini matches sh3vr.ini.before-413.

## Next

1. Fix the two left-handed faults above. Read the pictures whole each time.
2. Build PC 322: sh3.c changed after 321 (the time-based wait and SH3_TEST_BUSY). Use `timeout 900 cmd //c
   "tools\\build_pc.bat"`, and never build while sh3.exe runs.
3. Check the holster wait on the rig: tools/sim/check286.txt (the holsters) run three ways:
   - without the switch: draws as before;
   - with SH3_TEST_BUSY=60: "waits: her gesture plays", then "after 60 frames", and the knife drawn;
   - with SH3_TEST_BUSY=400: "let go after N frames" near 3 s, the weapon left in its holster, and VR's "the game did
     not equip" after 4 s.
4. The release checks again on the new build, in one script like checks599.sh: door, pics383, lefty384, reload.
   - picsum each run against picsum562/563 (and 600/601).
   - Read every picture whole: each new hold against vr578, natural as she would hold it.
   - Grep the logs for errors.
5. Correct the notes to what the release build shows: the left-handed beam saber and flamethrower lines in
   RELEASE-NOTES-0.1.11.md and whats_new.txt. Then add the AUDIT section "## Session 38 (2026-11-28; owner messages
   183-191; release 0.1.11)", rows 207 on: 183-187 the holds; 187 the log (Dynamic resolution, the second hand's
   wraps); 189 the lock-up (the holster wait, the 20 s event log); 190; 191.
6. Android release build (`source /c/RACQuest/env.sh; C:/SH3Quest/venv/Scripts/python.exe -I tools/build_quest.py
   --release`).
   - apkcheck against C:/SH3Quest/SH3QuestVR-0.1.10.apk; put the size and SHA-256 into "Files".
   - The control-character scan, then commit (ending "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>").
   - Tag v0.1.11, push, then `gh release create v0.1.11 --verify-tag --latest --title "Silent Hill 3 Quest VR 0.1.11"
     --notes-file docs/RELEASE-NOTES-0.1.11.md <apk>`.
   - Check the digest and a download, then the post-release handoff commit. Publish without asking once all is
     checked.
7. Delete each run's pictures once read. Keep vr413-422, vr496 and vr578 (the game's hands), and vr567/m567b until
   the beam saber is settled. vr599-601 are kept for step 1.

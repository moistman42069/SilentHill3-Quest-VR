# Handoff, 2026-11-28, sessions 39-40: 0.1.11 (owner 193's headset video, owner 194's Weapon in hand rows)

**0.1.11 not published, nothing committed: start at "Next" at the end.**

Read docs/HANDOFF-2026-11-28-SESSION38b.md first (what 0.1.11 holds from owners 183-191, the rig, the release
steps). Sessions 39 and 40 ran owner messages 192-194 (logged in C:/SH3Quest/notes/owner-messages-sessions1-7.txt,
audited in docs/AUDIT-2026-11-25.md rows 207-214).

## What sessions 39-40 added to 0.1.11

- **Owner 193 (a player's headset video of the test build and their log):** "FORCE all hands to be in the proper
  position by default this update" (the rig's pictures looked right, the headset's did not).
  - The trigger finger stays on the trigger while a gun is held (sh3vr_body.cpp body_fingers, `on_it = true`): the
    controller's touch sensor lifted it whenever the player's finger rested off the trigger; the rig's sim always
    touched it, so its pictures never showed that.
  - The gun stays in her hand at full reach (sh3vr_combat.cpp combat_frame, main_pull, kMainReachPullMax 0.40 m):
    the player's log had the controller past her arm's reach over 200 times, her hand stopped at the arm's end.
  - The handgun's main hand onto the back strap: fit_main[0] / fit_main_left[0] {{10.2, -4.8, 3.0}, -1, -4} (was
    {{16.3, -6.3, 12.5}, -2, -8}); its other hand fitted again with it (fit_second[0] {{-9.0, -12.8, -5.2}, -40, 0},
    fit_second_left[0] {{-13.6, -4.7, -5.2}, -24, -4}: vr664/vr665, below; build 327 had moved them by the same as the
    main hand, which put them in it). Chosen from pictures as played (SH3_PLACE, vr636-vr638,
    vr651: m636*, m637*, m638*, m651* in C:/SH3Quest/shots/m). Build 326 had {{4.1, -3.6, 0.0}, -0.5, -2} (vr638 p0):
    the back strap covered, but her index could not reach the trigger (8.4 mm into the frame, through the grip's front
    below the trigger from the gun's left, vr640's g0-handgun-1left*), so build 326's release checks were stopped.
    Build 327's place: every finger clear as drawn, her palm 3.4 mm into the right panel, the skin blended between her
    bones 10 mm in (unseen in every view).
- **Owner 194:** "lets add an option to adjust gun positions (left right up down, etc) keeping aiming and bullet
  direction proper an connected to the gun".
  - The VR menu's "Weapon in hand" rows (sh3vr_menu.cpp, after "Two-hand grip spot" on Hands and weapons): a line
    naming the weapon, "Weapon in hand: left / right", "down / up", "back / forward" (0.5 cm a step, 5 cm at most),
    "Weapon angle: down / up" (TurnUpDegrees, 2 degrees a step), "Put this weapon back in place", "Put every weapon
    back in place". The weapon is the one drawn, else the one equipped.
  - sh3vr_combat.cpp: in_hand_shift (the cm as a place shift; right mirrored for a left-handed player) added to the
    fitted place in main_fit (play only; the rig's search, SH3_GRIP_FIT=1, never); second_natural moves the
    handgun's other hand with it (it wraps the main fist); weapon_adjust_name / _text / _step / _reset (each change
    writes sh3quest_weapons.ini: InHandRightCm, InHandUpCm, InHandForwardCm); sim_weapon_adjust(_reset) for the rig.
  - The shots, the flash and the guide dot come from the weapon's frame (gun_ray), so they leave the barrel as drawn:
    vr646/647 logged every shot "0.0 units behind the muzzle", the 20-degree tilt's shot 0.342 up.
  - The rig: xr_sim's `adjust_axis K` / `adjust_steps N` / `adjust_reset N`; tools/sim/adjust194.txt (right-handed),
    adjust194l.txt (left-handed), menu194.txt (the VR menu itself, its stick).

## Release checks on build 327 (stopped after vr656)

checks652.sh (C:/SH3Quest): vr652 the VR menu's rows (menu194: every Weapon in hand row driven by the stick, both
put-back actions, the gun back at its place exactly; sh3vr.ini's only change "door_by_hand = 1", save_options writing
every row), vr653 the door (as 0.1.10's vr620, line for line), vr654 every weapon right-handed (picsum654 against
picsum621: only the handgun's changed), vr655 left-handed (picsum655 against picsum622), vr656 reload (as 0.1.10's
vr623 but the handgun's places, 1.2 cm, moved with its new hold). Two findings stopped them:
- The handgun's other hand read 70.6 mm (right-handed) and 64.0 mm (left-handed) into her main hand as drawn
  ("other-main"). No point is that deep in a hand: the reading (sh3vr_body.cpp hand_skin_between, the rig's fit and
  picture logs only, never in play) took a vertex that far from her main hand's skin as in it when its nearest point's
  normal faced away. Build 328 counts a vertex as in the other hand only within 3 cm of its skin.
- The left-handed handgun's main hand: palm 6.3 mm into the grip's left panel (right-handed 11.3 by the same reading,
  both under her hand), her index 1.4 mm on the trigger at rest (the pad pressed on it in the pictures, m655c).

Build 328 (the 3 cm reading) as played, the handgun alone (checks662.sh): the other hand still 24.2 mm (vr662) and
29.3 mm (vr663) in her main hand: its thumb up the grip's left side where her main thumb lies (m662a). Fitted again with
the new main hand (checks664.sh: SH3_GRIP_FIT=1 SH3_FIT_SECOND=1 SH3_FIT_PLAY=1 SH3_FIT_SKIN=0.4): right-handed
{{-9.0, -12.8, -5.2}, -40, 0} (vr664, score 5.46: 3.6 mm off her main hand, 0.4 off the gun, the hand 17 degrees from
the controller), left-handed {{-13.6, -4.7, -5.2}, -24, -4} (vr665, 4.70: 4.9 mm off it, 0.5 off the gun, 4 degrees);
in every view the other hand cups the main fist from below, its fingers under the main hand's (m664a/b, m665a/b).
Build 329 holds both.

## Release checks on build 329 (stopped in vr678 at the end of session 40)

checks666.sh: vr666 menu194, vr667 door275, vr668 pics383, vr669 lefty384, vr670 reload, vr671-673 check286 (plain,
SH3_TEST_BUSY=60, 400), vr674/vr675 adjust194(l), vr676/vr677 adjust194w(l) (new: the Weapon in hand rows with both
hands: w0 as fitted, w1 3 cm right and 2 cm up, w2 3 cm back and 10 degrees down; each pictured and fired).
- vr666 the menu: line for line as vr652, the weapons ini after it the same; pictures read (m666a).
- vr667 the door: as 0.1.10's vr620, line for line; pictures read (m667a).
- vr668 right-handed: picsum668 against picsum654, only the handgun's two-hand rows changed (other-main 3.6 mm, the
  other hand 0.4 to 0.5 mm off the gun); the rows flagged below 0 the same as 0.1.10's (the shotgun's and submachine
  gun's index at full pull, 0.1 to 1.2 mm); every weapon's close and two-hand views read (m668a-c).
- vr669 left-handed: picsum669 against picsum655, only the handgun's two-hand rows (other-main 4.9, 0.5 off the gun;
  the stun gun's 0.1 against 0.4 mm the spread between runs, 0.1.10's vr622 read 0.1); pictures read (m669a).
- vr670 reload: every weapon reloaded as on build 327 and 0.1.10; only the handgun's second grip's let-go distances
  changed (its new place).
- vr671 check286: the holsters, the ammo pouch, the sprint timer and the culling test as 0.1.10's vr624; its menu step
  (5) had come to the wrong rows since before 0.1.10 (Ghost hands there; Holsters, off and on again, here: the 0.1.11
  rows) and is fixed (tools/sim/check286.txt: 21 rows down to Holsters, 12 more to Ammo pouch radius); checks666.sh
  was stopped in vr672 when the turn ended, so checks678.sh runs check286 again (vr678) and the rest.
- Session 40 ended (owner: "wrap up and do handoff") with checks678.sh in vr678: stopped, sh3.exe and the script
  killed, sh3vr.ini and sh3quest_weapons.ini put back to their baselines (before-413, before-639). vr672 and vr678's
  pictures deleted (cut off), as were the checked sets vr652-vr665; vr666-vr671 kept (build 329's, read).

## State at the end of session 40

- **0.1.11 NOT PUBLISHED, NOTHING COMMITTED** (main still 7c9fb64). build/pc/sh3.exe is build 329 and holds every
  change; the working tree's changes and untracked files (git status) all belong in the 0.1.11 commit: the docs above,
  docs/HANDOFF-2026-11-28-SESSION38b.md, this file, docs/RELEASE-NOTES-0.1.11.md, tools/sim/adjust194.txt,
  adjust194l.txt, adjust194w.txt, adjust194wl.txt, menu194.txt, eye193.txt, hold193.txt, place193.txt, ref193.txt,
  ref193s.txt and the fixed check286.txt. android/app/build.gradle is already 0.1.11 (versionCode 12).
- Build 329 read so far: the menu, the door, every weapon both hands, reload, check286's holsters (vr666-vr671).
- docs/RELEASE-NOTES-0.1.11.md still has SIZE_TBD / SHA_TBD (lines 468-469).

## Next

1. Run C:/SH3Quest/checks678.sh on build 329 (no rebuild needed; nothing runs; the inis are at their baselines):
   vr678 check286 (its menu step now at Holsters, then Ammo pouch radius stepped to 15 cm and back: read its m08560,
   m08660, m08690 pictures), vr672/vr673 (SH3_TEST_BUSY=60: "waits: her gesture plays ... after 60 frames"; 400: the
   weapon stays holstered, as 0.1.10's vr625/vr626), vr674/vr675 adjust194(l) (as build 326's vr646/vr647: every shot
   0.0 units behind the muzzle, the 20-degree tilt 0.342 up, each move the right way), vr676/vr677 adjust194w(l) (new:
   with both hands, "other-main" 0 or more in every picture of w0, w1 and w2, the other hand's fingers under the main
   hand's, the shots from the muzzle). About 20 minutes. Read every picture whole.
2. If all pass: the release (HANDOFF-2026-11-28-SESSION38b.md's steps): `source /c/RACQuest/env.sh;
   C:/SH3Quest/venv/Scripts/python.exe -I tools/build_quest.py --release`, `python -I tools/apkcheck.py
   C:/SH3Quest/SH3QuestVR-0.1.10.apk android/build/SH3QuestVR-0.1.11.apk`, fill SIZE_TBD / SHA_TBD, the control-character
   scan, one commit, tag v0.1.11, push, `gh release create v0.1.11 --verify-tag --latest --title "Silent Hill 3 Quest
   VR 0.1.11" --notes-file docs/RELEASE-NOTES-0.1.11.md <apk>`, check GitHub's digest and a download, copy the APK to
   C:/SH3Quest/SH3QuestVR-0.1.11.apk, then a handoff commit. Publish without asking (owner's standing word).
3. After it: players' reports on 0.1.11; the headset items in docs/HEADSET_CHECKLIST.md's 0.1.11 lines.

Known and judged, not faults: the handgun's main hand reads 11.3 mm (right-handed) and 6.3 mm (left-handed) into the
grip by the "palm" reading, the skin blended between her bones, under her hand in every view (build 327's pictures and
vr651); left-handed, her index's pad 1.4 mm on the trigger at rest (it looks pressed on it, m655c). The shotgun's and
submachine gun's index 0.1 to 1.2 mm in at full pull, as in 0.1.10.

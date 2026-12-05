# Handoff: session 53 (2026-12-03), 0.1.12's release build and release set

Owner message 227 (session 53): "was working in another session. pick up from where it left off. make no mistakes.
proceed wit list". Session 52's list (docs/HANDOFF-2026-12-03-SESSION52.md) carried on from its step 1.

## Done this session (builds 360-362)

- **Build 360:** vr1093's fit put in `fit_second[8]`, the other hand's row (the session 52 handoff's "about line 573"
  is `fit_main`'s row; vr1093's log says "the left hand (other, on the second grip)").
- **Sweep vr1094 (right-handed) / vr1095 (left-handed), build 360, SH3_TURN_TABLE=1:** as played, the fitted place
  still put her main hand 3.1 to 13.8 mm into the other hand in all six beam saber two-hand pictures, the other wrist
  bent 58 to 69 degrees. The fit's hand model leaves out the palm skin folding at a wrist bent that far.
- **Candidates down the hilt** (along -u, u = (0.333, 0.937, 0.109) toward the beam; SH3_PLACE, SH3_EQUIP=9 so the
  beam saber is drawn in all ten picture sets, 60 two-hand pictures each; checks1099.sh):

  | Run | Down the hilt | Hands in each other | Other hand in the hilt | Other wrist |
  |---|---|---|---|---|
  | vr1099 | 1 cm | 18.2 to 19.8 mm, in 54 of 60 | no (skin 0.5 mm in, 6 pictures) | at most 50 |
  | vr1100 | 2 cm | never (1.4 mm the least) | 0.6 mm (bones), 3.2 (skin), one set | at most 39 |
  | vr1101 | 3 cm | never (1.6 mm the least) | never (0.4 / 0.2 mm the least) | 20 to 42, mean 33 |

  vr1096-1098 tried the same places without SH3_TURN_TABLE=1, so they used build 360's compiled turn table, which was
  made at the old place. Their readings are not valid.
- **Build 361:** `fit_second[8] = {{2.8f, 0.9f, -2.1f}, -20.0f, 0.0f}` (vr1101), with a comment in
  sh3vr_combat.cpp. Pictures were checked whole (2close, 2closeleft, 2down, 2right and 2eyes): the other hand is
  round the hilt below her main hand and short of the pommel's cap.
- **Sweep vr1102 (right-handed, build 361, SH3_TURN_TABLE=1; checks1102.sh):**
  - No two-hand picture of any weapon has a hand below 0 (the hands apart by 3.2 mm at the least).
  - The beam saber: the hands 7.2 mm apart, the other hand's bones 0.5 mm off the hilt, its wrist 35 to 36.
  - gripcmp against vr668: only the beam saber's lines changed from vr1094. Other wrists vary 1 to 2 degrees
    run to run (shotgun, submachine gun, pipe one-handed: the elbow's settling).
- **Turn table:** `tools/turntable.py vr1102.log vr1095.log`. Only the right-handed beam saber's second-hand rows
  changed (rows 0-11 hold turns, 12-18 none). Every other weapon-hand came out identical to the table from
  vr1084/vr1085.
- **Build 362 = the release build.**
- **The maul's second wrist (71 degrees at the eyes, 0.1.11: 33):**
  - The turns that would ease it take the hand into her main hand just above (the log at frame 11909).
  - Its hand already sits at the shaft's end (vr400's note at sh3vr_combat.cpp ~813; vr1102's g7-maul-2close), so
    there is no room down the shaft, and the main hand keeps the game's own place.
  - 0.1.11's lower forearm came up toward her face (vr668 g7-maul-2down).
  - Documented as a trade-off, not changed.

## The release set (build 362)

- `C:/SH3Quest/checks1105.sh A|B|C|D`: runs 1105-1141, checks1045.sh renumbered.
- checks1103.sh, the same set numbered 1103-1139, was stopped in run 1104 to look at the maul. vr1103 and vr1104 are
  used numbers.
- Then `C:/SH3Quest/checks1142.sh`: vr1142, the beam saber drawn in all ten sets on build 362.
- Run as one chain in the background; outputs checks1105A-D.out and checks1142.out.
- Batch A's runs:

  | Run | Script |
  |---|---|
  | 1105 | scenes2d |
  | 1106 | appsw1044 |
  | 1107 | appsw |
  | 1108 | whole930 |
  | 1109 | hold193 |
  | 1110 | sg883 |
  | 1111 | sg883l |
  | 1112 | pics383 |
  | 1113 | lefty384 |
  | 1114 | door275 |
  | 1115 | ladder1007 |
  | 1116 | walk389 |

- Batches B-D: B 1117-1126, C 1127-1134, D 1135-1141 (1138 is hold193 with SH3_GRIP_DEBUG=1, 1141 menu194).

## Docs state (uncommitted)

- **Release notes:**
  - The new beam saber bullet has BEAM_APART and BEAM_WRIST to fill from vr1142 (and vr1112's g8 set).
  - SUPPORT_BEFORE: vr668's second hand at the eyes was handgun 103, shotgun 80, submachine gun 53, pipe 77, katana 72,
    maul 33, beam saber 111, flamethrower 78.
  - Still to fill: SUPPORT_AFTER (`gawk -f rigtools/s51/support2eyes.awk vr1112.log`), CHECKS_0112 (`tools/ik_check.py`
    on the release logs) and APK_SIZE/SHA/CERT.
  - The second-hand bullet now says her main hand's fingers close knuckle first too.
  - Still to edit:
    - The shotgun bullet's long line 119 (rewrap it, with the left-handed numbers from vr1111/vr1113).
    - Add a Known-for-now bullet on the wrists worse than 0.1.11 in some poses: the maul's second wrist, the stun gun's
      main wrist at the eyes, the left-handed pipe and shotgun.
    - The elbow table's 0.1.12 column (`gawk -f rigtools/s51/wristtable.awk vr1109.log`).
- **whats_new.txt:** WN_SUPPORT.
- **AUDIT:** row 232 is in, with AUDIT_232 to fill. AUDIT_215..231 still to fill with the release runs.
- **Owner notes:** message 227 is still to append to notes/owner-messages-sessions1-7.txt.

## Next steps (SUPERSEDED: build 362 is not the release; follow "Session 53 stopped" at the end)

1. Read every release run:
   - picsum/gripcmp of vr1112 against vr668 and vr1113 against vr669;
   - support2eyes and ik_check;
   - the exits and ini lines in checks1105*.out;
   - the pictures whole: the shotgun and the beam saber two-handed, and the others as session 51 did.
2. Fill the docs placeholders above.
3. Make the release APK and publish it; session 52's handoff, step 6, has the commands.
4. Delete the checked pictures. Keep vr668 and vr669 and the baselines in memory.

## Later in session 53: owners 228-229, the thumb and the wrists (the release set above NOT run; build 362 is not the release)

Owner 228: "WHy the Fuck is the thumb on pistol still sticing out and not wrapping around it??? proceed with list".
Owner 229: "Nothing from the latest git version should return unless its good. we should only be refining. make sure
everything is BETTER than before." (memory: feedback-better-than-last-release.md). So: every reading at least as good as
0.1.11's (gripcmp against vr668 right-handed, vr669 left-handed), no documented trade-offs, the main thumb really round
the grip.

### The thumb (builds 363-365)

- **Build 363:** SH3_THUMB_DIAG=1 (rig only): thumb_wrap logs each root try, the first search of each weapon and hand.
- **vr1143 (build 363):** every gun's MAIN hand fell back to 0.1.11's thumb along the frame ("none resting with its skin
  clear"). The second hands wrap.
  - Handgun: 155 of 160 root tries had the thumb's first joint (p[1]) 10-15 mm inside the grip; the knuckle p[0] 18 mm
    off. Submachine gun 144/167, stun gun 154/165 likewise.
  - Shotgun: 12 resting tries, none with the skin the thumb moves clear (the fallback's own skin 12.5 mm in).
  - Flamethrower: the roots clear, but nothing rested.
  - Cause: the main hands' places (the handgun's session 40 place: "the skin blended between her bones 10 mm in") put
    the thumb's base inside the grip. No wrap exists there.
- **Build 364:**
  - On a gun's main hand the root is searched from kFingerBackMost (-0.4) instead of -0.2.
  - A wrap whose skin is no deeper than the frame rest's is taken (wrap_least, thumb_rest).
  - vr1144/vr1145: every gun wraps, but the handgun's thumb lay over the top of her hand, on her palm's side of the
    grip (vr1144 g0-handgun-1close). Not acceptable.
- **Build 365:**
  - On a gun's main hand a thumb resting on the weapon counts only within 15 mm of her middle or ring finger's skin
    (WrapTry.fing).
  - thumb_rest reports where its answer came from (thumb_from, thumb_took).
  - SH3_FIT_THUMB=1 (rig): body_grip_fit asks a gun's main hand's thumb wrapped (thumb_from 1), read last with her
    fingers as fitted, and weighs the pad's distance from her middle finger.
  - The fit log prints the thumb's wrap.
- **checks1146.sh (vr1146 right-handed, vr1147 left-handed; done 17:17, results in "Session 53 stopped" below):**
  every main hand refitted:
  `SH3_GRIP_FIT=1 SH3_FIT_MAIN=1 SH3_FIT_THUMB=1 SH3_FIT_NARROW=1 SH3_FIT_PLAY=1 SH3_FIT_SKIN=0.4 SH3_FIT_ARM=1`.
- Then:
  - Put the fitted places in fit_main / fit_main_left (sh3vr_combat.cpp ~565, the left-handed table below it).
  - Check the pictures from every view: the thumb round to her middle finger on the grip's far side, nothing in the gun.
  - Refit the second hands against the new main places (SH3_FIT_SECOND=1 SH3_FIT_PLAY=1 SH3_FIT_SKIN=0.4).
  - Make the turn table again (SH3_TURN_TABLE=1 sweeps, tools/turntable.py).
  - The release notes' thumb bullet (line 94) and whats_new.txt line 26 are true only after this.

### The wrists worse than 0.1.11

- **gripcmp vr668 against vr1102:** right-handed, 24 pictures worse (submachine gun 2-sets main 62/51; stun gun 2-sets
  main 58-61/17-21; maul second 70-71/32-33; beam saber main 41-42/24-30; handgun 1leftpull100 67/50).
- **Left-handed (vr669 against vr1095):** 6 worse in gripcmp's tally plus the ones listed in the session 53 summary.
- **The release notes' elbow table** (lines 59-82) also has five tipped-up handgun poses where 0.1.12 is 3-8 degrees
  worse. That is a documented trade-off, which owner 229 rejects.
- **vr1144's SH3_WL_LOG circles at those pictures:** no place round the elbow's circle comes near 0.1.11's wrist. For
  example the stun gun 2-sets bends 60-90 degrees toward the little finger everywhere round the circle.
  - The circle is set by the shoulder. 0.1.11 took the collar from the game's animated stance (plus Jak's lift and
    reach); 0.1.12 takes VRArmIK's collar from her rest pose.
  - Pictures (vr668 against vr1144, g3-stungun-2close): 0.1.11's forearm comes down to the hand from higher.
- **checks1148.sh (written, NEVER RUN: held back at the stop so nothing ran past the session):**
  - vr1148: 0.1.11's arm on this build (SH3_IK_OFF=0:65536).
  - vr1149: VRArmIK's arm with the game's animated collar (0:524288).
  - vr1150: left-handed 524288.
  - If 1149 matches 0.1.11's wrists, the shoulder is the cause. Planned fix: weigh a second collar in the elbow search,
    the game's stance collar low-passed (so a hit's quick motion does not move the held arm), and take the one where
    her wrist strains less, eased between them.

## Session 53 stopped (2026-12-03 17:25): the state, and what to do next, in order

Owner 230: "wrap up and do a handoff that allows a new session to proceed from where you left off, missing nothing".
0.1.12 is NOT published; nothing is committed (main 61a8015; v0.1.11 d403b0f is the latest release). The owner's bar
stands: owners 228-229 above, the brief notes/owner-199-207-brief.md, publish without asking once every check passes.

### State at the stop

- **build/pc/sh3.exe = build 365** (build_pc_365.log, BUILD OK, 17:05).
- **The source has edits NOT YET COMPILED.** Build 366 compiles them first; fix any compile error before anything else.
  All are in src/vr/sh3vr_body.cpp:
  1. **SH3_THUMB_TARGET="p:x,y,z;..."** (rig only; ~1911-1929). For each weapon profile (p = weapon_shape_key()/2;
     0 handgun, 1 shotgun, 2 submachine gun, 3 stun gun, 9 flamethrower) it gives a point in the gun's model (units)
     for the main thumb's pad. It is read once. `aim` holds when the main hand holds a thumb-wrap weapon with a target.
  2. **close()** (~2042): `main_gun`; `to_target`, the pad's distance to the target in the model (via
     weapon_model_point).
     - The "on" rule also takes a pad within 8 units of the target.
     - With aim, the key drops the middle-finger term (dm) and adds min(to_target, 100) / 10 x 0.5.
  3. **SH3_THUMB_DIAG=N** now logs from game frame N, once per 600-frame slot per weapon
     (diag_slot = weapon x 1000 + slot). It logs the pad and tip in the model and their distance to the target.
  4. **SH3_THUMB_ROOT=mm** (rig; ~1976-1981): the least distance of the thumb root's line off the weapon, on a main
     thumb-wrap hand. The default is 2 mm, as before. -30 lets the root lie under her web, as the game's own hand
     has it.
  5. **weapon_is_gun() widened to weapon_thumb_wraps()** (kGun or kStun) at lines 1908 (c0_least -0.4), 1929, 1981,
     2042 and 4729 (body_grip_fit's thumb_last).
     - So the stun gun's main thumb now gets the gun rules in play too (1908, 2042). Check that in pictures.
     - In vr1146 and vr1147 the stun gun's thumb was "not found" only because 4729 still left it out.
- **Nothing is running:** no sh3.exe. gamedir/sh3vr.ini, sh3quest_weapons.ini and sh3quest_tips.ini equal their
  C:/SH3Quest/*.before-413, -639 and -1000 copies (checked 17:19). checks1148's waiter was made to exit, and the
  script was put back unrun.
- **Run numbers:**
  - Used through vr1147.
  - checks1148.sh (vr1148-1150) and checks1151.sh (vr1151-1152) are written, never run.
  - The next free number after them is vr1153.
  - The release set on build 362 ran only vr1105-1110, and vr1111 was stopped at owner 228. Those runs are
    invalid: build 362 is not the release.
  - checks1105.sh's 1112-1141 and checks1142.sh's 1142 never ran. Renumber the whole release set past the last
    run when its time comes.
- **Pictures:**
  - vr1143-1145 were deleted (checked; superseded by build 365). Their logs are kept.
  - shots/vr1146 and vr1147 are kept: their gun pictures are still to view, apart from 1146's handgun.
  - C: is at 95% (26 GB free).
  - Older sets still in C:/SH3Quest/shots, about 32 GB: vr884, vr894, vr923-960, vr991-999, vr1043, vr1044, and
    vr1102-1111.
    - Show the owner that list before deleting any (memory feedback-cleanup-show-first). vr1102 is the build 361
      sweep.
    - Baselines to keep: vr413-422, vr496, vr578, vr666-670, vr678, vr708.
- **Tools:**
  - rigtools/s51/gripcmp.py: `C:/SH3Quest/venv/Scripts/python.exe -I C:/SH3Quest/rigtools/s51/gripcmp.py
    C:/SH3Quest/vr668.log C:/SH3Quest/vrNNNN.log [pattern]`. Use vr669.log for left-handed runs.
  - rigtools/s51/support2eyes.awk and wristtable.awk.
  - rigtools/picsum.awk.
  - rigtools/s53/wlat.sh (new, copied from the scratchpad): `bash wlat.sh LOG PICTURE left|right`. It prints the
    SH3_WL_LOG circle line before a picture's shot and the wrist as drawn there.

### vr1146 / vr1147 (build 365; every main hand refitted with SH3_FIT_THUMB)

Fit places `{{x, y, z}, pitch, roll}` and the main thumb's wrap ("root / middle-last / across", the pad's mm off her
middle or ring finger's skin):

| Gun | Now in fit_main / fit_main_left | Refit (score; before) | Thumb at the refit |
|---|---|---|---|
| R handgun | {{10.2,-4.8,3.0},-1,-4} | {{24.9,8.6,12.5},-17,4} (4.96; -1, why 3 thumb) | wraps 0.00/0.08/0.00, 4.3 mm: REJECTED (vr1146 pictures: the hand rides up onto the frame, the grip below it) |
| R shotgun | {{4.4,1.3,2.5},-16,-16} | {{4.3,-0.8,2.0},-20,-24} (5.43; -1) | wraps -0.10/0.30/1.00, 14.2 mm: CANDIDATE (small move; view its pictures whole) |
| R submachine gun | {{21.8,-0.7,9.4},-8,-4} | {{21.7,-0.7,10.4},-8,-4} (-1: no valid place) | at its place before: round it |
| R stun gun | {{19.5,-9.2,9.5},0,0} | {{22.0,-10.8,5.0},0,24} (6.67) | not asked (4729, now fixed) |
| R flamethrower | {{12.0,-13.0,6.5},16,24} | none found (-1, why 3 thumb; 370 turned away) | none |
| L handgun | {{10.2,-4.8,3.0},-1,-4} | {{10.7,-4.7,8.0},-1,-4} (-1) | wraps -0.20/0.47/1.00, 13.1 mm (at a place scoring -1) |
| L shotgun | {{4.4,1.3,2.5},-16,-16} | {{-1.6,10.3,1.0},-4,-12} (4.79; -1) | wraps -0.20/0.77/0.85, 7.0 mm: a big move; view it |
| L submachine gun | {{21.2,-1.7,10.3},-4,-8} | {{22.0,-4.2,9.3},0,-8} (6.40; 5.94) | wraps -0.20/1.12/0.95, 6.3 mm: CANDIDATE |
| L stun gun | {{19.4,-9.4,6.0},0,0} | {{24.9,-12.0,8.5},-16,-8} (5.74) | not asked (4729) |
| L flamethrower | {{10.3,-18.7,4.0},16,24} | none (623 turned away) | none |

- SH3_FIT_MAIN also refitted the melee weapons in these runs. Those places are not candidates: no thumb was asked
  of them, and their places stand.
- The shared conclusion: at the current handgun and flamethrower places, no wrap with its base clear of the gun
  exists. The game's own hand (vr578, ref193) has its thumb's base at the tang, under her web, and its tip on the
  left panel's top back. Hence build 366's experiment.

### Next, in order

1. **Build 366:** `cd /c/SH3Quest/SH3QuestVR && timeout 900 cmd //c "tools\\build_pc.bat" >
   /c/SH3Quest/build_pc_366.log 2>&1`, then check for "BUILD OK". Never build while sh3.exe runs.
2. **Run the two experiments as one background chain (about 15 minutes):** `cd /c/SH3Quest; bash checks1148.sh >
   checks1148.out 2>&1; bash checks1151.sh > checks1151.out 2>&1`.
   - checks1148: the shoulder; it uses only SH3_IK_OFF, so build 366 is fine for it.
   - checks1151: the thumb aimed at the game's own tip. vr1151 keeps the root at 2 mm off; vr1152 sets
     SH3_THUMB_ROOT=-30.
   - Each script checks and restores the inis itself. If a run is stopped with TaskStop, kill the script's bash,
     its timeout and sh3.exe, then put the inis back.
3. **The wrists (owner 229: every reading at least 0.1.11's):**
   - Run gripcmp vr668 against vr1148 (0.1.11's elbow on this build) and against vr1149 (VRArmIK with the game's
     animated collar). Run vr669 against vr1150 (left-handed, 524288).
   - Run wlat.sh at the worse pictures: the submachine gun's and stun gun's 2-sets main wrists, the maul's second,
     the beam saber's main, the handgun's 1leftpull100, and the left-handed pipe and shotgun.
   - If vr1149 reaches 0.1.11's wrists, the collar is the cause. Code the second collar candidate:
     - Take the game's stance collar, low-passed so a hit's quick motion does not move the held arm.
     - Weigh it in the elbow search (arm_to's collar, sh3vr_ik.cpp ~1537-1641; the wrist-limit circle
       ~1944-2130).
     - Take the collar where her wrist strains less, eased between the two.
   - If vr1148 is better and vr1149 is not, the elbow's own choice is the cause: compare the circles' weights
     (SH3_WL_LOG).
   - The bar:
     - No gripcmp line worse than vr668 / vr669.
     - The elbow table (`gawk -f rigtools/s51/wristtable.awk` on a hold193 run): every tipped-up handgun pose at
       least 0.1.11's.
     - The forearm never across the eyes.
     - The two earlier "accepted trade-offs" are NOT accepted any more (owner 229): the maul's second wrist (71 vs
       33) and the left-handed shotgun's main wrist (60-95 vs 26-61).
4. **The thumb (owner 228):**
   - Read the logs: `grep -a "thumb diag right hand" vr1151.log` (each try: root, outer joints, met, the pad and
     tip in the model, the distance to the target) and `grep -a "thumb round the" vr1151.log` (the wrap taken, or
     the frame kept). Do the same for vr1152.
   - View each gun's 1close, 1eyes, 1left and 1closeoff pictures whole, against vr578 (the game's own hand) and
     vr668.
   - The aim is the thumb round the grip to her middle finger on the grip's far side, its tip where the game's is,
     and nothing visible in the gun from any view.
   - Choose the rule. Then compile it:
     - A per-profile table of the five targets in place of SH3_THUMB_TARGET: handgun (28.7, 20.1, -24.3), shotgun
       (-259.5, 18.6, 16.4) (its up is -y), submachine gun (32.8, 18.7, -20.4), stun gun (34.7, 20.2, -21.0),
       flamethrower (32.4, 18.5, -20.9).
     - Mirrored across each gun's middle plane for left-handed play. The handgun's plane is z = -13.9; read the
       others' from the ref193 dumps.
     - The root rule in place of SH3_THUMB_ROOT, a principled one: for example, her thumb's skin no deeper than the
       frame rest's and never visible through the gun.
     - Keep or remove the rig switches; any kept is commented as testing.
   - Adopt the shotgun's refit, or vr1147's left-handed submachine gun and shotgun places, only where their
     pictures pass whole.
   - The stun gun now takes the gun rules: check its main thumb in pictures, both hands.
5. **After any main place changes:**
   - Refit the second hands of the changed weapons: SH3_GRIP_FIT=1 SH3_FIT_SECOND=1 SH3_FIT_PLAY=1
     SH3_FIT_SKIN=0.4, as checks664.sh does. Put them in fit_second / fit_second_left.
   - Build.
   - Run the SH3_TURN_TABLE=1 sweeps: pics383 right-handed and lefty384 left-handed.
   - `tools/turntable.py RIGHT.log LEFT.log` regenerates src/vr/sh3vr_turns.inc. Build again.
6. **Check the combined build as one short set:**
   - gripcmp against vr668 / vr669: no worse line.
   - support2eyes, wristtable and ik_check.
   - The pictures whole.
   - Iterate until every reading is at least 0.1.11's (owner 229) and the thumb wraps on every gun, both hands.
7. **The release build:**
   - Run the release set: checks1105.sh A-D and checks1142.sh, renumbered past the last run, as one background
     chain.
   - Read every run: exits, ini lines, picsum/gripcmp, support2eyes, ik_check, and the pictures whole.
   - Every feature is re-checked on the release build itself (memory feedback-verify-before-publish).
8. **Docs:**
   - The release notes:
     - The thumb bullet (lines 94-98) and whats_new.txt line 26, made true.
     - The elbow table (lines 59-82) and its trade-off text: no trade-off may remain.
     - Remove the maul's and the left-handed shotgun's trade-off lines once fixed. The planned Known-for-now
       bullet on worse wrists must not be needed.
     - The placeholders: SUPPORT_BEFORE line 107 (values above), SUPPORT_AFTER (`gawk -f
       rigtools/s51/support2eyes.awk` on the release pics383 run), BEAM_APART and BEAM_WRIST (the beam saber
       all-sets run and the pics383 g8 set), CHECKS_0112 (`tools/ik_check.py` on the release logs), APK_SIZE,
       APK_SHA and APK_CERT.
   - whats_new.txt's WN_SUPPORT.
   - AUDIT: the 18 AUDIT_2xx placeholders (rows 215-232), and new rows for owners 228-229 (the thumb; better than
     0.1.11 everywhere).
   - notes/owner-messages-sessions1-7.txt has 227-230.
   - The handoff and memory.
9. **The release** (session 52's handoff, step 6, has the commands):
   - `tools/build_quest.py --release`; apkcheck against C:/SH3Quest/SH3QuestVR-0.1.11.apk; fill the APK_*
     placeholders.
   - The release commit: author moistman42069 with the noreply address, crediting the Codex code
     (docs/HANDOFF-2026-11-28-CODEX-STOP.md), ending "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>".
     The release key's passwords are never printed.
   - Annotated tag v0.1.12; push main and the tag.
   - `gh release create v0.1.12 --notes-file docs/RELEASE-NOTES-0.1.12.md --verify-tag` with the APK.
   - Check releases/latest's asset digest and a download; copy the APK to C:/SH3Quest/SH3QuestVR-0.1.12.apk.
   - The handoff commit; memory.
   - Publish without asking. Delete the checked pictures and keep the baselines.

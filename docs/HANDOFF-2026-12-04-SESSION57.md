# Handoff: session 57 (2026-12-04), SH3 Quest VR 0.1.12

Read this first, then session 56's handoff (docs/HANDOFF-2026-12-03-SESSION56.md) and session 55's (its "Next, in
order" steps 2-4 are still the docs and release steps).

**Session 57 has two halves.** Builds 387-392 (below, "Found and done this session") finished the second hand's takes
and turns, and build 392's release set was started. Then the owner stopped the release (owners 240-246): the weapon
handling is being rebuilt on one architecture. See "Session 57b-57c" and the new "Next, in order" at the end. **Build
392's release runs (vr1419-1427, vr1457-1459) are void**: every build from 393 on changes the hands, so the release set
has to be run again on the final build.

## The owner's messages

- 238 (this session): "was working in another sesh. pick up from where it was. miss/forget nothing. proceed with
  list". In notes/owner-messages-sessions1-7.txt (backup .bak-s57).
- 239: "proceed with list" (twice). 240 (on vr1426's one-handed handgun pictures): "bru why tf is the pistol like
  that? aho one hands a pistol like that? again. use online resources ... proper accurate and ntural poses ... make no
  mistakes." 241: "wehve been working on weapon grips for waaay too long ... find themostquick proper and edfcent way".
  242 (pasted): stop incremental fixes; audit and rebuild weapon handling as one system (grip metadata per weapon, both
  hands on real grip points, two-hand constraints, natural wrists and elbows, one transform authority, no snapping,
  diagnostics, every weapon validated, rig-verified versus needs-headset said plainly). 243: "just hurry tf up and
  remember this for any future sessions. proceed" (memory: feedback-weapon-handling-rebuild.md). 244: "thumb should be
  wrapped around handle and not sticking out. proceed". 245 (pasted): the thumb rebuilt anatomically (CMC opposition,
  adduction and flexion, MCP and IP flexion, the real bone axes; weapon grasp poses; both hands; no clipping,
  hyperextension, twisting or gaps; controller input never overriding the grasp; proven implementations, not offsets;
  every weapon validated; no regressions). 246: "update handoff with all new details". All of them in full in
  notes/owner-messages-sessions1-7.txt (backups .bak-s57b, .bak-s57c).

## Found and done this session

- At the start: session 56's checks1286.sh chain (build 386) was still running; waited for it ("checks done
  00:41:27") before building.
- **Session 56's take at once was in the source, unbuilt, and not in its handoff** (found by diffing against
  notes/*.bak-s56d; build 386's exe has no "second grip taken at once" string). Built in 387.
- checks1286.sh read (build 386): the resting sweeps as vr1237/vr1238; the second hand's takes 10 to 22 mm in.
- **Build 387** (sh3vr_combat.cpp): a second grip past her arm's reach taken at once, the weapon held back its whole
  way at once (took_at_once, now declared beside pull_want; "second grip taken at once (eased ..): its grip .. cm
  past her arm's reach"); weapon_shape_standin's 1.5 s limit (session 56's source). checks1291.sh: every take at once
  (8 in vr1291), the worst second-hand reading 2 to 6 mm.
- **Build 388:** sh3vr_combat.cpp two_at_once / combat_two_hand_ease(): a take at once counts as eased whole for the
  fingers' wraps and the thumb's skin reads; sh3vr_body.cpp body_fingers: as her hand takes a gun its trigger finger
  goes onto the trigger at once (trig_weapon). checks1294.sh (vr1294 first game, vr1295 pics383 kept, vr1296 lefty384
  kept): left the handgun's second thumb 4.1 mm in for 5 frames, the SMG's palm 8.3 mm for 1-3 frames, the
  flamethrower's let-go thumb 6.8-10.6 mm for 3 frames, the flamethrower's main hand 2.6-2.9 mm for 2-3 frames at its
  draw (one wrap solve a frame, 2-4 ms each on the Quest: left as is).
- The release set on 388 (checks1297.sh, renumbered +69 by rigtools/s56/renumber.sh with batch A's delete of the kept
  files and a new header) was started and stopped in its second run (vr1297 scenes2d finished and kept; vr1298's half
  run deleted; sh3vr.ini put back) to fix those.
- checks1299.sh (build 388, rigtools/s57/take389.txt: pics383 with pictures every frame of the handgun's take, the
  SMG drawn with the other hand on the shotgun's pump, and the flamethrower's let-go): **the handgun's second thumb's
  "in her main hand" reading of 16-28 mm is false** (t-handgun-7700..7712: the thumb beside her main little finger;
  row 214's vr679/vr680 found the same), and it kept the lift from taking the thumb's clear rest; the let-go view from
  the left shows only her forearm.
- **Build 389** (backups notes/*.bak-s57a: sh3vr_body.cpp, sh3vr_combat.cpp, sh3vr_internal.h):
  - sh3vr_body.cpp body_fingers: a hand that goes onto its grip at once takes its thumb's rest at once too
    (combat_two_at_once(), "thumb onto the grip at once with its hand").
  - The thumb lift: where its rest is no clearer, the thumb stays where it was drawn last frame (pre_c, pre_sw,
    pre_ln, pre_jo) if that reads clearer of the weapon and no deeper in her main hand ("thumb held where it was").
  - sh3vr_combat.cpp: a second grip is not taken on the frame its weapon is drawn (placed_weapon != game.weapon:
    "not taken on the frame it is drawn (taken from the next)").
  - The rig's "VR stand-in:" lines (SH3_THUMB_EASE_LOG=1) also each frame the other hand eases on or off its grip,
    as 2 or as 0. rigtools/s57/takes.sh LOG sums them with the thumb's eases left in, lifts, holds and takes.
- checks1300.sh (build 389: vr1300 first game, vr1301 pics383 kept, vr1302 lefty384 kept): the handgun's take now
  clean (whole hand -0.4 mm at the least, thumb's weapon reading 0.1 to 2.0 mm; "thumb onto the grip at once" 8 times
  in vr1300); no thumb hold fired. **The SMG taken right after the swap still read 15.3 mm on its grip** in vr1301
  (frame 8481, the gun 1 frame in her main hand, so the draw-frame guard passed): her main hand's fingers still
  closing round its grip from the shotgun's (the same grip at 8879 read 0.5 mm, same turn). **Build 390** (source,
  after 1300-1302): the take waits for the weapon's first 8 frames in her main hand (placed_frames < 8: "not taken in
  its first 8 frames in her main hand").
- vr1302 (389, left, kept): takes clean but the swap (8.3 mm, fixed in 390); main draws: ring -0.9 mm for 1 frame
  (SMG) and 3 (pipe) at f9-f11, the flamethrower's blended skin -2.9 for 2 (left as is, below). Resting sweeps as
  vr1295/vr1296 (vr1301 = vr1295 exactly).
- **Build 390** (build_pc_390.log). Its release set (checks1303.sh, checks1303.out) ran 1303-1311 and was stopped in
  1312 (deleted, sh3vr.ini put back): 1303-1309 clean and every picture whole (2D cutscenes, AppSW, the players'
  poses, hold193, the shotgun past her reach both hands); 1310/1311 (takes.sh): every take at once and clean, the
  8-frame wait at each swap with the other hand on the grip ("not taken in its first 8 frames", 2-3 frames, then the
  hand off the spot), none of the swap's 8-15 mm. **But with her hands still after the take, the second hand's turn
  wandered**: vr1310's katana (-5,5) take, (-10,0) read 2.11 within range from there (drawn 1001.73), (-5,0) read
  1001.12 from there (drawn 1002.38, 156% at the eyes picture), back to (-10,0) 27 frames later (112-114% settled);
  vr1311's left-handed handgun 0 -> -10 -> 0 -> -10 across the palm (the first on a reading, then as drawn); build
  389's vr1301 katana and vr1302 handgun/maul/beam saber the same. Session 55's guard (a turn settled within the range
  moves only to one drawn lighter) did not cover a turn settled past it.
- **Build 391 = the release build** (build_pc_391.log; backup notes/sh3vr_combat.cpp.bak-s57b): sh3vr_combat.cpp
  second_turned: a turn settled past the wrist's range (now_s >= 0, now_w >= 1000) moves on only to a turn drawn
  lighter (seen) or to one that reads within the range (best < 1000), never to another past it on a reading. The
  release set again: checks1341.sh (runs 1341-1378), cut in its second run when the session ended (vr1341 read: 2D
  cutscenes as before; vr1342 deleted); run again detached (nohup) as checks1379.sh A-D (runs 1379-1415) and
  checks1416.sh (the beam saber), started 02:26 as one chain (checks1379.out); reader rigtools/s56/readrelease1379.sh.
- checks1379.sh on build 391 read through vr1389 (stopped in vr1390, deleted, the inis as before): 1379-1385 as build
  390's (1383-1385 every picture identical to 1307-1309; 1382's changed pictures whole); vr1386 (right) the katana's
  turn now settled at -10,0, 114% at the eyes (156% on 390), takes as vr1310; **vr1387 (left): the handgun's other
  hand kept at its fitted hold (0,0) through every picture, 217-238% of the wrist's range** (build 386's vr1238 at
  -10 across the palm: 180-203%). The fitted hold's weight had been taken 23 frames after the take (1003.68), before
  her arm settled there (1005.09 later, vr1311), and -10 read 1002.31 from there; build 391 forbade that reading's
  move, build 390 made it and came back on the early weight. Every other weapon as vr1311.
- **Build 392** (build_pc_392.log; backup notes/sh3vr_combat.cpp.bak-s57c): sh3vr_combat.cpp second_turned: with the
  hand put (the seen cache's reference), a turn settled past the range is left once at most (put_moved) for the
  lightest reading or one within the range, and a turn left is never gone back to (left[], kept out of the best
  turn's search); a turn settled within the range stays; as the hand or head moves, every turn read afresh (as
  before: the cache, put_moved and left[] cleared). Quick check checks1417q.sh (vr1417 pics383, vr1418 lefty384),
  then the release set checks1419.sh A-D (1419-1455) and checks1456.sh (the beam saber), reader
  rigtools/s56/readrelease1419.sh; rigtools/s57/wristsum.awk (per weapon: main past N of M, other's least and most %,
  at the eyes).
- The figures move a little run to run with the arm's and turn's history (vr1310 against vr1301: the katana's other
  hand 156/111% at the eyes, the beam saber's 75/57%; vr1311 against vr1302: the left SMG's other 71/83%, the katana's
  98/87%, the left beam saber's main 110/106%): the notes take the release runs' figures.
- **Let-go with the controller left at the grip** (pics383/lefty384: left_grip 0, then the controller moved away 5
  frames later): as her hand eases off (two_w 0.82 to 0.5) it turns from its turn on the grip to the controller's and
  is drawn up to 9.1 mm into the weapon (blended skin), then as a free hand (as 0) where the controller is, inside
  the handle (thumb 17.7 mm). Inherent: a free hand is drawn where the player's hand is, and the controller's grip
  point is the handle's middle; named in the notes' Known for now. The thumb's let-go 6.8/9.1 mm (vr1300 13256/13258)
  is the same.
- Left as is (one wrap solve a frame on a hand, 2-4 ms each on the Quest): the flamethrower main hand's blended skin
  2.6-2.9 mm for 2-3 frames at each draw; on a first draw ever, as the weapon shows, a finger 0.6-1.1 mm for 2 frames
  (vr1300: 9000 ring -0.6, 11400 ring -1.1) while its wrap's joints ease in.
- Rig only, not a fault in play: in a first game the rig gives the handgun during the opening scene, where its own
  shape cannot be taken (her model drawn away from her place), so it hits the 1.5 s limit there ("not built 1.5 s into
  its first draw") and is built only once play starts (vr1294, vr1299). A player's first draw of a weapon is in play.
- Docs: release notes (a weapon's first draw; the second hand takes hold cleanly; how it was checked), audit row 236
  and the section heading (sessions 42-57), owner 238.
- Pictures deleted (checked): shots/vr1286-vr1296.

## Session 57b-57c (owners 240-246): the weapon-handling rebuild, builds 393-397

### How it started

- Build 392's release set was resumed as checks1457.sh A-D (runs 1457-1484; vr1457 door, vr1458 ladder, vr1459 walk
  read). It was stopped in vr1460 (deleted, the inis put back) on owner 240. checks1485.sh (the beam saber in pics383's
  ten sets) never ran.
- vr1486 (checks1486.sh, build 392): the handgun's main hand at five SH3_PLACE places. Every fitted place looked wrong
  to the owner's eye: the fits searched for skin clearance, not for a hand holding a pistol.
- Shooting sources read for the target hold: a high grip with the web against the tang, the index pad on the trigger,
  the middle finger under the guard, the thumb forward or wrapped, the bore in line with the forearm, the wrist
  straight. The rebuild rule is in memory feedback-weapon-handling-rebuild.md (controller -> hand -> weapon anchors ->
  IK, one authority; every port).

### Anchors: her hand laid on the gun by its own landmark (sh3vr_combat.cpp)

- Backups: notes/sh3vr_combat.cpp.bak-s57d (before 393), .bak-s57e (before the knuckle change, 395). Findings record:
  C:/SH3Quest/notes/session57b-anchors.md.
- `GripAnchor anchors[kProfiles] {on, knuckle, turn, tilt}`, right above `anchors_off()`. The knuckle is her index
  knuckle's joint in the held bone's model units (right-handed). Turn is about the grip's line (her wrist behind the
  grip). Tilt is about her palm's normal: the grip runs slantwise across the palm, little-finger knuckle forward.
- `anchor_centre(f, a) = a.knuckle + in_hand_shift - anchor_to_model(her index knuckle in grip space) / f.scale`. That
  point becomes f.palm, the controller's grip point (build_frame). anchor_hand_pose and anchor_second_move use it.
- Builds 393-394 (vr1487, vr1488): the first anchor put the OpenXR grip origin on the grip's middle. On her model that
  point is 4.5 cm behind and 3 cm under her knuckles, so the fist closed on air in front of the grip.
- Build 395: the knuckle anchor at the game's own gripping hand's knuckle place (ref193/ref0.txt: the handgun, SMG and
  flamethrower share one hand place, bone 0). With SH3_FIT_REF=C:/SH3Quest/ref193 her skin is logged by part against
  the game's hand ("move dx dy dz"). The grip debug view draws the anchor as a magenta dot with the grip line through it.
- Build 396: the tilt; SH3_ANCHOR="p:x,y,z,turn[,tilt][@frame];..." on the rig.
- **Rule for trying places:** her fingers wrap only as the hand takes the weapon. An anchor changed mid-hold leaves
  stale curls (vr1490's in-hold sweep is invalid). Set the anchor before the draw (`@100`), one place per run:
  checks1491.sh / checks1495.sh with rigtools/s57/one1491.txt. Read each run with `bash rigtools/s57/one.sh N...`.
- Fresh-draw results, handgun (curls T I M R L):
  - 1491-1494 (61/58/55, no tilt): the index NOT on the trigger, the fingers straight past the strap.
  - 1495-1496 (52 13 0.5, turn 10/20, tilt 20): closer.
  - **1497 (52 13 2.5, turn 20, tilt 20): the index on the trigger (curl 0.17, its pad on the blade the whole pull);
    M 0.80, R 0.47, L 0.58 round the front strap; eyes-view wrist bent 18 degrees.**
  - 1498 and 1500 (higher or turned 30): the middle finger stopped on the trigger guard. 1499: worse.
  - 1501 (SH3_THUMB_ROOT=-20): the old thumb wrapped once its root was allowed 20 mm in, but its middle finger was 0.03.
- **Baked in build 397:** handgun, SMG and flamethrower {52, 13, 2.5} turn 20 tilt 20; shotgun {-247, 22.5, -9} turn 20.
  Only the handgun is checked (vr1497/vr1502). The SMG, shotgun and flamethrower are not checked yet. Nor are the
  second hand on the anchor (anchor_second_move) or the left hand.
- **Open fault:** at 1497's place her palm's skin is 17.8 mm into the grip (the thenar; her model's palm is a thick
  shell), and the knuckles' skin is 1.2 mm in. The target is nothing in the gun, so the hand's place or the palm needs
  work (shift along the palm's normal while keeping the index on the trigger, or read which palm vertices are in).

### The thumb as its own joint chain (build 397; sh3vr_internal.h, sh3vr_ik.cpp, sh3vr_body.cpp)

- **Why it stuck out:** the old thumb (thumb_wrap/thumb_rest, sessions 42-54) was a curl-like finger: a root curl, one
  curl for both outer joints, a rigid swing and a lane. It refused every try whose root line came within 2 mm of the
  weapon. At the knuckle anchor the root always lies against the grip (vr1497: 118 of 187 refused, none resting), so it
  fell back to the thumb laid along the frame, pointing out.
- **`ThumbPose` {abd, flex, twist, mcp_flex, mcp_abd, ip_flex, ip_abd}** (degrees). Each joint turns about its own
  axes as the joints before carry them (`thumb_chain`, ik.cpp; quaternions q[0] = L(abd)·N(flex)·T(twist), q[1] =
  q[0]·N(mcp_flex)·L(mcp_abd), q[2] = q[1]·N(ip_flex)·L(ip_abd)).
  - L = sk.bend thumb (+ palmar abduction, toward the palm's side). N = sk.thumb_n (+ flexion across the palm toward
    the little finger). T = new sk.thumb_t / FingerGeo::twist, the metacarpal's line signed so + is pronation (the pad
    turned toward the palm's side).
  - The signs are tested per hand in setup, so both hands are anatomical. Logged at start: "VR body: right hand's
    thumb: its opposition twist about ...".
- Joint ranges, `thumb_pose_clamp`: CMC abd -30..50, flex -30..50, twist -15..40; MCP -10..65 (sideways -20..30); IP
  -10..80. No hyperextension past 10 degrees.
- **Grasp poses**, fitted by rigtools/s57/fit_chain.py to godot-xr-tools' thumbs, within 1 degree per segment:
  - kGraspWrap, their Grip: CMC 1 -15 -5, MCP 40 1, IP 58. Used by every gun's, the stun gun's and every melee
    weapon's main hand, and by the second hand on a pump, foregrip or shaft.
  - kGraspForward, their Pistol: CMC -14 -9 8, MCP 19 22, IP 41. Used by the handgun's second hand (profile 0, role 2).
- **The solve, `thumb_grasp_solve`** (body.cpp, after thumb_resting):
  - The root tries the pose's CMC ±20 degrees in abduction and flexion, plus 0/15/30 more twist (75 roots), then ±5
    round the best.
  - At each root the outer joints close from straight along the pose (0.1 steps to 1.4, then 3 halvings) until their
    own skin comes within 0.5 mm of the weapon or 1 mm into her fingers. Her trigger finger is read fully pulled. The
    weapon test (weapon_clearance) includes her main hand for the second hand. Then the IP closes alone as far as it
    goes.
  - The metacarpal's skin is weighed, not refused.
  - Key, lowest wins: +2 if not resting (pad within 3 mm of the weapon, or 4 mm of her fingers); +0.5 per 5 mm of
    metacarpal skin in the weapon; for the wrap, +0.4 per cm past 12 mm from her middle finger's middle segment; +0.25
    per 20 degrees of root turn; +0.1 per 15 of twist; up to +0.5 for outer joints under half closed; -0.08 for the
    last root (no flip-flop).
- Cached per hand (`grasp_keep`, thumb_resting's rules: the hand's place on the weapon, the shape, the pump, the
  fingers' signature) and logged "VR: frame N: the right hand's thumb grasp on the handgun (wrapped round the grip, as
  1): CMC abduction .., flexion .., opposition .. ; MCP ..; IP ..; ... resting ...".
- **Drawing:**
  - pose_fingers draws the chain when `thumb_posed[h]` (its `tpose` argument).
  - The probes lay it identically: `thumb_frames_of` / `thumb_points_of`; finger_points3 and finger_frames for the
    thumb when the lane is `kThumbPosedLane` (-2). While posed, thumb_lane[h] = -2 and thumb_spread[h] = 0, so every
    as-drawn caller gets the chain.
  - body_hand_capsules' and the skin cache's keys include thumb_pose.
- **body_fingers:**
  - On a weapon (roles 1 and 2, not while weapon_shape_standin holds it back) the grasp is the thumb's target, and the
    controller's thumb input is ignored.
  - Off a weapon, `thumb_pose_of_curl` draws exactly the old one-axis thumb from s.curl (the free hand and the world
    solver unchanged).
  - The pose eases (ease 22). It goes onto the grip at once on a take, and at once if easing would put its outer
    segments in the weapon.
  - The old weapon thumb path runs only with SH3_THUMB_GRASP=0 (the rig's before and after).
- Picture log: "drawn for the picture: its thumb's joints: CMC abduction .., flexion .., opposition ..; MCP ..; IP ..;
  its skin off the weapon (mm): metacarpal .., middle .., last .., its pad ..".
- Diagnostics: SH3_THUMB_DIAG=N logs every root tried ("thumb grasp diag") for each weapon and role from frame N. In
  vr1502 it never fired: the grasp was solved at 7178, before N=7300, so use an earlier frame.

### Build 397's first check (checks1502.sh, vr1502: the handgun from its draw, place193's views; rig-verified figures)

- Every solve rests on the weapon, with every joint in range: CMC abduction 11-16, flexion -30 (at its range's end:
  swept away from the fingers), opposition -5..+10; MCP 28-42; IP 49-70.
- Its outer segments' skin is 0.5-0.7 mm off the weapon (drawn: middle 3.9, last 0.7, pad 4.4). 21 of 83 roots clear.
- **But its pad is 29-72 mm from her middle finger's middle segment.** It rests on the grip's side, short of a wrap
  round to her fingers. Its pictures (shots/vr1502) are not read yet. The flexion pinned at -30 says the roots
  sweeping toward the fingers were in the weapon (probably the MCP or thenar against the grip, the palm fault above).
- Not checked yet: the other guns, the second hands, the left hand, melee and the stun gun, the headset.

### Build 398 and runs 1502-1506 (the last work of session 57)

- **vr1502's pictures, read whole (handgun main hand):**
  - From the left: the thumb runs from the web across the grip's left panel, forward and down, its pad on the panel.
  - From behind: the web is over the back strap and the thumb wraps onto the left panel.
  - From the right: a closed fist round the grip, the index through the guard onto the trigger, the fingertips round
    the front strap.
  - It no longer sticks out, and nothing shows through. Its tip stops about 2 cm short of the fingertips.
  - The web sits about a finger-width below a true high grip (under the tang).
- **vr1503 (SH3_THUMB_DIAG=7000):** every root turned toward her fingers had its straight thumb 3-28 mm in the grip.
  The least in were those lifted toward the palm's side. The thumb's base is as deep in the grip as her palm.
- **Build 398** (body.cpp thumb_grasp_solve): the root grid widened to abduction -20..+40 and flexion -20..+30 (3 x 7
  x 6 = 126 roots, then 8 refining).
- **vr1504 (handgun):** the same final grasp as 397. The roots lifted +30/+40 float 4-15 mm off the grip (not resting,
  rightly refused).
  - Solves as her fingers finish closing (frames 7185, 7187, 7191): the pad goes from 72 to 46 to 32 mm off her middle
    finger's middle segment (29 mm off her fingers). The reference wrap is about 31 mm.
  - Drawn at the pictures: CMC 16 -25 10, MCP 42, IP 62; skin middle 3.9 mm, last 0.7 mm, pad 4.4 mm off the weapon.
  - **The handgun's main thumb is done on the rig (needs the headset).**
- **Palm, every anchor 1491-1504:** her palm's skin 12.7-17.8 mm in the grip, with 27-73 of its 165 vertices within
  1 mm, while her knuckles just touch it. Her model's palm is rigid (skinned 90%+ to the hand bone) and can't cup round
  a grip the way a real palm does.
  - It is hidden inside the grip in every picture. The SH3_FIT_REF comparison: her palm's centroid is 45 mm from the
    game hand's (move -15.2 15.9 2.1 units; 1 handgun unit is about 2 mm).
  - Still open against the brief's "nothing in the gun": decide between moving the hand out (the knuckles then lift
    off) and stating it as hidden.
- checks1505.sh was void: a sed renamed guns1489.txt to a file that doesn't exist. It was stopped; the game, script and
  timeout were killed, the inis checked unchanged, and vr1505 deleted.
- **vr1506 (checks1506.sh, build 398: pics383's four gun sets, every gun from its draw; pictures NOT read):** the grasp
  log per gun and hand is in vr1506.log ("thumb grasp on").
  - **The second hands re-solve every 1-2 frames while they ease onto their grips**, and their chosen roots jump
    (left SMG and flamethrower: abduction -19..+11, opposition -5..+25). Many rest on her main hand, their pads 10-16
    mm off the weapon.
  - Needed: solve the second hand only once it is on its grip (combat_two_hand_ease at 1), or keep the last grasp
    while it eases. Make the hysteresis stronger. Also limit the cost: each solve tries up to 134 roots, which could
    be several ms on the Quest.
  - The flamethrower's main hand: its first solve not resting (pad 3.9 mm off), then resting on her fingers. Its tip
    ends 5.6 mm from her middle finger.
  - **Log fault:** a "none clear" fallback prints 999999995904.0 for the pad, fingers and metacarpal (the least-in
    result carries no readings). Print "none" or fill them.

### Files, rig and state

- Source: uncommitted as before. The exe is build 398's (build_pc_398.log). No sh3.exe running, the inis at their
  defaults (checked after 1505's stop).
- The handoff backup is notes/HANDOFF-2026-12-04-SESSION57.md.bak-s57c.
- Rig scripts:
  - checks1486-1502.sh in C:/SH3Quest.
  - rigtools/s57: one.sh, anchors.sh, one1491.txt, guns1489.txt (pics383's four gun sets, SH3_EQUIP="1,2,3,10"),
    fit_chain.py (the thumb fit; run with the venv's python -I), refparts.py (the game hand's parts from ref193).
- The docs are not yet updated for 393-397: docs/RELEASE-NOTES-0.1.12.md lines 94-118 (turned hands, the thumb) and
  android/app/src/main/assets/whats_new.txt lines 26-34 describe the old thumb search and fitted places.
- Pictures to delete once their findings are in the notes: shots/vr1457-vr1504 (all checked or recorded here).
  vr1506 is unread. The shots folder is 33 GB. Keep the baselines (vr413-422, vr496, vr578, vr666-670, vr678, vr708).

## Next, in order

1. Read vr1506's pictures whole (shots/vr1506: the four guns, one-handed and with the second hand; rigtools/s57/sheet.py
   for 2x2 sheets; crop with the scratchpad's crop.py pattern or PIL). The handgun's main thumb is done (vr1502).
2. Code, one build (399):
   - The second hand's grasp: solved once it is on its grip, kept while it eases, stronger hysteresis.
   - A cost limit per frame.
   - The "none clear" log fix.
   - Decide the palm (hidden overlap or move the hand out; see "Palm" above).
   Then run checks1506.sh's pattern as a new number (copy it with sed on the run number ONLY: `s/^run 1506/run N/`;
   never a global replace, which broke 1505).
3. Every weapon, each from its draw: the four guns (checks1489.sh pattern, new run numbers from 1507); the SMG,
   shotgun and flamethrower anchors (adjust as the handgun's was); the second hands (handgun thumbs forward; pump,
   foregrip, shaft wrapped); left-handed (lefty384); melee and stun (pics383, hold193). Read the wrist figures and
   every picture whole. No regressions to session 56-57's takes and turns (takes.sh).
4. Then remove the old weapon thumb search (thumb_wrap's weapon path; keep what the fist fits in sh3vr_combat.cpp
   still call) and update comments.
5. Docs: release notes (anchors and the thumb chain, said as rig-verified or needs-headset), whats_new, AUDIT rows,
   notes/session57b-anchors.md, this handoff, memory (sh3-quest-idea.md, MEMORY.md).
6. The release set on the final build: checks1419.sh / checks1457.sh A-D renumbered, plus checks1485.sh (the beam
   saber). Read it whole as session 57's first half did:
   - rigtools/s56/readrelease1419.sh, takes.sh, setsum.sh, wristpct.awk + wristsum.awk.
   - Every picture with rigtools/s57/sheet.py.
   - One sh3.exe at a time; put the inis back after a cut run.
7. Release (session 55's handoff step 3: build_quest.py --release, apkcheck against 0.1.11, APK_* in the notes, the
   release commit crediting the Codex code, tag v0.1.12, push, gh release create, the APK copied to
   C:/SH3Quest/SH3QuestVR-0.1.12.apk, the handoff commit), then ask the owner about replying to or closing issues 1-3.

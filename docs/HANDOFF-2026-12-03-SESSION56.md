# SH3 Quest VR: session 56 handoff (2026-12-03), 0.1.12 in progress, uncommitted

Read this first, then session 55's handoff (docs/HANDOFF-2026-12-03-SESSION55.md: its "Next, in order" steps 2-4 are
still the docs and release steps) and session 53's steps 7-9.

## The owner's messages

- 236 (to session 55): "wrap up ad do handoff with a copy paste prmpti can use for another session".
- 237 (this session, the prompt from 236): finish the release set on build 378 and read it all, decide on the second
  hand's thumb in the weapon after a long turn (fix it or name it), the last placeholders, release 0.1.12, then ask
  about replying to or closing issues 1-3. Both are in notes/owner-messages-sessions1-7.txt (backup .bak-s56).

## Found and done this session

- At the start: no sh3.exe of ours was idle; session 55's release chain on build 378 was still running (batch B,
  vr1183). The inis matched their backups.
- Read on 378: vr1177/vr1178 against vr1224/vr1225 (`rigtools/s55/readsweep.sh`, wristpct, support2eyes). vr1177 =
  vr1224 exactly. vr1178 differs only in the left second hand (smg other 83 not 86%, katana other 95-98 not 100-103,
  beam saber other 88-89 not 98-100; at the eyes left 71 32 34 60 62 60 64 61). The release notes now take vr1178's
  figures (backup C:/SH3Quest/notes/RELEASE-NOTES-0.1.12.md.bak-s56): second hand at the eyes left-handed, the katana
  "10 left-handed", the left katana's second wrist "at the edge of it (95 to 98% on the release build's run, 100 to 103%
  on another...)", the left smg's main wrist 101% (was 104%). Door (1179: opened by hand, frame 8141), ladder (1180:
  climbed, off after 319 frames), reload and the holsters (1182-1185) exit 0, arm checks pass.
- **The second hand's thumb in the weapon after a long turn (fixed, build 379).** vr1223 (build 377) frames
  10757-10805: the left pipe's other hand turned 45 degrees; its thumb's rest there was open (0.00) but its drawn curl
  eased down from 0.13 at 22 a second, its skin 9.1 mm in the pipe at 10790. sh3vr_body.cpp body_fingers: while a
  thumb on a weapon eases (curl, swing, root, lane), its drawn skin is read (thumb_skin_clear, and against her main
  hand on the second grip); where it reads in by more than 0.5 mm and its rest reads clearer, it goes to its rest at
  once. Not while the other hand eases on or off its grip. SH3_THUMB_LIFT=0 is the old ease (rig); SH3_THUMB_EASE_LOG=1
  logs every easing frame. sh3vr_combat.cpp second_turned: SH3_TURN_FLIP="N:r1,p1:r2,p2" (rig only) sends the other
  hand between two turns every N frames.
- checks1226.sh (build 379, the left pipe in all ten lefty384 sets, flipped 0 <-> -45,-10 every 40 frames): vr1226 with
  the fix off, the thumb as drawn in the pipe in 965 frames, up to 16.7 mm, the 2left pictures' other hand 9.6 mm in;
  vr1227 with it on, 173 lifts (the rest 0.1 mm off at the least), every picture's other hand 0.1 mm or less in. Seen
  whole: L5-pipe-2left-left, the thumb tip in the pipe (1226) and beside it (1227). With the curl-only path between an
  open rest and one wrapped round the pipe passing through it, the thumb moves between them in one frame while its
  hand turns.
- **Also found in vr1227: the main hand's thumb rest itself in the weapon after a scene** (frames 7298-7339: as play
  came back from a scene with the pipe in hand, none of the first 12 tries by key read clear, the first by key was
  taken, 11.4 mm in the pipe, kept until the cache's 30-frame search). Fixed in the source (build 380, not yet built
  at this writing): thumb_rest reads up to 36 tries on either hand (was 12 on the main hand); thumb_rest_in[h] marks a
  rest whose skin read in, and thumb_resting keeps such a rest 6 frames, not 30; the "none of N tries read clear" log
  line now also for the main hand in play. Backup notes/sh3vr_body.cpp.bak-s56a (before these search edits).
- Build 379's release set (checks1228.sh, runs 1228-1265) was started and stopped in its first run for the above;
  vr1228's half run deleted; the script kept as checks1228.sh.release379 (to renumber). Run numbers 1228/1229 were then
  used by checks1228ease.sh (build 379, pics383/lefty384 with SH3_THUMB_EASE_LOG=1: the normal-play baseline).
- Pictures deleted (checked): shots/vr1170-vr1185, vr1208, vr1224-vr1227.
- vr1228/vr1229 (build 379, normal play, SH3_THUMB_EASE_LOG=1) and vr1230/vr1231 (build 380): the main hand's thumb
  read in the weapon for 35-64 frames after every draw (the SMG 10.9 mm, the maul 14.6 then 4.1, the beam saber 4.5);
  380's search changes did not move it (role 1 kept-easing frames 21 -> 21, 24 -> 23). **Cause (vr1230 frames
  11444-11493, the maul):** each weapon's own shape (sh3vr_shape.cpp) had its faces taken only 36 frames into its
  first draw of a game and its field built after (~10 frames); until then her fingers and thumb read the capsules,
  fatter than the weapon (the maul's handle capsule 2+ units past its mesh), so no thumb try read clear. **Fix (build
  381):** sh3vr_shape.cpp takes the faces 8 frames in (a field to use at once) and again at 36 to check it (same within
  0.05 units, else built again from the later ones and swapped in once ready); checked faces are kept in the game's
  folder, sh3quest_shapes.bin (magic SH3QSHP1, v1; per weapon profile, sigs, draws, floats), and as a later game
  starts each kept weapon's field is built from them (one thread, one after another), checked at 36 frames as above.
  SH3_SHAPE_EARLY=0 (0.1.8's one take at 36), SH3_SHAPE_FILE=0 (none kept or read). shape_wanted now returns the frames
  to wait (0, 8, 36); shape_generation() counts fields become ready, and the thumb cache (ThumbKeep.shape) and the
  finger wrap cache (wrap_of's key) re-search when it changes. Backups: notes/sh3vr_shape.cpp.bak-s56,
  sh3vr_combat.cpp.bak-s56b, sh3vr_body.cpp.bak-s56b. The SH3_TURN_FLIP comment now names checks1226.sh.
- checks1232.sh (build 381): pics383 with no kept shapes (1232), pics383 with them kept (1233), lefty384 kept (1234).
  Every early take matched its 36-frame check (0.000-0.008 units); kept fields ready before any draw. Role 1
  kept-easing frames 21 -> 18 (1232, first game: the shape ready 19 frames into the maul's draw, was 49) -> 3 (1233,
  kept); left 23 -> 13 (1234). The rest all at draw frames: no thumb try read clear on a draw's first frames even with
  the real shape.
- **Build 382** (rig log SH3_THUMB_EASE_LOG also prints "VR thumb draw:" each of a hand's first 12 frames on a weapon:
  its thumb and her palm as drawn against it; a thumb rest read in is searched again every frame in a hand's first 8
  frames on a weapon (ThumbKeep.since), 6 after; the early take at 4 frames, not 8). checks1235.sh: vr1235 (right, none
  kept), vr1236 (left, kept). **Found:** at every weapon's first draw in a game her PALM as drawn lay 1.9-14.7 mm in the
  weapon for 3-8 frames, clearing on the very frame the game's own grip was read ("VR native grip", capture_native: 8
  still frames of the game's hand): till then main_fit is null and the weapon sits at 0.1.7's measured hold. The grips
  read the same in every run: every weapon but the shotgun (its held bone 0) on her right hand bone itself (o 0, axes
  identity, the fist 24.4 -1.1 -14.3); the shotgun's own.
- Also in 1234/1236 (kept shapes): the left maul's main middle finger wrap 0.65/0.45/0.21 left the skin at its root 0.6
  mm in the handle ("blended", BONE<0 in picsum), allowed by session 51's rule (no deeper than at the contact curl);
  build 380's wrap there was 0.65/0.40/0.37, 0.5 mm out. History-dependent (the wrap cache keeps a wrap within 1 mm).
- **Build 383:** sh3vr_combat.cpp seed_natives (from place_weapon): a weapon held by its root (hold bone 0) gets her
  right hand bone's grip (o 0, axes identity, palm from ik_hand_bone_for_pose) before it is read (NativeGrip.seeded 1);
  grips read are kept in sh3quest_grips.bin (magic SH3QGRP1; p, h, 15 floats) and loaded at start (seeded 2);
  capture_native still reads a seeded grip and takes the reading (logs "known before it was read (...): the same /
  this reading taken"), saving the file when new or moved. SH3_SHAPE_FILE=0 turns this file off too.
  sh3vr_body.cpp finger_wrap: where the wrap found has skin in (as deep as at the contact curl), a search for one with
  all its skin out (0.1 mm allowed) runs first (search(2)); none, the first wrap where it keeps, else session 51's.
  checks1237.sh: vr1237 (right, nothing kept), vr1238 (left, shapes and grips kept).
- rigtools/s56/renumber.sh OFFSET BUILD writes the release set (checks1228.sh.release379, checks1265.sh,
  readrelease.sh) with run numbers moved past the last run.
- checks1237.sh read (build 383): vr1238 (left, everything kept) 108 draw frames, thumb 0.1 mm off at the least, palm
  0.3, nothing kept easing; vr1237 (a first game): the shotgun's 3 frames before its grip was read (palm 11.6 mm in) and
  each weapon's frames before its shape was built. The left maul's middle finger 0.5 mm out again.
- The release set on 383 was started (checks1239.sh A, renumbered +11) and stopped in vr1240 to settle the first draw
  (vr1239, scenes2d, finished and kept as a run number; vr1240's half run deleted; inis put back).
- **Build 384:** sh3vr_combat.cpp kKnownGrips: the shotgun (held by its bone 1) given its grip before it is read, as
  every reading on the rig found it (vr1277: read "the same" within 0.07 units; exact floats from its kept file put in
  for 385); the rig's SH3_SHAPE_WITHHOLD=N (sh3vr_shape.cpp ready_field, shape_hand_frames from place_weapon,
  shape_withheld, shape_truth): each weapon's own shape read as not built its first N frames in her hand, as on its
  first draw ever, and "VR stand-in:" lines of her whole hand as drawn (hand_skin_clear) against the stand-in and the
  weapon itself; SH3_SHAPE_EARLY=N. checks1277.sh: vr1277 (first game: the shotgun's draw clear), **vr1278/vr1279
  (shape held back 40 frames): her hand as drawn 1 to 15 mm in the weapon itself on every weapon, every frame, both
  hands (fingers closed round the capsules)**; the other hand also 10 to 21 mm in for 1-2 frames as each two-handed
  weapon is drawn (whether only with the stand-in: 385's log says); vr1280: every weapon's take 1 frame in matched its
  36-frame check (0.008 units at most). rigtools/s56/standin.sh LOG sums the "VR stand-in:" lines.
- **Build 385:** until the weapon's own shape is built her hand on it is held open (sh3vr_combat.cpp
  weapon_shape_standin, sh3vr_body.cpp body_fingers open_hand; SH3_STANDIN_OPEN=0 the old way), closing round it once
  built; the first take 1 frame in (was 4); the "VR stand-in:" lines also each of a hand's first 40 frames on a weapon
  with SH3_THUMB_EASE_LOG=1, built or not. Backups of 384's start: notes/*.bak-s56c (shape, combat, body, internal.h).
  checks1281.sh: 1281 first game, 1282/1283 held back 40 (right, left), 1284/1285 kept (right, left).
- **Read (385):** vr1282 (held back 40): the open hand **4.5 to 17 mm in the weapon itself** (her knuckles' blended
  skin, her thumb): a straight hand placed where the grip holds the weapon is in it as much as a closed one. **The
  open hand does not work.** vr1281 (first game): with the shape built, every take of the second grip has a grab-on
  transient (the SMG's at frames 8872-8886: blended skin and thumb up to 22 mm in, out over 15 frames): the fingers ease
  from the free hand's fist through the weapon to where they meet it, and the thumb lift did not run while the other
  hand eased on. 1281's resting sweep also read the katana's other wrist 156% (1237: 115%); 1282 (kept) matched 1237
  except that and the pipe's main wrist 91% (80%), history-dependent (second_turned, the elbow): re-check on 386.
  The chain was cut in vr1283 by the session's end (half run deleted, sh3vr.ini put back); 1284/1285 never ran.
- **Build 386** (backups of the start: notes/*.bak-s56d: d3d8.c, sh3vr.cpp, sh3vr.h, sh3vr_body.cpp, sh3vr_combat.cpp):
  until a weapon's own shape is built (its first draw ever only; then kept) **the weapon is held back, not drawn**:
  d3d8.c dev_DrawIndexedPrimitive and vr_draw_passes take its faces (her_shadow_capture, which feeds
  combat_weapon_mesh and the shape) but draw nothing of it, its reflection neither (sh3vr_weapon_held_back); its
  shadow is skipped (sh3vr_shadow_part); her hand on it is as the player holds it (body_fingers open_hand: s.want).
  SH3_STANDIN_HIDE=0 (rig): drawn, closed round the capsules as before 385. **The grab-on:** body_fingers clamps each
  finger on the weapon (roles 1, 2, not the thumb nor a trigger finger on its trigger) to its contact curl at once
  (past it, opened) and to free_from (under it, closed), easing only between; the thumb lift (vr1227's fix) now runs
  while the second hand eases on or off too (its rest taken only if clearer). standin.sh reads the new suffix ("the
  weapon held back": hidden/shown). checks1286.sh: 1286 first game, 1287/1288 withhold 40 (right, left), 1289/1290 kept.
- **Build 387 (in the source after 386's checks started):** a weapon is held back 1.5 s in the hand at the most
  (sh3vr_combat.cpp weapon_shape_standin, placed_at set where placed_frames starts): its take waits while it fires or
  is reloaded (combat_weapon_mesh), and a shape out of bounds (state 3) is never built, so without a limit it could stay
  hidden; past it, drawn round the capsules as before until built, logged once a weapon ("not built 1.5 s into its
  first draw"). `now` counts display periods (frame_dt), so 1.5 s is 108-180 frames.

## Next, in order

1. Read checks1286.sh with rigtools/s56/standin.sh and rigtools/s55/setsum.sh: no hand in the weapon from its first
   drawn frame (the held-back frames do not count: nothing drawn), every take of the second grip clean, the resting
   sweeps as 1237/1238 (the katana's other wrist, the pipe's main wrist), pictures whole: the weapon present once
   built.
2. The release set on the final build: `bash rigtools/s56/renumber.sh OFFSET BUILD` (OFFSET past the last run; the
   kept files deleted at the start of batch A, as checks1239.sh does), then rigtools/s56/readrelease<N>.sh; every
   picture whole.
3. Docs: release notes (a bullet for the first draw: the shapes and grips kept, the weapon held back until its shape
   is built on its first draw ever (a tenth to a third of a second), the hand taking hold never through it; BEAM_APART, BEAM_WRIST, CHECKS_0112; the left-handed and Known-for-now
   figures from the final runs), AUDIT_215..235 State column plus a row 236 (owners 236-237), APK_* after the APK;
   this handoff; memory.
4. Release (session 55's handoff step 3), then ask the owner about issues 1-3.

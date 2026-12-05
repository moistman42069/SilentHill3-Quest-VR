# Handoff, 2026-11-29, sessions 43-46: 0.1.12 (the elbow, the thumb, the second hand, the game's stances, the stomp lock, footsteps)

0.1.12 is RELEASE_STATE. Sessions 43-45 and a Codex pass wrote it (docs/HANDOFF-2026-11-28-SESSION42.md for where it
started, docs/HANDOFF-2026-11-28-CODEX-STOP.md for Codex's review); session 46 finished it from the files as they stood
(session 45 stopped on a usage limit with two arm fixes and a test switch unbuilt). Some of the code is Codex's
(held_finger_target, thumb_wrap's resting candidates); the commit says so.

## The owner's messages (C:/SH3Quest/notes/owner-messages-sessions1-7.txt, 199-211, and session 46's)

- **199-207:** the 12-section brief, "Comprehensive Weapon Grip and Full-Body IK Overhaul", pasted with 199 and again
  in full with 207 ("dont forget this ... prompt"), saved whole at C:/SH3Quest/notes/owner-199-207-brief.md. Never
  forget it: every later step is checked against it (the table below says what covers each section).
- **208-210:** a player on 0.1.9 and 0.1.11: after rapid fire, gliding wherever they aimed, no doors, monsters ignoring
  them; their logs: stomps on a downed monster with the stick held and Sprint on.
- **211:** a player: the footsteps in the left ear only ("double check and fix/adjust as needed").
- **Session 46:** "was working in another session. pick up from where it left off. miss/forget nothing. make no
  mistakes. proceed with list" (twice, with "I hit my usage limit ... continue" between).

## What 0.1.12 holds (all in the release commit)

- **The elbow** (sh3vr_ik.cpp elbow_pick / elbow_try): each frame 24 places round the shoulder-hand circle, refined,
  weighed by the wrist's bend by its axis (free within 10 degrees toward the palm or back and 5 to the side, the old
  weight at 60 and 22, a steep wall past 70/60 and 30); the forearm's twist past 80 degrees from the game's middle
  (weight levelling off at 4); the elbow off its hinge; down and out; the trunk, the forearm and the eyes kept clear;
  over the shoulder only as needed; the last frame's elbow (by distance or angle round the circle, per 72 Hz frame).
  The pole is eased round the shoulder-hand line (15 degrees a frame at most).
  - Held level the wrist bends 17 degrees (0.1.11's elbow: 12), held far out 7 (4): inside the free window, so the
    other terms place the elbow. Build 336 tried a light weight on a small bend itself (up to 25 / 12 degrees,
    constant past them): vr784 showed the level hold unchanged (its weight 0.07 where it was 0.01, the other terms
    still winning) and other poses moving by a degree or two either way, so it was taken out (build 337 is build 335's
    code). To straighten it, first log each term at the pick for that pose (none is logged apart today).
- **No stretch:** kArmStretch 1.0 (was 1.12). The collar lifts and reaches up to 6 cm; past that the hand stays at
  the arm's end and the gun is held back to it (0.1.11's main_pull), told in the log.
- **No flips:** the twist unwrapped from the last frame's and drawn at most 20 degrees a frame; the upper arm's roll
  about the shoulder-hand line kept from frame to frame (at most 15 a frame), applied when no hinge is asked too
  (session 46, vr749's 83-degree turn); the arm's history reset on a new model. The upper arm's first turn onto its
  hinge, once the hinge is learnt, eased in at the same 15 degrees a frame (solve_two's ease_first; session 46:
  vr764-vr766, 35 to 78 degrees in a frame at the quick raise). A hand that jumps over 20 cm (as at 72 a second) or 90
  degrees in a frame on her chest, as a controller found again does, sets her arm anew there, the pole, the hinge's
  turn and the twist not eased after it (session 46: vr763-vr767, her forearm catching up 25 to 32 degrees a frame for
  up to 18 frames); logged "her ... hand jumped ... her arm set anew there". Build 338's door and every-weapon runs
  (vr796, vr797) pass the jump checks that vr763 and vr764 failed.
- **A still hand keeps a still elbow** (session 46, vr749): the elbow's hinge and the forearm's middle are learnt from
  the game's animation only while her hand moves on her chest (over 1 mm or half a degree since it last learnt).
- **The thumb** (sh3vr_body.cpp thumb_wrap, the lane model in sh3vr_internal.h: thumb_lane, kThumbAcross,
  thumb_joint_axis): each joint closes (up to 45/72/63 degrees) until it rests on the grip or the middle finger; the
  best 12 resting candidates; the cache keyed on the fingers it rests on and the main hand's geometry; along the frame
  only when no place round the grip is clear.
- **The second hand's fingers** (held_finger_target, wrap_way): a finger that meets nothing closes fully; a joint may
  open to clear an edge; one that meets the weapon or the other hand rests on it joint by joint.
- **The game's own two-handed stances** (sh3vr_combat.cpp kHolds, fit_second, fit_second_left): the flamethrower's
  other hand just ahead of the tank (from the hip, as the game holds it; 0.1.11's "like a pistol" note corrected), the
  shotgun's pump hand on the pump's rear half. The two-hand turn eases out from 8 cm to 6 between the hands (D5).
- **The stomp lock** (sh3.c sub_004D83B0, her_walk_state / her_busy / busy_hold_off / her_stomp): VR walks and turns
  her only in the game's walk states (0x0A-0x18 and 0x29, native state 13 included), clears only the walk factor it
  set itself as another state starts, starts over on a new run; a 6 s watchdog logs an action of hers and clears a VR
  walk factor left in it; the quick raise speeds only the ready's and the shot's animations.
- **Footsteps in both ears** (sh3.c sub_0060BAE0): a 3D sound's pan from atan2(x, +-sqrt(y^2 + z^2)) from the eyes
  with Spatial sound (its whole direction), not its way across the floor alone; the behind-softening the same way.
- **Checks in the game** (sh3vr_ik.cpp ik_checks, every frame her arms are drawn, the headset included): values,
  bone lengths, jumps over 25 degrees in a frame with the hand still 8 frames, the settled hand and elbow (anchored
  where they settled, in her chest's axes); logged every 3600 frames (SH3_IK_CHECK=N: every N). tools/ik_check.py
  reads them from any log (pass/FAIL) and --replay turns the log's worst wrist poses into rig script lines.
- **The grip debug view** (SH3_GRIP_DEBUG=1, PC rig): the controllers, the weapon's frame, the hands' targets, the arms
  and the elbow's pole, the weapon's and hands' collision shapes, the final bones' axes.
- **Rig:** xr_sim.cpp (head_x and friends for steps211), tools/sim glide208, stomp208, steps211, third204; hold193
  one line longer. Test switches in sh3.c: SH3_STEER_AT_ATTACKER, SH3_SWEEP_ATTACKER, SH3_ATTACKER_HP,
  SH3_STAY_BY_DOWNED (session 46).

## The brief, section by section (what covers each; rig checks told apart from headset tests)

| Section | What covers it | Checked how |
|---|---|---|
| 1. References | FRIK, ROCK, VRArmIK, SHF_UEVR, SH2_UEVR, Doom3Quest, DOOM-3-BFG-VR, ozz-animation, godot-xr-tools, the PC VR mod, and our Halo, Jak and Ratchet ports, read in source (session 42's handoff, its table; clones in C:/SH3Quest/refs). Ideas only, no code; VRArmIK and SH2_UEVR credited in CREDITS.md and the notes, the rest named. | - |
| 2. Root causes | Session 42's handoff, "Root causes found": the wrist's bend never weighed (a fixed elbow hint) and the wrist's skin blended between hand and forearm; a thumb model that could not wrap; the rig 10 degrees off the Quest's grip; the second hand's fingers stopped short; the flamethrower's and shotgun's second hands off the game's own. The pipeline audit (below) for the rest of the list (spaces, order, overwrites, mirrors and shadows). | Rig runs vr700-vr733 |
| 3. One grip system | sh3vr_combat.cpp: every weapon's profile in its own axes (kWeapons, kHolds, kShapes, fit_main / fit_second and their left-handed tables, kTriggers, the reload parts in sh3vr_reload.cpp kGuns), fitted to her hand as drawn and to the game's own hands (0.1.10-0.1.12). The controller drives the weapon's frame; the hands' targets come from it; the arms solve to them; the weapon is drawn from its frame, never moved by the drawn hand. | pics383 / lefty384 every weapon, right- and left-handed |
| 4. Arm IK | elbow_pick (above), no stretch, the pole eased, the roll kept, the twist unwrapped and rate-limited, the collar's lift and reach, the wrist's range told. Body tracking: none used (the port has none); the procedural solve with continuity is the whole of it. | hold193 (17 poses, the wrist's bend each), hold193s/t (heights), body (crouch, far, past reach), ik_checks in every run |
| 5. Fingers | joint-by-joint wraps on each weapon's own shape (0.1.10), the thumb wrap (0.1.12), the second hand's fingers (0.1.12), the trigger finger on the trigger, pulling with yours (0.1.11). | Every weapon's pictures, close and from the eyes |
| 6. Two hands | one weapon pose before either arm (build_frame); both hands' targets from it; the two-hand turn eased out between 8 and 6 cm (no snap); the pump hand moves with the pump; the second hand's spot per weapon (Two-hand grip spot) or anywhere (Hold weapons anywhere); its let-go eased. | pics383, adjust194w/ws(l), letgo, reload (the pump) |
| 7. Every weapon | The game's registry against our tables (C:/SH3Quest/notes/agent-pipeline-0.1.12.md, section 3): every weapon the game gives has a profile (the gold and silver pipes share the steel pipe's, the unlimited SMG the SMG's; ids 11 and 12 are never given). | pics383 and lefty384: all ten profiles, right- and left-handed; melee258 every melee kind |
| 8. Update order | Traced (below); D2, D5 and D7 fixed; D1, D3, D4, D6 and D8 kept by design. | Read-only audit |
| 9. Debug, calibration, replay | SH3_GRIP_DEBUG=1 (PC rig); the VR menu's Weapon in hand rows and Two-hand grip spot, saved per weapon (sh3quest_weapons.ini), defaults shipped fitted; SH3_PLACE on the rig; the log's worst wrist pose a minute and `tools/ik_check.py --replay` (rig script lines). | vr760 (debug view), adjust194* (rows) |
| 10. Test matrix | ik_checks in the game every frame (values, lengths, jumps, settled hand within 5 mm / 3 degrees, settled elbow) and tools/ik_check.py; the runs below cover one and two hands, every aim, full reach and past it, close to the face, crossing (hold193's close and across poses), melee swings, walking and running, crouching, recoil and reloads, the second grip on and off, weapon changes and holsters, tracking lost (reload: the left controller), recentring and a scene's switch to her eyes (check265), two heights, the mirror and shadows, first and third person (third204). | Rig only; nothing in a headset |
| 11. Nothing regressed | The release set on the release build: the VR menu, the door by hand, every weapon both hands, reloads, holsters, Weapon in hand, Two-hand grip spot, mirror, shadow, melee, scenes, footsteps. | Rig only |
| 12. Deliverables | This handoff and the notes (causes, references, architecture, profiles, results, before and after, limits); the APK. | APK checked piece by piece (apkcheck) |

## The update order (brief section 8) and its limits, by design

The per-frame order was traced read-only (C:/SH3Quest/notes/agent-pipeline-0.1.12.md, 22 rows): poses sampled first;
one weapon pose built from the main controller (turned toward the other) before either arm; both hands' targets from
that one pose; the game's animation, then the body IK, the arms and the fingers written over the game's bones before
skinning; both eyes in one multiview draw; the weapon drawn from its own frame, never moved by the drawn hand.
Fixed: D2 (stretch), D5 (the two-hand snap), D7 (stale comments). Left, by design, and said here so no one "fixes"
them blind:
- **D1:** the gun's pull back to her hand reads the arm's reach from the frame before (a one-frame loop; nothing hunts
  in the runs).
- **D3:** in a first-person cutscene the VR arms are on her (that is what first-person cutscenes are); the game's
  camera cutscenes keep her animation.
- **D4:** the reload's slide, knob and magazine read the previous frame's weapon frame (about 1 cm at a fast swing);
  the hand on a part uses this frame's.
- **D6:** the mirror and shadow passes may read the last frame's pose where they draw before her.
- **D8:** the fingers are solved before the arm (exact while the hand reaches its target; past reach the gun is held
  back to the hand).

## Checks run (C:/SH3Quest/vrN.log; pictures read whole and deleted)

CHECKS_RUN

## Known for now (also in the notes' "Known for now")

- The tipped-up wrist (from about 45 degrees up) and the gun held close: no elbow bends it less; the log says "past its
  range on any elbow". A real fix needs her hand allowed off the controller's angle there, or a forearm that rolls
  further: not tried.
- Pose capture is the log's worst wrist pose each minute as rig script lines (`tools/ik_check.py --replay`), not a
  recording of a whole movement; a player's motion between those poses is not replayed.
- The settled check needs her chest still too (her hand, eyes and pelvis within 1 mm and half a degree in her chest's
  axes for 20 frames), so it counts only where she stands still: the stomp runs and the release set's play, not
  hold193's poses (0 settled hand-frames there: her chest never holds that still under the rig's still hand). The
  jumps and lengths are checked on every frame.
- Nothing of 0.1.12 has been played in a headset.

## Next

- Players' reports on 0.1.12: read each log with `tools/ik_check.py` (the "VR check" lines) and `--replay` for the worst
  wrist poses; check the footsteps line by ear in their videos.
- The brief's items not covered (the table above): NEXT_ITEMS.

## State

STATE

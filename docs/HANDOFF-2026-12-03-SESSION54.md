# SH3 Quest VR: session 54 handoff (2026-12-03), 0.1.12 in progress, uncommitted

Read this first, then the session 53 handoff (docs/HANDOFF-2026-12-03-SESSION53.md, steps 5-9: what is left
after the handling work), then notes/owner-199-207-brief.md (the 12-section grip brief).

## The owner's messages this session

- 231: "pick up from where it left off. make no mistakes. proceed wit list"
- 232 (overrides session 53's plan): "0.1.11 should not be used as a baseline for weapon handling ... make it
  p e r f e c t." The bar is the brief's absolute targets: every wrist within its anatomical range (wrist_strain:
  palm 80, back 70, thumb 20, little finger 30; forearm twist 80), the palm on its grip within 5 mm and 3 degrees,
  nothing in the weapon or the other hand, fingers on the surface, the thumb wrapped round every gun's grip with
  both hands, the forearm off the eyes, unreachable poses named in the log. Never bring 0.1.11's code back. gripcmp
  against vr668/vr669 is only a regression check. No documented trade-offs. (memory:
  feedback-better-than-last-release.md)

## What was found

1. **Why the main hands' wrists bent past range** (vr1144, vr1102: 109 of 212 hands past range in pics383, all
   toward the little finger). The controller's grip pose takes her hand's along axis (wrist to middle knuckle) as
   its -Y, square to the fingers' tube (-Z). A real power grip holds the handle about 30 degrees off square, and the
   real hand points along the controller's aim ray (on the Quest 30 degrees above the grip's -Y). Hands whose place
   put them near the aim were in range; hands near -Y bent 60-87 degrees at every place round the elbow's circle.
   Turning the main hands on their grips toward the aim (vr1153, SH3_PLACE pitch: stun gun +30, shotgun +30, knife
   +15, beam saber +24) brought the shotgun from 180% to 90% and the stun gun from 170% to 73%; past range went from
   115 to 53 of 212.
2. **The other hands' wrists** (vr1153/vr1154): handgun 242-251%, flamethrower 297%, shotgun 128-163%, katana 112-163%,
   smg 124%, maul 95-110%. Their turns on the grip (kTurnTable) cannot reach range: the flamethrower's table allows
   only its fitted hold, and no fit or turn could turn a cupping hand about its own palm (the axis a wrist bends to
   the side on).
3. **The fit's wrist predictor** (ik_wrist_for_pose) read the hand against the forearm's line, not as the drawn wrist
   is read (wrist_of: against the rest hand on the forearm, twisted to the palm). It weighed the handgun's other hand
   61/16 where it was drawn 69/68. Fixed (build 368); vr1154 shows it matching the drawn wrist in nearly every picture.
   The rest hand is only 4 degrees off the forearm's line, so the gap came from the different split, not the offset.
4. **The free hand** (not on a weapon) is drawn on the grip's -Y too, and looks bent back in the pictures.

## Code this session (uncommitted, builds 367-369)

- sh3vr_body.cpp:
  - body_aim_swing and the fit's SH3_FIT_AIM term (rig only, off).
  - **SH3_FIT_STRAIN=1** (rig): the fit weighs the wrist as her arm will draw it (ik_wrist_for_pose) on either hand,
    each share past 0.6 by 4 and past 1 by 8 more (SH3_FIT_STRAIN_FREE/_W/_PAST). GripFit::strain, strain_fl/dv.
  - The picture log: "its wrist as weighed for its place", and the free hand's wrist too (role 0).
  - **The free hand drawn as the player's hand points** (build 369): at `s.shown = s.grip`, turned about the
    grip's X from -Y onto the aim's forward (within 75 degrees). SH3_TRUE_HAND=0 on the rig is the old way.
- sh3vr_ik.cpp: st.wrist_axl / wrist_axl_sign (the forearm's line in the rest hand's axes, logged once: 4.1
  degrees); ik_wrist_for_pose reads as wrist_of (SH3_WRIST_PRED_OLD=1 is the old way).
- sh3vr_combat.cpp:
  - **GripPlace::yaw**: the other hand's turn across its palm, applied first about the hold's palm (place_turn's
    `palm`), in both second_hand_pose paths (fist and cup).
  - SH3_PLACE takes an optional yaw: "t:p:x,y,z,pitch,roll[,yaw][@frame]".
  - SH3_FIT_YAWS=N (rig): the other hand's search adds N yaws 10 degrees apart in round 0, 3 yaws 5 apart in round 1;
    a best yaw on round 1's edge climbs again.
  - fit_log prints the yaw and the arm-solved wrist ("her wrist with her arm solved to it").
- tools/sim/fit2_383.txt and fit2_384.txt (rigtools/s54/make_fit2.awk, mirror.awk): pics383/lefty384 with the
  other hand on its second grip from 60 frames after each draw, for the other hand's fit (the two-hand window in
  pics383 is only about 200 frames).
- rigtools/s54: wristpct.awk (every wrist's % of its range; PAST), cmpwrist.sh BASE NEW, predcmp.awk (drawn
  against weighed), vkalong.awk, make_fit2.awk.

## Runs

- vr1153 (build 367): main hands turned toward the aim. vr1154 (build 368): the same, predictor checked.
- vr1155 (build 368): every main hand refitted with SH3_FIT_STRAIN (+SH3_FIT_THUMB on guns), right-handed.

## Open readings (vr1153/vr1154)

- Main hands in the two-hand sets: shotgun 108-151% (4 of 6), stun gun 104-162% (2 of 6), handgun 2eyes 152%.
  The stun gun's (vr1153 frames 9630-9675, SH3_WL_LOG): the one elbow place with the wrist in range needs a forearm
  twist of 134 (range 80), so the arm takes a place bending the wrist 45 to the side; later in the set every place
  bends it 69-82 to the side (the hand's pose against her shoulder changes as the game animates her). Revisit after
  the other hands' refit (a weapon held in both hands is kept where the other hand reaches: ik_arm_reach).
- vr1155's main fits: maul 124 -> 43%, pipe 73 -> 31%, katana 67 -> 47%, beam saber 61 -> 53% (taken); knife 97%
  and the handgun's thumb-clear place 107% (not taken: the handgun's is vr1146's, up onto the frame); the shotgun,
  submachine gun, stun gun and flamethrower found nothing better (why 9/5/3).
- The handgun's thumb is still inside its grip (vr1155's records: its root clears 6 units to the right, its other
  joints never): not solved yet.

## Owner 233: stop researching, use the good places already found (build 370)

"make the poses and handgrips/finger positions look good already ... i know a few already had positions ... proceed
with list" (memory feedback-converge-known-good.md). No more fits, fit terms or diagnostics on the grips unless a
picture shows a visible fault. Chosen by each place's DRAWN wrists (sumwrist on vr1145/vr1154/vr1155), not by the
fit's predictions:

| Hand | Place written (build 370) | From | Drawn |
|---|---|---|---|
| R shotgun main | {{4.4,1.3,2.5},14,-16} | vr1153: +30 toward the aim | 97% one-hand (was 180) |
| R stun gun main | {{19.5,-9.2,9.5},30,0} | vr1153: +30 | 73% (was 170) |
| R knife main | {{10.7,-3.7,3.7},23,-8} | vr1153: +15 | 87% |
| R maul main | {{6.2,-2.1,4.5},12,20} | vr1155 refit | 71-94%, other hand 80 (was 125/110) |
| R beam saber main | {{8.9,-2.9,-2.1},-12,64} | vr1155 refit | 68%, other 54, hands 6.7 mm apart |
| R pipe, katana, handgun, smg, flamethrower | unchanged | vr1154 | pipe 74 (vr1155's refit drew 100), katana 91 (vr1155's other hand 210) |
| L shotgun main | {{4.4,1.3,2.5},14,-16} | +30, as right | vr1145 before: 209% |
| L stun gun main | {{19.4,-9.4,6.0},30,0} | +30 | before 179% |
| L knife main | {{6.9,-2.1,-0.1},7,-4} | +15 | before 197% |
| L katana main | {{4.5,-1.1,-3.7},24,0} | +24 (the beam saber's turn) | before 161%: CHECK in vr1159 |
| L maul main | {{-2.8,0.5,4.5},4,8} | +12 | before 114% (3 of 8): CHECK in vr1159 |
| L beam saber main | {{10.1,-4.2,5.6},-4,44} | +24 | before 135% |
| L pipe, handgun, smg, flamethrower | unchanged | vr1145 | pipe 89, smg 103 (2 of 16, full trigger pull) |

The second hands keep their places (fit_second / fit_second_left unchanged); their wrists bend toward the little
finger (vr1155: handgun 251-269%, shotgun 128-163, smg 124, katana 202-210, flamethrower 296-297). The turn table's
turns across the palm are the only lever used; vr1156's yaw fit ended early and was not pursued (owner 233).

The handgun's right thumb: no wrap clear of the grip ("laid along the frame", its skin 14.8 mm in, its root in the
grip). From the gun's left it is hidden behind the grip, as in 0.1.11 (vr668) and as the game's own hand nearly is
(vr578 shows only its tip at the tang). Kept; the release notes must not claim a wrap on the right-handed handgun.

- Runs: checks1158.sh: vr1158 (right, pics383) and vr1159 (left, lefty384), both SH3_TURN_TABLE=1 on build 370;
  then `tools/turntable.py vr1158.log vr1159.log`, build 371, the release set.

## Next (before owner 233; superseded by the section above)

1. Read vr1155's "grip fit: ... (main, on its grip)" places and "her wrist with her arm solved to it" lines.
2. Build 369; run the other hands' fit right-handed on fit2_383 (SH3_GRIP_FIT=1 SH3_FIT_SECOND=1 SH3_FIT_STRAIN=1
   SH3_FIT_YAWS=7 SH3_FIT_NARROW=1 SH3_FIT_PLAY=1 SH3_FIT_SKIN=0.4 SH3_FIT_ARM=1, the main places by SH3_PLACE).
3. The same left-handed (lefty384 / fit2_384, set_ini left_handed 1).
4. Write the places into fit_main/fit_main_left/fit_second/fit_second_left (with yaw); build; check pics383 and
   lefty384 with wristpct (target: nothing past range but named unreachable poses) and every picture whole.
5. Then session 53's steps 5-9 (turn table sweeps, combined checks, release set, docs, release).

# Handoff: sessions 58-60 (2026-12-04 to 2026-12-05), SH3 Quest VR 0.1.12

Read this first, then docs/HANDOFF-2026-12-04-SESSION57.md ("Session 57b-57c": the anchors and the thumb chain), then
session 56's and 55's (their docs and release steps). Nothing is committed; the source is build 416's.

Session 58 (transcript 22a09c86, 14:11-16:12) worked the session 57 handoff's "Next, in order" from step 1 and wrote no
handoff of its own; session 59 (owner 248: "was working in another session. pick up where it left off. miss/forget
nothing") rebuilt its record from its transcript and its files. Its own notes: C:/SH3Quest/notes/session57b-anchors.md,
"Session 58 (builds 399-403)".

## The owner's messages

- Session 58's prompt (14:11): read the session 57 handoff's "Session 57b-57c", do its "Next, in order" from step 1;
  weapon handling is being rebuilt as one architecture (owners 240-247), never patch grips; publish 0.1.12 without
  asking once verified on the release build.
- 248 (session 59, 16:14): "was working in another session. pick up where it left off. miss/forget nothing". In
  notes/owner-messages-sessions1-7.txt (backup .bak-s59).

## Session 58: builds 399-406

- **399-400** (sh3vr_body.cpp thumb_grasp_of / GraspKeep): the whole thumb search (126 roots + 8 refining) as a hand
  takes the weapon, again once her fingers are still 3 frames, and after that only where the kept root no longer
  rests; every other change re-closes the kept root alone (`only_kept`). The "none clear" log prints "none". **The old
  weapon thumb search is gone** (thumb_resting, thumb_keep, thumb_grasp_off, SH3_THUMB_GRASP=0); thumb_rest /
  thumb_wrap stay for the fist fits (body_grip_fit, body_grip_report's fit_thumb).
- **Palm decision: hidden overlap.** Her model's palm is a rigid shell (skinned 90%+ to the hand bone) and cannot cup a
  grip; at the anchors its skin lies 0.4-12 mm in the grip, hidden inside it in every picture, while the knuckles,
  fingers and thumb are clear. Moving the hand out lifts the knuckles off and the index off the trigger (the rebuild
  rule: never move a hand off its anatomical spot to clear a clipping).
- **Anchors fitted** (rigtools/s58: makefit.sh, fitanchorsN.sh, fitread.sh; checks1507-1517.sh, 1524-1526; several
  places a run, each at a fresh draw, SH3_ANCHOR "p:x,y,z,turn,tilt@frame"):
  - SMG {47, 14.5, 2.5} turn 20 tilt 20 (vr1507): index on the trigger 0.16, M R L 0.78 0.46 0.50.
  - Flamethrower {56.8, 6.0, -0.4} turn -26 tilt 20 (vr1516 c7; no trigger faces in its model, so the index lies along
    the frame under the receiver). place_as_anchor_check (combat.cpp, rig only) reads a place as drawn as an anchor.
  - Shotgun: first {-258, 24, -13} turn 35 tilt -20 (vr1510 c7), but its wrist read 158-303% of its range (vr1518; 392:
    110-221%); the sweeps vr1524-1526 found the wrist in range only lower down the stock's wrist with the middle, ring
    and little fingers closing under the guard: **baked {-258, 30, -13} turn 40 tilt 15 (vr1526 c5: index 0.21, M R L
    0.80, thumb 0.1 mm off, knuckles 14 mm clear, palm 11.7 mm in hidden, wrist 98-102%)**. hand_depth's nearest-grip
    guard measures from either grip; trigger_why (body.cpp, rig only) logs why an index is off its trigger.
- **The search's cost:** 2.6-4.8 ms a whole search on the PC (8-15 ms on the Quest, two a draw). 402: slices (GraspPart);
  403: 7 roots a slice; **404: a time budget, kGraspSliceUs 250 us a frame for both hands** (the kept root's re-close
  counted in it); the second hands 0.57-1.04 ms a frame, a search 30-54 frames on the PC (vr1522).
- **405: the moved skin weighed.** A root's thumb skin past her palm (`moved`, `sink` over hand_skin thumb_v, the index's
  vertices skipped while the trigger finger is on the trigger) costs 0.5 a mm in the key; the katana, maul and pipe
  second hands' thenars no longer pushed in (vr1522).
- **406** (backups notes/*.bak-s58d: sh3vr_body.cpp, sh3vr_combat.cpp, sh3vr_internal.h):
  - The shotgun's anchor above.
  - The handgun's other hand goes with her fist from build 392's place to the anchor as one body, turned as well as
    moved (anchor_second_follow / anchor_second_point / anchor_second_turn; native_main_pose split out of
    main_hand_pose). Session 57's anchor_second_move only moved its point, and only in second_point, so its palm sat 9
    mm into the back of her fist (vr1522; 392: 0.4 mm).
  - The shotgun's pump slide keeps the room its turn on the grip swings her hand back by (body_palm_points, new in
    body.cpp/internal.h; on_fit/fit_known in place_weapon): vr1522's pump hand slid its whole 4.5 cm turned -20/25, its
    palm 5.3 mm into the receiver.
  - The thumb search's grid tried nearest the grasp pose's own root first (`order`), and a root found that weighs
    kGraspShowBetter (0.25) less than the one held is shown at once (vr1522: the held root re-closed for the whole
    search, the second hands' thumbs 1.1-6.2 mm in for 30-54 frames).
- Still open at 406 (from vr1522; not yet addressed): the katana main hand's blended skin -1.8 to -4.0 after its
  "again" search; the flamethrower main hand -5.3 blended (at its anchor), the maul main -3.7, the beam saber -1.3.
- Wrists at the eyes, vr1518 (405) against vr1426 (392): handgun 0 of 22 past (53%) vs 2 of 22 (152%); SMG 48% vs 98%;
  flamethrower 19% vs 26%; melee unchanged. Left-handed not yet summed.
- Rig readers (copied from session 58's scratchpad by session 59): rigtools/s58/graspsum.awk (each grasp search),
  trace.awk (`-v A=from -v B=to -v H=left|right`: each stand-in line), crops.py (one region of many pictures). Also
  rigtools/s57/takes.sh vrN.log, rigtools/s54/wristpct.awk | rigtools/s57/wristsum.awk (MH=R or L),
  rigtools/s58/fitread.sh N.
- checks1527.sh (pics383 vr1527, lefty384 vr1528, build 406) was written and not run when session 58 stopped.

## Session 59

- At the start (16:15): no sh3.exe, the inis at their defaults, build 406's exe (build_pc_406.log BUILD OK).
- checks1527.sh started 16:15 (nohup, checks1527.out).
- vr1527/vr1528 (406) read (notes/session57b-anchors.md, "Session 58 (builds 404-406) and session 59"): the
  "2left" pictures missing their weapons were the rig's swap a frame early (rig only); the melee hands' blended skin
  and the SMG main's middle finger hidden in every picture (the palm's hidden overlap); the shotgun's main wrist past
  only in its two-hand and left-side pull views (the arm's elbow, its hand 58 degrees from the controller in all);
  the left-handed knife, katana, beam saber, stun gun and SMG main wrists past their range (79 poses): build 392's
  "in range" there came from VRArmIK's turn held for the eyes by chance (session 55's own vr1159 read the knife 161%),
  and with her elbow at its least straining place the knife reads 159%.
- Build 407: kGraspRoots (each weapon's chosen thumb root baked per hand role, grasp and handedness; each search
  made replaces it), the hand taking a weapon begins there. Build 408: a kept root no longer clear where the hand now
  is (the pump hand settling 5-7 mm deeper) is not drawn where it was laid: the remembered root, the pose's own, else
  its straight thumb (vr1531: the pump hand 13.6 mm -> 6.1 blended); and a test, the arm's turns read anew at a new
  hold (vr1532: no change on the knife, the left maul 8 of 14 past): reverted. Build 409 = 408 without that test.
- checks1533.sh (build 409): the left-handed knife 7-43, stun gun 24-36, katana 8-38 and beam saber -24 to -6 turned
  toward the aim (SH3_PLACE ml:), vr1533/vr1534: the turn that brings each wrist within range with only her palm's
  hidden overlap in the weapon (knuckles, fingers, thumb and the other hand clear) gets baked in fit_main_left.
- Root cause of the left-handed wrists (vr1531-1542): the left arm's forearm-twist middle and elbow hinge were
  learned from the game's animation of her off arm, and her trunk keeps the game's right-handed stance, which nothing
  mirrors. **Build 410** twist_mid(h) and **411** hinge_dir(h) (sh3vr_ik.cpp, sk.arm_mirror from her rest pose): a
  left-handed player's arms take the other arm's middle and hinge, mirrored (the SMG's left wrist 21 of 22 past -> 0;
  the hinge mirrored measured no change, kept as consistent). **412** (sh3vr_combat.cpp, sh3vr_body.cpp): the left melee
  places are the right-handed ones mirrored and turned toward the aim (stun gun 24, knife 35, pipe 12, katana 0/48,
  maul 12/20, beam saber 4/64), fit_second_left's pipe, katana, maul and beam saber the right-handed places,
  kGraspRoots' left melee rows from vr1543-1545, and sh3vr_turns.inc swept again (vr1546/vr1547; the old
  table, vr1214/vr1215's, is C:/SH3Quest/notes/sh3vr_turns.inc.bak-s59).
- vr1548 (412, lefty384): left main wrists past only on the shotgun 6/22 (192-233%), the SMG's 1pull100 (104%) and the
  katana 14/14 (101-103%). The katana's roll (vr1587-1589: 40, 48, 56) moves it 101-104% and opens the index at 40;
  its turn is capped at 0 by the index (1: straight out, 2+: in the handle). Owner 233 (converge, stop grip research):
  kept, in Known for now. The SMG's 1pull100 reads 97% without the ease log and 104% with it (the shot's frame moves):
  "past its range on the least strained elbow" (weighed 35-37%), also in Known for now.
- **Build 413**: the left-handed beam saber's other hand eased onto the hilt with its thumb 12-18 mm in for 6 frames
  (vr1548 12479-12494): the take's test read only her palm with the thumb straight, and the fit's on-grip reading with
  her main hand blocked it. Now (body_drawn_hand_clear, body_easing_drawn_clear) the eased pose is read as drawn too,
  each reading against the same on the grip, and a hand read in the weapon while easing goes on at once the next
  frame. vr1590: at once "by her hand as drawn"; everything else as vr1548. The flamethrower let-go window (13279,
  both hands since vr1531: the rig's controller stays on the grip) is by design (Known for now says so).
- The release set on build 413: checks1549.sh A-D (1549-1585; A deletes the kept shapes and grips), checks1586.sh (the
  beam saber), read with rigtools/s56/readrelease1549.sh, takes.sh, setsum.sh, wristpct/wristsum, every picture.
  1549-1556 read and fine; **vr1557 (lefty384) failed the arm check**: frame 7987, her left elbow moved 10.1 mm and her
  forearm 2.3 degrees with the shotgun's main hand, eyes and pelvis still 27 frames (the wrist's limit going round
  from -102 to -99 degrees as the forearm's middle moved -0.9). Cause: build 410's twist_mid gives the left arm the
  right arm's middle, mirrored, and the right arm went on learning it while her right hand moved on the pump; session
  45's rule (an arm learns its middle and hinge only while its own hand moves) gated only an arm's own. The session
  ended in 1559 (its hints ini put back by session 59's next turn).
- **Build 414** (sh3vr_ik.cpp borrow_take, st.borrow_mid/borrow_hinge; backup notes/sh3vr_ik.cpp.bak-s59e): the other
  arm's middle and hinge a left-handed player's arm takes are taken on only on the frames its own would be learned,
  eased on a tenth a frame; right-handed arms unchanged. The release set renumbered for it (rigtools/s59_renum2.sh
  1591 414): **checks1591.sh A-D (1591-1627), checks1628.sh (the beam saber), rigtools/s56/readrelease1591.sh**; in the
  audit draft's R_ names 1549 -> 1591 (add 42), 1586 -> 1628.
- **The handgun's wrist in the players' poses** (found reading 414's batch A, stopped after vr1595): What's new's elbow
  table was build 392's; at the anchor (turned 20, tilted 20) hold193 reads the wrist ~19 degrees further toward the
  thumb (tipped up close 250%, the players' own complaint's pose; turned left/right 45 past range). The anchor's tilt
  and turn are being tried (notes/session57b-anchors.md, "the handgun's wrist in the players' poses"; checks1631.sh,
  rigtools/s59_anchortry.sh / s59_anchorread.sh, runs 1631-1638); the one that best keeps hold193 and pics383 within
  range, with the index on the trigger and the knuckles clear, gets baked (build 415), then the release set again
  (**done: tilt 15**, vr1636/vr1637: every pose but the tipped-up ones within range in both sets; owner 251, "please
  hurry ... finish this release. make no mistakes", came meanwhile)
  (renumber checks1591.sh with rigtools/s59_renum2.sh edited for 1591, plus checks1629.sh: hold193 on 0.1.11's elbow
  and the pipe's turn-flip).
- Docs drafted in session 59 (numbers marked {{R_PAST}}, {{L_PAST}}, {{PAST_DETAIL}} filled from the release set):
  release notes (the game's own hand's place, the thumb chain, the left holds, the take as drawn), whats_new.txt.
  Still to do: Known for now (the thumb now wraps on every weapon: drop the shotgun/flamethrower line once the
  pictures show it; the katana and SMG left numbers), BEAM_APART / BEAM_WRIST / CHECKS_0112, AUDIT rows 215-236 State
  (draft: session 59 scratchpad audit_states.txt) and a row 237 for owners 239-248, memory.

## Session 60 (2026-12-05, the compacted continuation of session 59)

- Build 415's release set (release415.sh, runs 1641-1680) read to vr1652: 1641-1651 sound, every picture whole (the
  handgun at tilt 15, the shotgun's and flamethrower's thumbs round their grips, the log's "wrapped round the grip" on
  every main thumb both ways, so the Known-for-now thumb line stays out; 1650's purple bar is the break-free bar; 1651's
  black last picture is the game's camera at the ladder's top, as in vr1389/vr1458).
- **vr1652 (walk389) failed the arm check**: frame 8585, her left arm's twist bone (40) turned 32 degrees in a frame, her
  free hand still and 10 cm past her reach in the game's pick-up bend. Build 392's vr1459 had the same; no release set
  since ran walk389. vr1681 (diag1681.sh: walk389 with SH3_ARM_LOG=1 SH3_ARM_LOG_FROM=8560) showed why: her straight
  arm's roll eased 14 degrees a frame back onto its hinge (solve_two's keep) while the twist drawn went on with its
  whole turn back, 20 a frame the same way round, 85% of it on the twist bone (14 + 17).
- **Build 416** (sh3vr_ik.cpp, the twist drawn; st.twist_p0_local/twist_p0_frame; backup of the source before it: none,
  the change is the one block marked "Session 60"): the step toward the hand's twist is also held so that the forearm's
  own roll that frame (twist_now's p0 against last frame's, on her chest) and the step's share stay within 20 degrees
  a frame on the twist bone (0.85) and the forearm bone (0.40); only ever held back, never turned away from the hand's
  twist. vr1682 (walk389 on 416): pass, the largest turn in a frame 20.
- The release set renumbered +42 for build 416 (rigtools/s60_renum.sh): **release416.sh = checks1683.sh A-D
  (1683-1719), checks1720.sh (the beam saber), checks1721.sh (hold193 on 0.1.11's elbow 1721, the pipe's turn-flip
  1722); rigtools/s56/readrelease1683.sh**. R_ names: old + 42 (scenes2d 1683, appsw 1684/1685, whole930 1686,
  hold193 1687, sg883 1688, sg883l 1689, pics383 1690, lefty384 1691, door 1692, ladder 1693, walk 1694, B 1695-1704,
  C 1705-1712, stomp 1713, glide 1714, third 1715, debug 1716, steps 1717, settle 1718, menu 1719).
- Docs filled from build 415's runs (to be confirmed on 416's): the second hand at the eyes (60 31 38 46 68 40 49 77;
  left 51 27 27 9 25 9 31 58), past-range counts 8 right (6 two-handed shotgun 150-200%, 2 one-handed turned left
  with the pull 109/126%) and 21 left (shotgun 6 192-233%, katana 14 101-103%, SMG 1 110%), the past-reach shotgun 52
  right / 57 left, a first draw 90-324 ms (a tenth to a third of a second; whats_new, HEADSET_CHECKLIST too), HG_OTHER
  (181-186% right, within left), MAUL_EYES 40, the SMG left line; AUDIT rows 215-237 State filled (vr numbers of
  416's set), row 237 names build 416; README's feature line (the thumb round the grip); the arms bullet names the
  20-degree limit (notes and whats_new). Still open: the wrist table (vr1687 against vr1721) and "3 to 8 degrees" in
  its text and Known for now, BEAM_APART / BEAM_WRIST (vr1720), the pipe's "0.1 mm" (vr1722), CHECKS_0112, APK_*.

## Session 61 (2026-12-05; owner: "pick up from where it left off ... proceed with list", then "this is all taking
## forever. just do what you see absolutely needed and speed this up however you can. proceed")

- Build 416's set was cut twice by sessions' ends (in vr1687 and vr1694; both half runs deleted, resumed with
  checks1683.sh's A2 / A3 cases, release416b.sh / release416c.sh). Read on 416: 1683-1694 sound (most pictures pixel-
  identical to 415's; the changed ones differ by the forearm's twist only, each whole; walk389 vr1694 passes, its
  largest turn 20); the sweeps' second hand at the eyes as the notes (60 31 38 46 68 40 49 77; left 51 27 27 9 25 9 31
  58); the shotgun past reach 52 right / 57 left; first draws 95-377 ms (the shotgun's 377: "a tenth to two fifths of a
  second" now in the notes, What's new and the checklist); the beam saber vr1720: hands 9.4 mm apart at the least, its
  main palm 1.5 mm in the hilt hidden in her fist, the other wrist 34-45 degrees, all within range; the wrist table
  redone from vr1687 against vr1721 (0.1.11's elbow on the same build): 0.1.12 within range in all but the five tipped
  up (turned left 45 at 100%), where 0.1.11's elbow was past tipped down and held close too, and up to 10 degrees less
  bent tipped up (notes, What's new, Known for now say so). L9-flamethrower-2closeleft's jagged orange shape at the
  right eye is her other forearm's near-eye fade (7-16 cm, dithered), unchanged since 413: not a fault.
- **vr1722 (the pipe's turn flip, not run since build 379) found a fault**: the thumb's sliced search (up to 73 frames)
  showed its best-so-far and its final choice as read on the hand of the frame each slice ran, so with the hand turning
  on its grip meanwhile the other thumb was drawn 8.9-21.9 mm in the pipe in every set's 2eyes/2down pictures (the log
  printing the search's stale 0.1 mm). **Build 417** (sh3vr_body.cpp thumb_grasp_of, "Session 61"): a found root is
  shown only re-closed onto the hand as it is that frame (now_of); a finished search whose choice is no longer clear
  there searches again from it. vr1762 (417): every picture's thumbs clear (0 below -0.5 mm), the let-go 5.1 mm for 2
  frames (was 16.7), no eases in. Notes' pipe sentence rewritten to that.
- The finger close ("closed joint by joint ... solved in" up to 44 ms on the PC, one finger a frame at a take) is session
  52's known cost, the same on 415: left as is.
- Build 417's set: release417.sh = checks1761.sh (1761 hold193 on 0.1.11's elbow, 1762 the pipe's flip) first, then
  checks1723.sh A-D (1723-1759), checks1760.sh (the beam saber); rigtools/s56/readrelease1723.sh; the AUDIT's vr numbers
  shifted +40 to it and row 237 names build 417. Build 416's partial B runs 1695-1697 superseded (not read).

## Session 62 (2026-12-05; owner: "i dont have a fucking hour and a half. only do whats Needed. proceed")

- release417.sh was cut at vr1733 (the ladder) by session 61's end (nohup did not survive it); the half run deleted,
  the tips ini put back. checks1723.sh A4 (1733, 1734), checks1760.sh (1760) on build 417, then at the owner's word
  only the B-D runs the 417 change (how the thumb's found grip is shown) reaches: checks1723.sh E = 1747 (let-go),
  1735 (reload). Batches B-D's other runs (1736-1746, 1748-1759) never ran on 417, nor on 416 or 415 (their logs do
  not exist); the AUDIT rows that cited them now say "not rerun on 417" (backup notes/AUDIT-2026-11-25.md.bak-s62),
  and the notes' "How 0.1.12 was checked" says which checks ran on the release build.
- Read on 417: 1732 (door; the next area differs from 416's by her place, timing), 1733 (ladder: climbed, hint shown,
  off after 450 frames), 1734 (walk, = 416's), 1760 (beam saber: its 656 pictures = 416's vr1720 but for 4 stun gun
  ones by a hair, so BEAM_* stand), 1735 (reload = 416's vr1695), 1747 (let-go: every take and let-go natural, no skin
  in a weapon, takes.sh clean). Main-wrist past counts on 417 (wristsum): right SMG once 105% (new), left SMG 104%
  (was 110%); What's new and the notes say so.
- ik_check over 417's 17 runs (scratchpad checksall.sh): 15 pass, vr1723 draws no arms, vr1747 FAILs 7 frames
  (7331-7337): her left arm straight past her reach as the let-go script moves the hand 35 cm onto the shotgun's pump,
  its forearm 15.9 cm from the eyes where the best elbow round its circle gives 16.2 (the check counts a pose apart
  only under 16.0). Not seen in any picture; written in CHECKS_0112's text as it is. A later fix: count a straight arm
  within 1 cm of its best as forced at any best under 17 cm, or let the pick run past reach.
- CHECKS_0112 filled (16 runs drawing her arms, 33,500 frames, lengths 0.03%, turn 22, hand 0.0/0.0, elbow 0.9 mm).
- **0.1.12 published.** build_quest.py --release (build 417's source): SH3QuestVR-0.1.12.apk 9,842,102 bytes, SHA-256
  340b9b9885b691c766e8cf2634517822aa84bdd778f843033725150a7749a1ec, the release certificate 38811d96...; apkcheck
  against 0.1.11's: ALL CHECKS PASS (changed only the manifest's version, the three assets, classes.dex, libmain.so).
  Release commit 557c38d (the Codex credit in its body), annotated tag v0.1.12, main and the tag pushed, gh release
  "Silent Hill 3 Quest VR 0.1.12" (releases/latest; its asset digest and a fresh download match), the APK copied to
  C:/SH3Quest/SH3QuestVR-0.1.12.apk.
- Owner after 0.1.12: issues 1-3 left open, no reply ("Leave them open"). "fix whatever was leftover": build 418
  (sh3vr_ik.cpp: an arm all but straight, its elbow's circle under 2 cm round, within 1 cm of its best counted apart;
  vr1763 let-go passes, the 7 frames counted apart).
- Owner: "take hold where you want it" the default for two hands, "more natural and accurate for each gun", "regress
  nothing", "one hand pistol grip is great": Hold weapons anywhere (grip_anywhere) on to start, defaults 7 (sh3vr.cpp
  kDefaultsVersion, Options.DEFAULTS_VERSION and Config.newDefaults: turned on once; the launcher's space_warp reset
  now only for version < 5). update_two_hand (sh3vr_combat.cpp): within 12 cm of the two-hand grip, that grip (419's
  vr1764: hands 6-12 cm off took nothing); farther, only a part 3.5 cm round at most (vr1767: flat under the
  flamethrower), never within 8 cm of the main hand's grip, and only where surface_hold_at fits (cached; vr1767's SMG
  held air). tools/sim/anywhere419.txt: every weapon at 16 cm ahead, 14 behind, 8 ahead; vr1770 (421) clean.
- Owner 258 ("as quick as can be ... 50 minutes? fuck no"): on build 421 only the runs the change reaches: 1770-1779
  (anywhere, holsters, Weapon in hand rows) and checks1798.sh J 1798-1800 (melee, let-go, reload: = 0.1.12's
  vr1747/vr1735 within 1.3%); pics383/lefty384 on 420 (vr1768/1769) = 417's; batches C-D stand from 0.1.12. All 13
  pass ik_check (18,000 frames). melee258 never gives the stun gun (its stun gun pictures show the maul): the script.
- **0.1.13 published.** SH3QuestVR-0.1.13.apk 9,842,830 bytes, SHA-256
  eaea15984d7de5de2be02d55b4fc71bbe60ad8695fe9cbbdaa804e7e7ea838a4, the same certificate; apkcheck against 0.1.12's
  ALL CHECKS PASS. Release commit f8499ea, tag v0.1.13, gh release (asset digest and a fresh download match), the APK
  copied to C:/SH3Quest.

## Session 63 (2026-12-05; owner 259 with a 0.1.13 headset video and logs: grips "a bit floaty", "Fix the fucking
## thumb ... I should be able to do like a thumbs up normally", "the elbow can still kind of twitch and snap", "Make
## this a quick fucking fix ... Regress nothing")

- Build 422 (AUDIT row 239): sh3vr_body.cpp body_fingers, the free thumb (role 0, no part, not holding, not stopped by
  the world or a weapon, no reload pose) laid by kGraspPose[kGraspWrap] times k = on x (0.45 + 0.55 x closed), on from
  the thumb's curl, closed from the middle finger's, instead of thumb_pose_of_curl's sideways abd sweep (Ratchet's
  thumb_lay idea); sh3vr_combat.cpp two_w eased at 60 a second on / 40 off (were 22 / 14: the headset log's 25-frame
  take, the "floaty" grip); sh3vr_ik.cpp vrarmik_elbow's eta unwrapped across +-180 per side (a 110 degree jump in
  the elbow's turn), arm_to's pole eased at 30 a second when VRArmIK is used and capped at 8 degrees a frame at 72
  (was not eased, 15).
- tools/sim/thumbs0114.txt (both free hands, three sides, thumb on/off, open/half/fist, thumbs up): vr1801 (421)
  against vr1802 (422): the thumb along the palm when open, over the fingers in a fist, the thumbs-up unchanged.
- checks1803.sh M on 422: vr1803 pics383, vr1804 lefty384, vr1805 let-go, vr1806 reload; ik_check passes (turn at
  most 17 degrees a frame, elbow 0.7 mm); vr1805's 7 straight-arm frames at the eyes are the same as 0.1.13's vr1799.
  Pictures within 1% of vr1768/vr1769 but for the muzzle flashes and the "2left" shots: on 422 the next weapon's swap
  (SH3_EQUIP_EVERY, game frames) lands before the script's 2left shot (script frames), so the hand is empty; vr1769
  had the swap one log line after the shot. Rig timing; a later fix is to move the 2left shots 40 frames earlier.
- **0.1.14 published.** SH3QuestVR-0.1.14.apk 9,843,630 bytes, SHA-256
  10736fcf570a46c2c452119f4387910ad9cfc083d15108393959fca9abc9f289, the same certificate; apkcheck against 0.1.13's
  ALL CHECKS PASS. Release commit a64fa8a, tag v0.1.14, gh release (releases/latest; asset digest and a fresh download
  match), the APK copied to C:/SH3Quest.

## Session 64 (2026-12-05; owner 260 with a 0.1.14 video and logs: "By floaty, I meant ... my grip isn't actually
## touching the gun ... It shouldn't just grip the air", "the elbow ... should kind of be like lower"; owner 261: "I
## just want, by default, the option to just grab the gun anywhere ... not any other extra toggle is on unnecessarily")

- The headset's sh3vr.ini had grip_spot = 1 (Two-hand grip spot on Adjust): every take saved the handgun's spot 4-9 cm
  off its natural grip, and resolve_moved_hold drew the natural pose there, on the air.
- Build 423 (AUDIT row 240): sh3vr_combat.cpp moved_air_cm / moved_in_air / second_offset_raw (a moved spot with no
  part to wrap: the natural grip), adjust_fits (Hold weapons anywhere's rules for Adjust), Adjust once (saves only on a
  part, else the natural grip, then grip_spot 0); sh3vr.cpp kDefaultsVersion 8 + Options.java DEFAULTS_VERSION 8 +
  Config.java version < 8: grip_spot = 3 once (update_two_hand clears every weapon's spot, then As saved); the VR
  menu's choice renamed "Adjust once: take hold where you want it". Its elbow lowering ran before the wrist's limit,
  which took the same place back (vr1807 = vr1770 by eye: the handgun's left forearm still level from far out).
- Build 424: the elbow lowering moved after the wrist's limit (arm_to, before st.wl_tier): the off arm on the second
  grip turned 60% toward down + 0.35 out round the shoulder-hand line, less (45, 30, 15%) where the forearm would come
  within 18 cm of the eyes or the elbow within 13 cm of her trunk. ik_check's wrist past its range rose (vr1814 1997
  hand-frames against vr1803's 1433, vr1815 2482 against vr1804's 1377; "identified, not failed": on these holds the
  wrist was past its range at every place round the circle already); every picture checked whole looked natural.
- Runs on 424: vr1812 (handgun holds, against 423's vr1808), vr1813 (anywhere419 against vr1770), vr1814/vr1815
  (pics383/lefty384 against vr1803/vr1804), vr1816 (let-go against vr1805, its 7 straight-arm frames as before), vr1817
  (adjust0115b: Adjust once, 16 cm ahead in the air nothing taken), vr1818 (adjust0115 with the headset's saved spot
  2.7 5.1 -5.0: natural grip, Adjust's take saved as natural, back to As saved). All pass ik_check. Build 423's batch
  was stopped at vr1809 (deleted); checks1807.sh, checks1812.sh, checks1817.sh, checks1818.sh in C:/SH3Quest.
- **0.1.15 published.** SH3QuestVR-0.1.15.apk 9,847,062 bytes, SHA-256
  f1f514897acec5539a9ee8a1a3edc6f2b17e2b64a4d4e65267d19e6223e401c6, the same certificate; apkcheck against 0.1.14's
  ALL CHECKS PASS. Release commit 061b6ba, tag v0.1.15, gh release (releases/latest; asset digest and a fresh download
  match), the APK copied to C:/SH3Quest.

## Session 65 (2026-12-05/06; owner 262 with a 0.1.15 video and logs: the second hand "needs to be on the fucking gun.
## Every single finger curling around the gun properly", "give me an image of the pistol" before the APK; owners 263-266:
## the pictures looked bad, "the game already comes with direct built-in poses", "make sure elbows look proper and dont
## bend stupidly with tw hnd gripz", "why tf are the elbows so close together in that pistol image", "theres gotta be
## other vr games with examples fr arm/elbow positions fr tw handin vr"; "holy shit hurry up ... just make sure it works")

- Build 429 (AUDIT row 241): the handgun's other hand has its own pose (sh3vr_combat.cpp second_anchors: palm on the
  grip's free side, index knuckle 64 -5 9, turn 0, tilt 5; support_curls 0.65 0.68 0.71 0.74, nothing closing them by
  contact; sh3vr_body.cpp support_thumb -10 -10 0, 5 0, 5: along the frame), mirrored for a left-handed player. Sweeps
  vr1830-vr1842 chose it (palm 4 mm in the grip at most, thumb 0.5 mm off the frame).
- Build 430 (row 242): Hold weapons anywhere's part hold only where her palm comes within 1.5 cm of the part
  (surface_hold_at); the owner's take behind the slide (6 cm off the gun) now takes nothing, the hand open (vr1847,
  vr1888 slide65b).
- Builds 431-450 (row 242, sh3vr_ik.cpp), the two-handed elbows, a shooter's stance (power isosceles: support elbow
  down, shooting elbow out):
  - the other arm's elbow hangs 39 degrees from straight down toward the outside (kTwoHangOut 0.8) round the
    shoulder-hand line after the wrist's limit, with its hand's take; farther out only for the eyes/trunk;
  - the main arm is weighed by the wrist's limit from that hang's place measured round from straight down
    (two_abs_last, two_ref_start, eased over about a quarter of a second), so VRArmIK's flips never move it; on a
    two-handed hold its within-range strain weighs a twentieth, so it goes out until the wrist nears its edge (the
    handgun 36 degrees in, was 54); past range the swing from that place weighs whole for 0.4 s, a tenth from 0.9 s
    (two_hold_t);
  - on a two-handed hold (two_keep) it goes on from last frame's place: downhill in 3-degree steps (30 a frame at
    most), a jump to a within-range place within 30 degrees, and past range over 0.4 s a 3-degree-a-frame glide to a
    within-range or 0.15-lighter place (two_past_t).
  - Dropped builds and why: AUDIT row 242.
- Rig tools (C:/SH3Quest/rigtools/s65): motion65.sh/motion65.txt (handgun and shotgun swung in both hands), whole65b
  and whole65bl (two-hand holds from outside before the rig's weapon switch), slide65b, elbowsum.awk (`-v lim=118`:
  hands-still drift), elbowjump.awk (per-frame elbow moves). The whole views hide her upper arms: judge the elbow by the
  forearm's line and the logs' "VRArmIK's elbow: N deg round from straight down toward the outside" (the final place).
  The 22 cm right-elbow move at the shotgun's take in motion65 is the rig pulling the gun back 20 cm (the left
  controller past reach), not the elbow code.
- Known for now (release notes): the other wrist past its range on every two-handed hold (right-handed better than
  0.1.15 on six of eight; the pipe and the maul a few % worse); the shotgun's main wrist past, as in 0.1.15. The main
  elbow on the two-handed melee weapons and the flamethrower sits out near level at her side where its wrist stays
  within range, as in 0.1.15.
- 0.1.16 published 2026-12-06: main 56af964, tag v0.1.16, SH3QuestVR-0.1.16.apk 9,854,334 bytes, SHA-256
  ecb32c887d2e5372cd7b837c0c60fceae73b9be15ac052ffcb073b1a80f677a9 (GitHub's digest and a fresh download matching, the
  release key's certificate 38811d96...); copied to C:/SH3Quest/SH3QuestVR-0.1.16.apk. Release set (baseline): vr1966-vr1971
  on build 450 (checks1966.sh). The pistol picture sent: C:/SH3Quest/pictures-0116/handgun-two-hand-0.1.16.png.

## Session 66 (2026-12-06; owner 267 with a 0.1.16 log: "Finally, I think we nailed it. Don't regress anything ...
## the ... chest lamp ... radius ... too big. Make it fairly smaller ... add an area to expand its radius"; "make it so
## the ... native game pointer or cursor is invisible, but our VR pointer stays"; "make ... this most recent release
## ... the base going forward for any other ports"; "Don't take your sweet fucking time")

- Build 451 (AUDIT row 243): the chest flashlight taken within 7 cm (was 13), option "Chest flashlight radius"
  (chest_light_radius_cm, 4-20 cm, game table and Options.java); the take logs the hand's distance. The game's mouse
  cursor (sub_004DD300, a new sh3.c wrapper: regen --recomp-only, its recomp_lookup_manual case, build_quest.py's
  list) not drawn while VR's pointer is on a screen; the click zones still answer (vr1972).
- docs/PORTING-BASE.md + tag `port-base` (= v0.1.17): THE base for the other Silent Hill ports (SH2 on sh2-nx, SH4
  on sh4-nx). The owner approved 0.1.16's grips and elbows on the headset: keep them as they are.
- Checks on 451: vr1972 inventory_click, vr1973 flashlight, vr1974 pics383 (against vr1966: same past-range count,
  one-handed wrists swinging between the same two settled places as before). The rig's eye pictures in the inventory
  are black (the game draws no 3D there); the panel picture shows the screen.
- 0.1.17 published 2026-12-06: main fa26bc9, tags v0.1.17 and port-base, SH3QuestVR-0.1.17.apk 9,856,106 bytes, SHA-256
  7e1d1f310f2db7f859747492523c67d4f94c4c1f1f87bce83eb94bc43b6168cb (GitHub's digest and a fresh download matching, the
  release key's certificate 38811d96...); copied to C:/SH3Quest/SH3QuestVR-0.1.17.apk. Baseline pictures: vr1966-vr1971
  (0.1.16's set) and vr1972-vr1974 (451).

## Session 67 (2026-12-06; owner 268: GitHub issue 4, "fix/do verything here. make sure pcvr release is good. make no
## mistakes. proceed with list. make any adjustments the new defaults as you see fit"; owner 269: "instead of magazine
## everywhere on by default, make it so you can grab from waist and shoulder for magz. left/right shoulder accordingly.
## this will be the default with grab anywhere a toggle still if wanted")

- Issue 4 (a player's stream on 0.1.17): doors and items stop working, mostly in fights; a new magazine hard to grab;
  melee with anything but the knife "really sucks" (the pipe useless; hits should come where the weapon touches); the
  guide dot not on the gun; a PC version. Builds 452-455 (AUDIT row 244):
  - sh3vr_combat.cpp: the weapon hand uses doors and items as the free hand does (hand_reach_point,
    update_grabbing, update_door_hold); a use the game does not take at once is asked again for up to 2 s
    (hand_action.retry_until), ended by the main trigger past 0.6, a swing's attack or aim window, an event or a
    gesture; a grab cancels the attack and aim windows, so a swing's pending attack never turns a use into an attack.
  - Magazines: kAmmoShoulder, an ammo pocket over the off hand's own shoulder (-0.16 x mirrored, 0.10 of her height
    down, 0.06 m back; the ammo pouch's radius), off hand only; "Magazines over your shoulder" (mag_shoulder) on;
    "Grab magazines anywhere" (mag_anywhere) off (owner 269); the reload hint names the belt and the shoulder
    (sh3vr_reload.cpp). xr_sim.cpp: lh_at_holster 6 is the shoulder pocket.
  - Heavy weapons (pipe, katana, maul, beam saber): contact only while "Heavy weapon swing animation" is off (its
    default): no game swing; the hit where the weapon touches, with the weapon's own attack id (load_learned kKnown,
    every melee weapon's id known from the start, the stomp never learned); a whoosh per swing (kSoundSwing).
  - The guide dot drawn on this frame's barrel line at the probe's distance (sh3vr_body.cpp guide_t, guide_hit).
  - The PC VR release: host_win_pc.c (the game folder picker remembered in sh3vr_game_folder.txt, sh3.log in the
    game folder, message boxes for VR failing and crashes), rt_core.c, launcher.c, CMakeLists.txt; xr_openxr.cpp on
    Windows: find_system asks again for 15 s on XR_ERROR_FORM_FACTOR_UNAVAILABLE and says the plain reason with the
    runtime's name; tools/package_pc.py (the zip), tools/pcvr_null.ps1 (SteamVR's null driver, the runtime given to
    the process only, steamvr.vrsettings put back), docs/README-PC.txt.
- Checks: vr1975-vr1977 (453), vr1978-vr1980 (454), then the release build 455: vr1985 fight454 (the pipe at
  contact, the dog dead), vr1986 door452 (the gun hand's door after a shot: 11 asks, then used), vr1987 mag454 (the
  shoulder, nothing out at the side, the belt), vr1988 inventory_click and vr1989 flashlight (as vr1972/vr1973),
  vr1990 pics383 (against vr1974: ik_check passes, picsum.awk the same 80 past range, wrists within 1 point). The
  checks script: C:/SH3Quest/checks1985.sh. Runs 1991 on are free. Pictures: vr1985-vr1990's were deleted after
  reading (their logs kept); 0.1.17's vr1966-vr1974 stay the baseline (vr1990 matched vr1974 within 1 point).
- PC VR: SteamVR's null driver (C:/SH3Quest/pcvr/n1-n4: the session, both eyes, the opening movie, the title, 3D play,
  frame times), VDXR with no headset (pcvr/vd1: the box, flat), the release zip's own exe (pcvr/zip0118play2,
  -Keys "210:Return,...,226:Return" for the title after the 192 s movie: a new game, first person; about 80 frames a
  second in the first scene at 90 Hz, the same at 80% and 100%: the frame's own work, in the notes' Known for now).
  VDXR lists XR_KHR_opengl_enable. Not played on a real PC headset; NVIDIA only (AMD's recent drivers list GL_OVR_multiview2).
- 0.1.18 published 2026-12-06: main 6feb515, tag v0.1.18; SH3QuestVR-0.1.18.apk 9,858,390 bytes, SHA-256
  9ec39e5d8aeaf414d63f717ac1450f428107ef2731d35a71966ac342eb2ca40a (versionCode 19, the release key 38811d96...);
  SH3QuestVR-0.1.18-PC.zip 46,274,347 bytes, SHA-256 f04c2248de1d5c008922a954cf38e9d376fa748b77710ee2cdc86a06a6aab7e6;
  GitHub's digests and a fresh download matching, v0.1.18 the latest release; both copied to C:/SH3Quest. The pistol
  picture (vr1990) sent to the owner before packaging. Issue 4: no reply posted (ask the owner first).

## Next, in order

(Session 58's steps 1-2 done in session 59, builds 407-413; step 3's docs drafted.)
Session 62: 0.1.12 and 0.1.13 published (above); issues 1-3 left open (owner).
Session 63: 0.1.14 published (above). Session 64: 0.1.15 published (above). Session 65: 0.1.16 published (above).
Session 66: 0.1.17 published (above), the base for the other ports (docs/PORTING-BASE.md).
Session 67: 0.1.18 published (above), issue 4 and the PC VR release. Next: the owner's word on replying to issue 4;
players' reports on 0.1.18 (doors with the gun hand after a fight, the shoulder magazines, the heavy weapons at
contact, the guide dot; PC VR on a real headset, AMD cards, its frame rate in play), then on 0.1.17 (the flashlight's radius, the hidden cursor) and 0.1.16 (the support hand's pistol grip; the elbows' stance), then on 0.1.15 (the
other hand on the gun, never the air; the other elbow lower; Two-hand grip spot reading As saved after updating).

1. Read the release set on build 416 whole (release416.sh: checks1683.sh A-D 1683-1719, checks1720.sh, checks1721.sh
   1721-1722; above); a fault found: fix, one build, the runs it reaches.
2. Fill the docs' numbers and finish the docs listed above. Session 59 found What's new's numbers partly from builds
   before the Quest's controller angle and the anchors; every one is redone from the release build's runs:
   - the handgun wrist table (hold193): vr1595 against vr1629 (checks1629.sh: hold193 on SH3_IK_OFF=0:65536, 0.1.11's
     elbow on the same build), `gawk -f rigtools/s51/wristtable.awk`; build 413's vr1553 read level 19 (70%), turned
     left 45 33 (132%), right 45 63 (103%), where the table says 9 (19%), 38 (51%), 35 (50%), and its text after it;
   - "Raised to your eyes ... its wrist now bends 81 degrees on the handgun ...": `rigtools/s51/support2eyes.awk` on
     vr1598/vr1599 (413: right 58 31 38 38 46 68 40 49 77, left 50 27 27 26 9 25 9 31 58; 0.1.11's figures stay);
     "Where it bends more than on 0.1.11" then only the maul right-handed (40 against 33);
   - the shotgun past her reach "now it bends 57 to 84": wristpct on vr1596/vr1597 (413: 52 right, 57 left);
   - the pipe's thumb through a turn ("now 0.1 mm at the most"): vr1630 (SH3_TURN_FLIP, checks1629.sh);
   - the thumb "wraps round the grip of every weapon ... (on the shotgun and the submachine gun on her fingers ...)":
     the pictures of vr1598/vr1599 whole;
   - a first draw's hold-back ("a tenth to a quarter of a second"): batch A's first game;
   - BEAM_APART / BEAM_WRIST (vr1628), R_PAST / L_PAST / PAST_DETAIL (vr1598/vr1599), CHECKS_0112, Known for now.
3. Release (session 55's step 3: build_quest.py --release, apkcheck against 0.1.11's APK, APK_* filled, the release
   commit with the Codex credit, tag v0.1.12, push, gh release create, digest check, the APK copied to C:/SH3Quest,
   the handoff commit), then ask the owner about issues 1-3.

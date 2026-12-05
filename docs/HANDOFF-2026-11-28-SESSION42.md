# Handoff, 2026-11-28, session 42: 0.1.12 in progress (grips, thumb, elbow, the game's own two-hand stances)

0.1.11 is the latest release (main d403b0f, tag v0.1.11; docs/HANDOFF-2026-11-28-SESSION41.md). This session started
0.1.12 from the owner's messages 199-206. **Nothing is committed and nothing is published.** Build 331 (PC) holds every
code change. Two comments changed after it, in sh3vr_combat.cpp and sh3vr_ik.cpp; they are comments only. There is no
Quest build. The owner's words, with what was found for each, are in C:/SH3Quest/notes/owner-messages-sessions1-7.txt
(199-206).

## The owner's messages this session

- **199:** "THE GRIPS STILL DONT LOOKS NATURAL AND GOOD", with a pasted 12-section brief, "Silent Hill 3 Quest VR -
  Comprehensive Weapon Grip and Full-Body IK Overhaul". The brief asks:
  - study the references and find the root causes;
  - one weapon-local grip profile per weapon;
  - anatomical arm IK: dynamic elbows, twist spread, no excessive wrist bend;
  - fingers on the real handle, no clipping, thumb opposition;
  - two-handed holds solved once;
  - a fixed update order;
  - a grip debug view, calibration, pose capture and replay;
  - a test matrix for every weapon, settling under 5 mm and 3 degrees, with nothing regressed;
  - an installable APK, and an honest account of what was tested where.

  It ended "proceed with list. make NO mistakes".
- **200:** the 0.1.11 headset video and log again. Checked: they are 0.1.11's.
- **201:** report_1795912668896.txt, dev.sh3quest.vr-20261128-193711-0.mp4 and run_2026-11-28_19-37-44.txt (Quest 3,
  0.1.11), all in D:/Downloads.
- **202:** "fix that stupid fucking thumb and make the elbows work ... thumb should wrap around the pistol, you know, like
  every other fuckjing vr game ever ... forget nothing. make no mistakes."
- **203:** "refine ALL guns with this in mind. melee weapons should already be fine, but feel free to check those".
- **204:** "make them match the normal silent hill 3 two hand grips as much as possible, but SOMEHOW, you decided to make
  the fucking flamethrower be held like a pistol ... does heather hold the fucking flamekthrower like a pistol in silent
  hill 3?" Then: "should be the same for ALL the fuckin weapons really. theres a perfect base for how her grips should
  be in the games already for ALL weapons".
- **205:** "you can use google or playthroughs and just find them there without needing to do all this extra shit right.
  be thoroguh, be smartt, dont be so fuckin extra."
- **206:** "wrap up and do handoff. make sure the handoff misses nothing."

## Root causes found (for the 0.1.12 notes)

1. **The back of her hand stretched into a sheet (videos 199/201): the wrist bend.**
   - vr700 ran build 329 (0.1.11) with hold193's handgun poses, SH3_ARM_LOG=5, at tilt 50. Her wrist bent:
     - 12 degrees level;
     - 40 with the muzzle up 45, and 71 at up 80;
     - 54 tipped down 40;
     - 48 held close, and 44 rolled left 90;
     - 25-35 in the close poses.
   - The elbow came from a fixed hint: `toward = rotate(pose.orientation, {0, 0.8619, 0.5070})`, with down and out mixed
     in, the eyes' push and a swing of up to 60 degrees for the twist. Nothing weighed the wrist's bend.
   - Her wrist's skin is blended between the hand and forearm bones ("her wrist on her forearm too", 12 vertices).
     Linear blend skinning pulls it into that sheet.
2. **The thumb lay along the frame instead of round the grip (202).** thumb_rest picks one curl (-0.4 to 1) and a
   root swing (±45, preferring 0.65). Every curled try met the frame. The thumb model's limits at curl 1 are 25, 40
   and 35 degrees, short of a real thumb's wrap.
3. **The rig's controllers were 10 degrees off the headset.**
   - Every headset log says "the aim 60 degrees from the grip" (Quest 3). godot-xr-tools uses -60 for the Touch
     controllers. The rig used QUEST_SIM_GRIP_TILT=50, so every rig fit and picture was 10 degrees off.
   - Guns build their frame from the aim pose (build_frame). Melee weapons and the stun gun build it from the grip.
4. **The other hand flat, its fingers straight, under the handgun (video 201).** The log reads the ring and little
   fingers "16.0 15.5 0.1 mm off", never closing. The wrap meets only the weapon's own shape; the main hand is not a
   surface for it. **Not fixed yet** (Next, step 4).
5. **The flamethrower "held like a pistol" (204).**
   - 0.1.11's notes (docs/RELEASE-NOTES-0.1.11.md lines 19 and 60) call it that. Its other hand was under the
     nozzle's end (second_at x 155).
   - The game fires it from the hip in both hands: her left hand under the body just ahead of the tank. See the PC
     playthrough "Silent Hill 3- Secret Weapons" at 0:14-0:18, and vr705.
   - The game's own left fist reads 112.5 32.4 -20.9; ours was 147.6 with the fit, 8.8 cm off.
   - The game's own left hands were never used for guns (capture_native's limit -1 on a gun's left hand, session 14),
     and nothing compared our places with them.
6. **The shotgun's pump hand was 5.7 cm ahead of the game's (204).**
   - The game holds the pump by its rear half: her left fist at -111.6 11.8 2.9 with the pump forward, -147.4 racked.
   - Ours was at the pump's middle (x -72).
7. **The forearm fills the view when brought across the face (video 201).** The arms fade 7-16 cm from the eyes; the
   hands never fade. **Not looked into yet** (Next, step 6).

## References studied (clones in C:/SH3Quest/refs, 3.4 GB on C:; keep them, list them to the owner before removing)

| Reference | License | What was learned |
|---|---|---|
| VRArmIK | MIT, © 2018 Mathias Parger | The elbow's swivel reacts to the wrist's flexion (deadzone 54 degrees). The closest any reference comes to limiting the wrist. |
| SH2_UEVR, SHF_UEVR | MIT (jbusfield, letmein) | The twist bones take a share of the wrist's swing, the only skin-stretch technique found. Wrist affects elbow at 0.35, at most 75 degrees. SHF has per-weapon finger poses. |
| FRIK | GPL-3 | The elbow pole comes from the hand's back and side vectors; bend 10 to 145 degrees; smoothing about 39 ms. |
| ROCK | GPL-3 | The firearm basis is the controller plus a 59-degree pitch. The hand's seat comes from the game's idle animation. The input filter is speed-aware. |
| ozz-animation | MIT | Two-bone IK with soften 0.97. |
| godot-xr-tools | MIT | Grab points. The fingers blend open or closed by trigger (index) and grip (the rest; max(grip, 0.85) while holding). The Touch grip is at -60 degrees. |
| Doom3Quest, DOOM-3-BFG-VR | GPL-3 | Offsets come from the weapon's idle animation. The wrist's roll is split 70/30 with a ±66-degree clamp. There is a two-handed "stabilised" mode. |
| Silent-Hill-3-VR-Mod (the PC VR mod) | none | Ideas only. |
| Our ports | ours | Halo caps the elbow's fold at 145 degrees and rate-limits the bend plane at 8 rad/s. Jak softens IK from 94% of reach. Ratchet puts 50% of the twist on the twist joint. |

None of them limits the wrist's bend. Credit VRArmIK and SH2_UEVR in CREDITS.md and the 0.1.12 notes; their ideas
were adapted and no code was copied.

## What the tree holds (uncommitted; `git diff` against d403b0f / 61a8015)

Backups of the 0.1.11 state are in C:/SH3Quest/notes/*.bak-s42a (sh3vr_ik.cpp, sh3vr_combat.cpp, sh3vr_body.cpp,
xr_sim.cpp, sh3vr_internal.h).

### The elbow (sh3vr_ik.cpp, built 330/331, NOT YET CHECKED)

- `elbow_pick` with chain_turn, chain_solve, nearest_on, wrist_of and elbow_try:
  - It picks the elbow on its circle (the shoulder and wrist fixed) where her wrist bends least. A wrist bends toward
    the palm or back up to about 70 and 60 degrees, but to the side only about 25.
  - It weighs the forearm's twist range, an elbow down and out, her trunk and the eyes kept clear, and last frame's
    elbow (no jumps).
  - Each place is tried by solving the arm's chain as solve_two does.
  - It replaces the fixed hint, the eyes' push and the twist swing.
  - `SH3_IK_OFF=0:65536` gives 0.1.11's elbow (the format is "frame:mask").
- **The bend share:** 35% of the bend the pick leaves goes on the twist bone (SH2_UEVR's idea).
  - `SH3_BEND_SHARE` sets the share, from 0 to 0.8; 0 restores 0.1.11's behaviour.
- **The arm log** (SH3_ARM_LOG=N) gains the pick's cost and the bend share.
- **Pose capture:** the 3600-frame line also prints, at the wrist's worst bend, "at its most (... in hand) the
  controller for the PC rig: rh_x ... rh_y ... rh_z ... hand_yaw ... hand_pitch ... hand_roll ...". Those are the
  rig's own script numbers (relative to the head's yaw, as the rig places a hand), so a player's worst pose from a
  headset log can be replayed on the rig.

### The thumb (sh3vr_body.cpp, sh3vr_internal.h, built 330/331, NOT YET CHECKED, ONE FAULT SEEN)

- **kThumbMost = 1.8 and curl_most(f):** a gun's thumb may close each joint to 45, 72 and 63 degrees. Every other
  finger stops at 1. The clamps in sh3vr_ik.cpp's pose_fingers and in sh3vr_body.cpp use curl_most. The lines that
  were at 1331, 2276 and 2316 keep 1.0.
- **thumb_wrap(h, pose, fc, fsp, rests, swing, root):**
  - The search:
    - root c0 from -0.2 to 1.6 in steps of 0.2;
    - c1 from 0 to 1.8 in steps of 0.2 (the joints are {c0, c1, c1});
    - 7 swings;
    - then the neighbours at ±0.1 and ±7.5.
  - The tests:
    - the root at least 2 mm off the weapon;
    - the root at least -2 mm off the fingers, the outer segments at least -1 mm off them;
    - the outer segments' skin at least 0.5 mm off the weapon.
  - The key: being "on" (the pad within 13.5 mm of the weapon's line, or within 4 mm of the middle finger's middle
    segment) first, then that gap, then the swing, then less curl.
  - The best 12 are checked against the skin. Each choice is logged: "the ... hand's thumb round the ...'s grip".
- **Where it runs:**
  - thumb_rest calls it first when weapon_thumb_wraps() (the guns and the stun gun, sh3vr_combat.cpp) and not
    thumb_wrap_off(). `SH3_THUMB_WRAP=0` gives 0.1.11's thumb.
  - The root's own curl reaches body_fingers (joint_target[kThumb][0]) and grip_drawn_curls (the thumb now solved last,
    after the fingers).
  - thumb_skin_clear takes the root; skin_radius gives each segment's own skin radius.
- **Fault seen on build 330 (vr705, first person, the flamethrower):** "its root 0.60 [or 1.00], its middle and last
  joints 0.00, swung 15.0 degrees; its pad 17.9 [28.6] mm from the weapon's surface ... (not resting); 312 of 327 tries
  clear".
  - The wrap did not close: the outer joints stayed straight and the pad stood off.
  - The choice flips between two answers from one solve to the next.
  - Find out why before anything else (Next, step 2).

### The two-hand places from the game's own stances (sh3vr_combat.cpp)

- **Flamethrower:** kHolds[9].second_at changed from {155, 26, -18} to {120, 26, -18}. With fit_second[9]'s -7.4 it
  lands at 112.6, the game's 112.5. This is built in 331. The fit is not redone yet: fit_second[9] {{-7.4, -10.6,
  0.1}, 8, 24} and fit_second_left[9] {{-2.8, -7.9, 4.9}, 0, 28} were fitted at the old place.
- **Shotgun:** kHolds[1].second_at changed from {-72, 18, 0} to {-100, 18, 0}, on the pump's rear half. The whole hand
  stays on the pump (x -125 to -20). Built in 331. fit_second[1] {{0, 5, 0}, -16, 0} is unchanged; the pump's
  section there is the same as at its middle. The pump's 6 cm rack still moves the pump and the hand together; the
  game's own rack is 7.2 cm.
- **Kept, because they already match the game (vr705):**
  - the SMG's other hand cups the front block under the receiver, 2.5 cm behind the game's open hand on its side
    (owner 178 rejected that side palm);
  - the handgun's other hand cups the main fist, as she does;
  - the melee weapons have the right hand above (at the guard or head) and the left below on the handle, as she does.
  - Main hands: the game's right fist is at 24.4 -1.1 -14.3 in the weapon's bone 0 on every weapon. Ours are the
    fitted places. The flamethrower's is turned 16 and 24 degrees off the game's, because the game's own turn put her
    finger hand into the gun (session 38). Unchanged.

### The rig (xr_sim.cpp, sh3vr.cpp, tools/sim)

- The script's "third_person 1/0" calls sh3vr.cpp's sim_third_person. It shows the game's camera and the game's own
  pose of her, after the script has aligned in first person.
- tools/sim/third204.txt (new) runs every weapon aimed in third person. Its shots are t{k}-{name}-{cam, right25,
  right35, left25, left35, front}. Use SH3_EQUIP="10,3,2,1,5,7,6,9,4,8" SH3_EQUIP_EVERY=600; the left35 and right35
  views show her best.
- tools/sim/hold193.txt now ends with "7990 quit 0".
- **Every new check uses QUEST_SIM_GRIP_TILT=60** (the headset's).

## Checks run this session

- **vr700** (build 329, hold193, tilt 50): the 0.1.11 arm numbers above. Pictures deleted; the montages m700a and m700b
  and vr700.log are kept.
- **vr704:** no pictures. A third person set in the ini never aligns, because QUEST_SIM_ALIGN needs first person. The
  ini was restored, and that is why the script hook was made.
- **vr705** (build 330, third204, third person): the game's stances, every weapon.
  - Read montages in C:/SH3Quest/shots: m705t (her right side), m705u (her left side), m705g (the shotgun's hands),
    m705k and m705l (the melee hands), m705m (the maul), m705s, m705f and m705f2 (the flamethrower).
  - Pictures deleted; vr705.log is kept.
- The owner's videos (199/200, 201) were read frame by frame, with the findings above. The frames are deleted; the
  videos stay in D:/Downloads.
- **Nothing has been checked yet on 330/331 in first person:** the elbow, the bend share, the thumb wrap, the pose
  capture line, and the two moved second hands.

## Next (in order; the owner's standing rules hold: code everything, one build, short combined checks, read every picture whole, delete pictures once read)

1. **Run C:/SH3Quest/checks708.sh on build 331** (prepared, never run; about 25 min; run it in the background). Nothing
   needs rebuilding: only comments changed since 331. Nothing is running, and both inis are at their baselines
   (before-413, before-639).
   - **vr708 and vr709:** the flamethrower's and shotgun's other hands fitted again at their new places, right- and
     left-handed.
     - Read "VR: grip fit: flamethrower, the left hand (other, on the second grip): {{...}}" (and the shotgun's, and
       the right hand's in vr709).
     - Take a place only if its pictures show the hand cupped under the body just ahead of the tank, or round the
       pump's rear half, with the fingers closed and nothing in the weapon. Then put it in fit_second and
       fit_second_left.
   - **vr710 and vr711:** the handgun in the players' poses with the arm log. vr710 has the new elbow and thumb; vr711
     has 0.1.11's (`SH3_IK_OFF=0:65536 SH3_BEND_SHARE=0 SH3_THUMB_WRAP=0`) on the same build and tilt.
     - Compare the wrist's bend pose by pose. The aim: well under 0.1.11's 40-71 degrees in the tipped poses.
     - Compare the back of her hand in the pictures (no sheet) and the thumb's lines.
2. **The thumb wrap's fault on the flamethrower** (above): the middle and last joints stayed at 0 and the pad stood
   18-29 mm off.
   - Log why the curled tries lost: the gap tests, the "on" test, or the skin check.
   - Fix it so the thumb closes round every gun's grip: the handgun, shotgun, SMG, flamethrower and stun gun.
   - Check it in the handgun's lines from vr710 too, and in pictures from the eyes and from the left.
   - Owner 202: "thumb should wrap around the pistol ... like every other vr game".
3. **Every gun refined (owner 203):** the thumb wrapped, the trigger finger kept on the trigger, the other hand closed
   round its grip, at tilt 60. Melee weapons: check them (owner 203 says they should already be fine).
4. **The other hand's fingers closing (video 201):** the ring and little fingers read 16 mm off, never closing. Let the
   other hand's wrap meet the main hand as a surface (the handgun's other hand wraps the main fist). The main hand's
   capsules are already in weapon_clearance for the other hand; find why the curls stop short.
5. **Build 332** with steps 1-4. Then the release checks at tilt 60:
   - pics383 (every weapon) and lefty384;
   - door275, the reload scripts, check286, adjust194, adjust194l, adjust194w, adjust194wl, menu194;
   - hold193.

   Read every picture whole: weapon direction, stretched skin, hands, fingers through the gun. Then delete them.
6. **The forearm across the face (video 201):** look at the arm fade (7-16 cm from the eyes) against the pose in the
   video.
7. **The brief's other items:** say plainly in the notes what covers each, and code what is missing.
   - the grip debug view (today: the rig's log lines and pictures);
   - calibration (SH3_PLACE, the Weapon in hand rows);
   - pose capture and replay (the new log line plus the rig's scripts);
   - transform checks;
   - the update order;
   - the matrix's 5 mm / 3 degree bar (the fit readings and the arm log).

   None was written up this session.
8. **Release 0.1.12** (publish without asking when everything above is done and checked on the release build itself):
   - docs/RELEASE-NOTES-0.1.12.md:
     - the root causes above;
     - the references with licenses;
     - what was checked on the rig and what was not checked on a headset;
     - correct 0.1.11's "held like a pistol": the flamethrower now from the hip, as the game holds it.
   - android/app/src/main/assets/whats_new.txt, README.md, CREDITS.md (VRArmIK, SH2_UEVR), docs/HEADSET_CHECKLIST.md (the 0.1.12
     items: the thumb round each gun, the wrist with the gun tipped up, the flamethrower and shotgun's other hands,
     the forearm near the face), and docs/AUDIT-2026-11-25.md rows for owners 199-206.
   - android/app/build.gradle: versionCode 13, versionName "0.1.12".
   - `source /c/RACQuest/env.sh; C:/SH3Quest/venv/Scripts/python.exe -I tools/build_quest.py --release`.
   - `python -I tools/apkcheck.py C:/SH3Quest/SH3QuestVR-0.1.11.apk android/build/SH3QuestVR-0.1.12.apk`.
   - Fill in the size and SHA-256, then run the control-character scan.
   - One commit, ending "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>".
   - Tag v0.1.12 and push.
   - `gh release create v0.1.12 --verify-tag --latest --title "Silent Hill 3 Quest VR 0.1.12" --notes-file
     docs/RELEASE-NOTES-0.1.12.md <apk>`.
   - Check GitHub's digest and a download.
   - Copy the APK to C:/SH3Quest/SH3QuestVR-0.1.12.apk, then make a handoff commit.
   - Public notes name no player.

## State

- **Builds:** build/pc/sh3.exe is build 331 (logs in C:/SH3Quest/build_pc_330.log and build_pc_331.log). The next PC
  build is 332. The Quest APK is still 0.1.11's.
- **Inis:** gamedir/sh3vr.ini and sh3quest_weapons.ini match their baselines (sh3vr.ini.before-413,
  sh3quest_weapons.ini.before-639). Nothing runs.
- **Pictures kept:** vr413-422 (baseline), vr496, vr578 (the game's rigid hands), and 0.1.11's release set
  (vr666-vr670, vr678). The montages in shots/ are m578f, m578t, m630a, m668f (0.1.11's flamethrower), m700a, m700b
  and m705*. Delete vr666-vr678 and the m7xx montages when 0.1.12's set replaces them.
- **Disk:** C: is at 95% (31 GB free) and D: at 81%. The scratchpad holds about 130 MB of older working files; this
  session's video frames are deleted.
- **Scripts:** C:/SH3Quest/checks704.sh, checks705.sh and checks706.sh are done or replaced. checks708.sh replaces
  checks706.sh: it fits first, then compares the arm on the same build.

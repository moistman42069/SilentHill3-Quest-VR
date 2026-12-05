# Handoff, 2026-11-29, session 47: 0.1.12's elbow on SH2_UEVR's way (build 343), not released

## Where it stands (read this first)

- **0.1.12 is NOT published and NOTHING is committed.** main is still 61a8015 (v0.1.11 d403b0f is the latest release).
  The tree has 15 changed files and 12 new ones (`git status`), sessions 43-47's work.
- **PC build 343** (build/pc/sh3.exe, 2026-11-29 11:01, C:/SH3Quest/build_pc_343.log "BUILD OK") holds every change.
  There is no Quest APK yet. versionCode 13, versionName "0.1.12".
- The game is not running. gamedir/sh3vr.ini matches C:/SH3Quest/sh3vr.ini.before-413, and
  gamedir/sh3quest_weapons.ini matches C:/SH3Quest/sh3quest_weapons.ini.before-639 (both checked at the end).
- **One fault blocks the release:** on build 343 the shotgun's two-hand shouldered aim bends her stock hand's wrist
  past its range (below, "Open"). The fix is designed here but NOT coded.
- Read with this: docs/HANDOFF-2026-11-29-SESSION46.md for what 0.1.12 holds, the brief's table and the update order
  (its placeholders RELEASE_STATE, CHECKS_RUN, NEXT_ITEMS and STATE are still open), and
  C:/SH3Quest/notes/owner-199-207-brief.md, the owner's 12-section brief. Never forget the brief.

## The owner's messages this session (213-215 in C:/SH3Quest/notes/owner-messages-sessions1-7.txt)

- **213:** "proceed with list".
- **214:** the two-handed full-body IK grips should not take this long. The owner asked for the elbow to be built from
  the reference points named in earlier sessions (SH2_UEVR, VRArmIK, FRIK, ROCK, our other ports, the PC VR mod), so
  that this time it is sure to work.
- **215:** "wrap up and do a handoff".

## What build 343's elbow does (src/vr/sh3vr_ik.cpp)

The file before session 47 is saved at C:/SH3Quest/notes/sh3vr_ik.cpp.bak-s47a (310 lines differ). The elbow follows
SH2_UEVR's getMeshOutward (ik.lua, about line 1750; the clone is in C:/SH3Quest/refs). SH2_UEVR keeps the elbow at a
natural pole, swings it about the reach by 0.35 of the controller's turn (clamped to 75 degrees), and smooths it with
alpha 0.72. In ours, elbow_pick does this:

1. **The natural place, th_nat.** It is arm_to's hint, `natural`: the controller's forearm direction mixed down and
   out, then pushed down and out until it is 18 cm clear of the eyes. elbow_pick takes it as `prefer` and turns it into
   an angle round the shoulder-hand line (about lines 1161-1163).
2. **0.1.11's twist swing at th_nat (1169-1188).** It measures the hand's twist past ±90 degrees from the forearm's
   middle and divides it by c = max(0.35, the forearm's slant). It is capped at 60 degrees and eased with ease(8). It is
   halved, up to 5 times and then set to 0, while it brings the elbow within 18 cm of the eyes and nearer to them than
   th_nat does. This was added in 343 after vr842: on build 342, the shotgun held close in one hand kept its forearm
   pointing back at the eyes, faded, where 0.1.11's forearm hangs down (vr668).
3. **The wrist's own pick (mode 1, 1195-1202).** A search within 90 degrees of th_nat by the wrist's three terms. It
   weighs last frame's own pick (keepE_w), so it does not leap between two places alike.
4. **SH2_UEVR's swing (1203-1209).** want = clamp(off_w, ±75°) × 0.35, eased by exp(−dt/0.035), which is about
   SH2_UEVR's 0.72 a frame.
5. **The swung pick (mode 2, 1210-1212).** A search within 45 degrees of th_nat, aiming at th_nat + swing. Its cost is
   elbow_try's mode-2 cost (1007-1026 and 1027-1066):
   - the hinge term [3];
   - (phi/15)^2 [4], where phi is the angle from the swung place;
   - her trunk [5];
   - the eyes [6]: the elbow within 20 cm weighs 30 a 4 cm step in, the forearm to its 85% within 19 cm weighs 20;
   - a raised elbow: 2 a 10 cm step up;
   - last frame's elbow.

   **The wrist's terms are not counted in mode 2.** They are logged only.
6. **What is stored and logged.** pick_wrist_deg, pick_swing_deg and pick_off_deg are stored. The arm log
   (SH3_ARM_LOG) prints "the pick's weights ... round from its natural place: the wrist's own X deg, swung Y, picked Z".

Two other paths:
- With no window (the hand on the shoulder line), the search is not windowed. The unpicked path (about line 1540) is
  0.1.11's twist swing alone.
- SH3_IK_OFF=0:65536 still gives 0.1.11's elbow whole. It is the A/B switch for every comparison below.

## Findings this session

### 1. The arm "stubs" seen from outside are the rig, not the game (solved)

**What shows.** In the rig's free side views (1close, 1right, m0-close, h-*-side) and its pitched free views
(1down/2down, pitch −35 with a level head), her forearm ends cut off and there is no upper arm.

**The cause.**
- view_free (xr_sim.cpp, about line 326) moves and turns only the rendered eyes. The head (fi.head), her body and the
  game camera stay put.
- The near cut (d3d8_shader.c, about lines 700-800: vCull = p.w − uNearCull, 3 cm, in the game camera's depth) then
  slices everything behind a plane 3 cm in front of the REAL eyes.
- It is never seen in a headset, where the eyes are the head. 0.1.11's baselines show the same stubs.

**How we know.** Runs 852-856 proved it (stub852-854.txt, menu855.txt, stub856.txt). SH3_IK_OFF=0:4096 removes the
cut. Use it whenever judging the whole arm from outside, timed in GAME frames (next point).

**Frames.** The rig's script frames run about 40-49 ahead of the game's frames (rt_frame); "the set-up done at frame
7263" is script frame 7312. These use game frames: SH3_IK_OFF's frame numbers, SH3_VSC_DUMP and the arm log. Shots
use script frames.

### 2. menu194's level hold is natural from outside (vr857)

whole857.txt runs with SH3_IK_OFF=0:4096,7360:69632, that is, 0.1.11's elbow from game frame 7360 and no near cut
throughout. Build 343's arm sits a little higher and more tucked than 0.1.11's. From the eyes the views are alike.
Sheet: C:/SH3Quest/rigtools/s47/s857.png.

### 3. Open, blocks the release: the shotgun's two-hand shouldered aim

**The runs.** vr883 (build 343) against vr884 (the same build, SH3_IK_OFF=0:65536 = 0.1.11's elbow), both
sg883.txt, right-handed. The stock hand (the right) at game frames 7500-7520:

| | build 343 (vr883) | 0.1.11's elbow (vr884) |
|---|---|---|
| The wrist's own pick / swung / picked, from th_nat | +34 / +12 / **−35** deg | - |
| The weights at the pick | off its swung place 9.7 (phi 47 deg), eyes 14.4, wrist 49.7 and past its range 509 (logged only) | - |
| Elbow from the eyes, forearm from the eyes | 35 cm, 16 cm | - |
| Wrist bend (hold, from the pictures' log line) | 103 deg | 81 deg |
| ik_check.py | pass, but "her wrist past its range 597 hand-frames (3 times)", forearm nearest 18.7 cm | pass, past its range 0 hand-frames, forearm nearest 16.3 cm |

**The pictures** (C:/SH3Quest/rigtools/s47/s883.png). From the eyes the two look alike. In 2close, 343 shows the stub
hanging down (the rig's near cut, finding 1), where 0.1.11's forearm shows straight.

**The cause.** In mode 2, the eyes' wall (weights 30 and 20) outweighs the (phi/15)^2 pull to the swung place. It drags
the elbow 47 degrees off it, to the OTHER side from where the wrist wanted (+34). That tucks her forearm under the chin
and bends the wrist past its range. The wrist's terms are not in mode 2's cost, so nothing pulls it back.

**The same at a smaller scale.** In vr848 (left-handed, every weapon), the trunk's wall moves the support arm 16-29
degrees in the pipe, katana and maul two-hand holds. That may be right (her elbow out of her body), but judge it again
in 344's lefty pictures.

**Invalid runs.** vr885 and vr886 (left-handed) do not count. sg883.txt places the second hand with lh_at_second, so
with left_handed = 1 the two-hand aim never formed. A left-handed copy needs the main hand left (left_first_touch,
lh_x mirrored) and the second hand right (rh_at_second, right_grip), as lefty384.txt has them (lines 11, 94, 98).

### 4. Two misreads, corrected (do not repeat them)

- vr850's "two elbow places at frame 7340" was script frame 7380's hand_pitch −80 (the frame offset), not a
  bistability. vr855 and vr856 confirmed it.
- Stub runs 852-854 switched SH3_IK_OFF after most of their shots (game frames against script frames). vr857 was timed
  right.

## The fix to code next (build 344)

Replace step 5's ±45 degree cost search with 0.1.11's own guard, applied to the swung place. Neither 0.1.11 nor
SH2_UEVR has a wall there: SH2_UEVR's guard is the clamp (75 × 0.35 = 26 degrees at most).

1. Start from th = th_nat + swing (the swing as eased now).
2. Halve the swing, up to 5 times and then set it to 0, while the elbow at th does any of these, compared with the
   elbow at th_nat:
   - comes within 18 cm of the eyes and nearer to them;
   - sits deeper in her trunk (the 13 cm capsule from pelvis to neck);
   - is raised more (above S.y − 5 cm).
3. best_th = th. Fill best from try_at(th, 1, ...) so the log keeps every weight. pick_off_deg becomes the swing
   actually used.
4. **To decide while coding: the trunk.** 0.1.11 had no trunk push; its natural hint stays out by the down/out mix.
   If a held pose puts th_nat's own elbow inside her trunk, keep a narrow mode-2 search (±20 degrees, trunk and hinge
   terms only) for that case alone. vr848's 16-29 degree moves came from that wall: judge them again in the lefty
   pictures.

**What to expect in vr883's pose:** the elbow +12 degrees from th_nat (not −35), the wrist at or under 0.1.11's 81
degrees, 0 wrist-past-range frames, the forearm nearest at about 16 cm as 0.1.11's. vr797's fault (build 338: a level
handgun with the second hand on, her forearm into the eyes) should stay fixed, because th_nat already carries the
eyes' push and the 18 cm guard. Check it in the every-weapon run.

## Then the checks (new run IDs from 887)

Runs 860-882 are named in C:/SH3Quest/checks858.sh but were never run. Renumber that script before reusing it, and
never reuse a number. Run one sh3.exe at a time, never during a build. The owner's rule is short combined checks.

1. **Build 344:**

   ```
   cd /c/SH3Quest/SH3QuestVR && timeout 900 cmd //c "tools\\build_pc.bat" > /c/SH3Quest/build_pc_344.log 2>&1
   ```

2. **checks847.sh's set renumbered:** 887 pics383, 888 lefty384, 889 hold193, 890 menu194, 891 door275.
3. **The shotgun aim:** 892 sg883 right-handed (compare with vr884, still valid: the 65536 path is not touched), then
   893 and 894 a left-handed sg883l.txt on 344 and on SH3_IK_OFF=0:65536.
4. **Read the results:**
   - every picture whole: natural elbows, both hands, all ten weapons, from the eyes and from outside (outside with
     SH3_IK_OFF=0:4096);
   - `tools/ik_check.py` on each log (pass, and no "past its range" where 0.1.11 had none);
   - `rigtools/s47/wrist.sh new.log old.log` for hold193 (against a hold193 run with SH3_IK_OFF=0:65536);
   - `rigtools/s47/wsheets.sh NEW BASE PREFIX` for the per-weapon sheets.
5. **Then the release set on 344:** checks858.sh renumbered from 895 (reload, check286 ×3, adjust194 ×6, body,
   melee258, letgo, shadow291, check265, mirror457, hold193s/t, stomp208, glide208, hold193 on 0.1.11's elbow,
   third204, the grip debug view, steps211, settle207), less the five in step 2.

## Runs this session (C:/SH3Quest/vrN.log)

| Runs | Script | Build | What |
|---|---|---|---|
| 842-846 | checks842.sh | 342 | pics383, lefty384, hold193, menu194, door275 (342: SH2_UEVR's way without the twist swing) |
| 847-851 | checks847.sh | 343 | the same five |
| 852-854 | checks852.sh, 853, 854 | 343 | the stub (stub852-854.txt) |
| 855-856 | checks855.sh | 343 | menu194's start as sim lines (menu855.txt), the stub (stub856.txt) |
| 857 | checks857.sh | 343 | the whole arm from outside (whole857.txt) |
| 858-859 | checks858.sh | 343 | the release set: 858 reload ran to its end (pictures not read); stopped at the start of 859 |
| 883-886 | checks883.sh | 343 | the shotgun's shouldered aim; 885-886 invalid (see above) |

**The next free run is 887.**

## Pictures

- **Kept as baselines:** vr413-422, vr496, vr578, vr666-670, vr678, vr708.
- **Kept from session 47, as the "before" for build 344:** vr851 (door, 343), vr857 (the whole arm, 343), vr858
  (reload on 343, not read), vr883 and vr884 (the shotgun aim, 343 and 0.1.11's elbow). Delete these five once 344's
  pictures are read.
- **Deleted, checked or superseded:** vr847-850, vr852-856, vr859 (empty), vr885-886. C: was at 92% (43 GB free)
  afterwards.
- **Not deleted, waiting on the owner's go** (cleanup rule): anything else in shots/, such as the m*.png montages.

## Scripts and helpers (lasting copies)

- C:/SH3Quest/checks842.sh, checks847.sh, checks852-855.sh, checks857.sh, checks858.sh, checks883.sh. The ones that
  read sim scripts from the session's scratchpad now read them from C:/SH3Quest/rigtools/s47.
- C:/SH3Quest/rigtools/s47 holds:
  - the sim scripts stub852.txt, stub853.txt, stub854.txt, stub856.txt, menu855.txt, whole857.txt, sg883.txt;
  - montage.py (`montage.py OUT COLS WIDTH files...`);
  - wsheets.sh (its sheets are written into the same folder: delete them once read);
  - wrist.sh (`wrist.sh new.log old.log`: the right wrist's bend at each hold193 pose, new against old);
  - checks755-mine.sh (see "Tell the owner");
  - the sheets s852, s854, s857, s883, sg-down, zsg (.png).

## Docs still open for the release

- **docs/RELEASE-NOTES-0.1.12.md:**
  - rewrite "Her elbow where her wrist bends least" (line 22) for 344's elbow;
  - its table (lines about 26-40): every row measured again on the release build (hold193 against hold193 with
    SH3_IK_OFF=0:65536). WRIST_DOWN40 at line 36 is still a placeholder (build 343 gave 50 against 0.1.11's 54, vr849);
  - the VRArmIK sentence (line 57) and lines 128-135, to match;
  - "Known for now" (line 477);
  - the placeholders CHECKS_0112 (line 122), APK_SIZE, APK_SHA and APK_CERT (lines 539-542).
- **android/app/src/main/assets/whats_new.txt** lines 3-9: the same elbow text, with WRIST_DOWN40.
- **docs/AUDIT-2026-11-25.md** rows 215-222: the AUDIT_215 ... AUDIT_222 cells (the checks covering each).
- **docs/HEADSET_CHECKLIST.md** line 235: the elbow item ("SH2_UEVR's way ... 26 degrees at most"), to match 344.
- **CREDITS.md** rows 17-18 and **README.md**: edited this session; check their elbow wording against 344.
- **docs/HANDOFF-2026-11-29-SESSION46.md:**
  - the title becomes "sessions 43-47";
  - fill RELEASE_STATE, CHECKS_RUN, NEXT_ITEMS and STATE;
  - its elbow bullet (lines 21-31: the 24-place weighed pick) is superseded by SH2_UEVR's way and must be rewritten.

## Release steps (the owner: publish without asking, once every feature is re-checked on the release build itself)

1. Code the fix, build 344, run the checks above. Fix anything they find; known faults never ship.
2. The docs above.
3. Build and check the Quest APK:

   ```
   source /c/RACQuest/env.sh; C:/SH3Quest/venv/Scripts/python.exe -I tools/build_quest.py --release
   ```

   ```
   tools/apkcheck.py C:/SH3Quest/SH3QuestVR-0.1.11.apk android/build/SH3QuestVR-0.1.12.apk
   ```

   apkcheck's positional manifest compare has failed by design since 0.1.5. Fill APK_SIZE, APK_SHA and APK_CERT.
4. **The release commit** of the tree. Its body names the Codex code (held_finger_target, thumb_wrap's resting
   candidates) and ends "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>". The handoff drafts stay out of it:
   SESSION42, CODEX-STOP, SESSION46 and this one go in the handoff commit after.
5. **Tag, push and publish:**
   - an annotated tag v0.1.12; push main and the tag;
   - `gh release create v0.1.12 android/build/SH3QuestVR-0.1.12.apk --notes-file docs/RELEASE-NOTES-0.1.12.md --verify-tag`;
   - check releases/latest's asset digest and a download against the SHA-256;
   - copy the APK to C:/SH3Quest/SH3QuestVR-0.1.12.apk for the next apkcheck.
6. The handoff commit, then memory (sh3-quest-idea.md and its MEMORY.md line).

## Told to the owner at the end of session 47 (one-time disclosures)

- One diagnostic command in session 45 ran with dangerouslyDisableSandbox.
- This transcript overwrote session 46's C:/SH3Quest/checks755.sh. It was restored exactly; my version is
  rigtools/s47/checks755-mine.sh.
- Session 46's build_pc_335.log was overwritten and is lost. My log of that build was renamed build_pc_338.log.
- Run pictures deleted as superseded and checked: about 13 GB and then 7 GB earlier in these sessions, and 4.8 GB at
  this handoff (the list above).

## Standing rules (unchanged)

**Builds and runs**
- Code everything, then build once; then short combined checks.
- One sh3.exe at a time; never build while one runs.
- New run IDs every time; never overwrite another session's scripts or logs.
- If a kill orphans a script: kill its bash pids, sh3.exe and the timeouts, then restore both ini files from their
  "before" copies.
- Edit or sed only for source; no `python -` heredocs in Git Bash; LF scripts.

**Pictures**
- Read every picture whole: natural holds and elbows, never forced; a sound for every VR action.
- Check the PC VR mod's source first for visual faults.
- Delete run pictures once checked, keeping the baselines.

**Release and notes**
- No commit unasked except the release commit and its handoff commit.
- Public notes name no player (they/them) and leave out the owner's slurs.
- Plain option names; new toggles default on; "Hide arms near your eyes" stays OFF.

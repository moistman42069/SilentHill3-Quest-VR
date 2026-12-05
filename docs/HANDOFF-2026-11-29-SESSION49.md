# Handoff: session 49 (2026-11-29), stopped on a usage limit mid-list

0.1.12 is still uncommitted (versionCode 13). Build 348 is the last linked build. The source is mid-edit for build 349.

## Done this session
- Build 347: the least-discomfort wrist limit, the asymmetric side ranges and the support hand's slant cap. Runs vr938-944.
- Build 348 (runs vr945-951; 950 and 951 were still running at the stop: read checks945.out):
  - The twist-flip fix: the forearm turn past its range is weighed, and no place that flips the skin is taken. 940's jump is fixed: 947 and 948 pass, the gun wrist is 2-3 degrees and the lefty gun wrist 11.
  - The support hand is turned on its grip only where every finger that closes at the fitted hold still closes (body_grip_fingers_meeting). This replaced ik_grip_slant_most. The shotgun's little finger now meets the pump (c0.67) in 947 and 948, but **949's 2right shot still shows it at 1.00**: check why.
- Source after 348 (compiled with objs.bat, not linked):
  - The wrist's split and its share of the range, added to the "drawn for the picture" log line (ik_wrist_split). New tool: C:/SH3Quest/rigtools/s49/rjoin.sh.
  - The wrist_strain() and ik_wrist_strain() functions (the Zghal, Dubey and Euler 1990 joint-limit cost with the AAOS ranges 80/70/20/30). **They are not wired in yet.**

## The open fault that drove the wrist_strain work
In vr949, the handgun held one-handed bends the wrist 63-66 degrees (347: 35-37; 0.1.11: 49-51): it bends back 62 degrees, the players' complaint. The cause is the weighing: 348's sum (the wrist against its ease of 50, plus the swing squared) prefers extension past the wrist's most over a swing of 135 degrees.

## Next steps, in order
1. Finish wiring wrist_strain into sh3vr_ik.cpp:
   - In eval, replace the Wv ease and most fields with strain and share.
   - In weigh: a place within range weighs strain + swing² + twist². A place past range weighs 1000 + share² + swing² + twist², so any place within range beats any place past it.
   - The hysteresis compares places only within the same group (within range, or past it).
   - Tiers: 1 within range, 3 past.
   - The arm-log strings, the debug-view colours and the dot (around lines 2125-2142).
   - The past-range test (around line 2373): wrist_strain < 0.
   - ik_wrist_split's share: take it from wrist_strain.
   - In sh3vr_combat.cpp, second_turned's weigh: ik_wrist_strain, declared in sh3vr_internal.h.
   - Rewrite the limit's comment paragraph (around lines 1793-1805).
2. Build 349. Run checks945.sh renumbered from 952, plus hold193 and pics383 with SH3_IK_OFF=0:65536 (0.1.11's elbow on the same build) for rjoin.sh.
3. Check every regression against vr942 and vr668 / vr923: the handgun one-handed, the stun gun, the beam saber, the katana's support hand (73 in 949) and the shotgun's support curls. The tipped-up and close poses are past range on every elbow (the VRArmIK collar); report them honestly.
4. Then follow the remaining list: the release set (checks897 renumbered), the docs, the release, the handoff commit. The memory file has the details.

## Docs already edited
In RELEASE-NOTES-0.1.12.md:
- the VRArmIK and SH2_UEVR credits rows;
- the "What 0.1.12's arms are built on" paragraph.

## Docs still to fix
- RELEASE-NOTES-0.1.12.md:
  - the elbow section and its table (use the 946 numbers, or newer, with the range share);
  - "No more stretched arms": the collar is now VRArmIK's turn of up to 33 degrees, not a 6 cm reach;
  - line 101 and line 288 say "adds no options", which is false (Grip debug lines);
  - CHECKS_0112;
  - Known for now;
  - the APK fields.
- whats_new.txt.
- The AUDIT rows 215-222, plus new rows for owners 214, 216 and 217.
- The owner-message notes for 216-218.

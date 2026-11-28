# Handoff, 2026-11-28, session 41: 0.1.11 published

Read docs/HANDOFF-2026-11-28-SESSION40.md (and 38b before it) for what 0.1.11 holds. This session took session 40's
"Next" (owner 195: "was working in another session. pick up from where it left off. miss/forget nothing. make no
mistakes. proceed with list"; 196: "proceed with list").

## Published

- **0.1.11 is published (2026-11-28):**
  - main d403b0f, annotated tag v0.1.11, the GitHub release marked latest
    (https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.11), with docs/RELEASE-NOTES-0.1.11.md
    and the APK.
  - releases/latest is v0.1.11; GitHub's asset digest and a downloaded copy's hash match.
- **SH3QuestVR-0.1.11.apk:** 9,700,062 bytes, SHA-256 821c7b921bc1328d5586780bf23eb873fb22aeec8cba0c3a14936851a1323b0a.
  A copy is kept at C:/SH3Quest/SH3QuestVR-0.1.11.apk for the next release's apkcheck.
- **apkcheck against 0.1.10:** only the manifest (versionCode 12, "0.1.11"), controls.txt, whats_new.txt, classes.dex
  and libmain.so changed. The certificate is the same, 38811d96...cd416e6a. The one build warning is the manifest's
  long-standing extractNativeLibs note.
- **Built from build 329's tree:** nothing in src/ is newer than build/pc/sh3.exe (checked with find -newer).

## Checks this session on build 329 (every picture read whole)

- **checks678.sh:**
  - vr678 check286, with its menu step fixed: Holsters, then Ammo pouch radius stepped to 15 cm and back (m678a).
    The holsters, the ammo pouch, sprint and the culling views match vr671 line for line (m678b, m678c). sh3vr.ini's
    only change is the "door_by_hand = 1" every save writes.
  - vr672 (SH3_TEST_BUSY=60): each draw waits, then comes 60 frames on, as vr625.
  - vr673 (400): the knife let go after 217 frames (3.0 s at 72 Hz) with the handgun kept in her hand; the pouch,
    sprint and the VR menu work after it, as vr626. A holster keeps its weapon on a draw, so a let-go draw can be made
    again.
  - vr674/vr675: the Weapon in hand rows one-handed, right- and left-handed. Each move goes the right way, and every
    shot leaves the muzzle ("0.0 units behind"), the 20-degree tilt firing 0.342 up.
  - vr676/vr677: both hands at 3 cm (adjust194w/wl). The w0 holds are as fitted (other-main 3.6 and 4.9 mm).
- **Finding: moved far, the grip goes into her still hand.** At 3 cm right (or down, or forward) the grip goes 19 mm
  into her still hand, one-handed too (vr674 p1-p3). Two-handed, the main fingers close to their most round a grip
  inside them, and the other thumb shows through the back of the first hand (vr676 gw1). That is the design of the
  rows (owner 194, asked while her hand looked apart from the gun: the gun moved in her hand; Move, with the hand
  following, would not change the hold's look). The pictures show it at once.
- **checks679.sh (new): the same at 1 cm** (tools/sim/adjust194ws.txt, adjust194wsl.txt, vr679/vr680). In every view
  the other hand still cups the first and nothing comes through (m679a-c, m680a). The other-main reading (-22 to -29
  mm) is false there, as in vr654: hand_skin_between counts a vertex in when its nearest skin's normal faces away, and
  her hand's mesh is open at the wrist.
- The release notes and HEADSET_CHECKLIST now say plainly that the rows are for small corrections, a step or two.
  AUDIT rows 211 and 214 have build 329's results.
- **Notes corrected before the release:**
  - the left-handed beam saber's forearm: "more than 2 cm clear", not "about a centimetre" (vr604/vr605);
  - how the VR menu opens;
  - line wraps.

## State

- Pictures kept: vr413-422 (baseline), vr496, vr578 (the game's hands), and 0.1.11's release set vr666-vr670 and
  vr678 with the montages in shots/m (delete when the next release's set replaces it). Every other run's pictures are
  deleted.
- sh3vr.ini and sh3quest_weapons.ini are at their baselines (before-413, before-639). Nothing runs.

## Next

1. Players' reports and headset logs on 0.1.11: the HEADSET_CHECKLIST's 0.1.11 items (the handgun's hold from
   behind, the trigger finger, full reach, the Weapon in hand rows, holds from the game's own hands, the flamethrower,
   the left-handed beam saber, Dynamic resolution's lines, the second hand's cost, a draw during a gesture).
2. If the other-main reading is to be trusted on moved holds, it needs an inside test that does not depend on one
   normal (a ray's crossings, say). Rig only; nothing in play uses it.

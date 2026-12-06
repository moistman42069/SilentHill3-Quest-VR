# SH3 Quest VR as the base for the other Silent Hill ports

From 0.1.17 on, this repository (git tag `port-base`) is the base the other Silent Hill Quest VR ports start from
(Silent Hill 2 on sh2-nx, Silent Hill 4 on sh4-nx, and any later one). Its two-handed grips, elbows, holsters,
pointer and options were played and approved on a headset by the project's owner. **Take what a port needs from
here, and keep what works the way it works here.** Where a port must differ (another body, other weapons, another
engine), change only that, and check it against this tree's behaviour on the PC rig.

This page says which parts carry over as they are, which are this game's own glue to redo for the next game, and the
values that were tuned to be right.

**0.1.18 on top of the base** (a player's report, issue 4; the base's grips, elbows and pointer untouched). Carry these
over too:
- The weapon hand uses doors and items like the free hand (`hand_reach_point`, `update_grabbing`), and a use the game
  does not take at once is asked again for up to 2 s, ended by the trigger or a swing (`hand_action.retry_until`).
- Magazines from the belt's ammo pouch and from an ammo pocket over the off hand's own shoulder (`kAmmoShoulder`,
  "Magazines over your shoulder", on); "Grab magazines anywhere" off to start.
- Heavy weapons hit at contact with the weapon's own attack, no game swing ("Heavy weapon swing animation" off); each
  melee weapon's attack id known from the start (`load_learned` kKnown), the stomp never learned as one.
- The guide dot drawn on this frame's barrel line at the probe's distance (`guide_hit`).
- The PC VR release: the same exe on OpenXR (`host_win_pc.c`: the game folder picker, `sh3.log`, message boxes;
  `tools/package_pc.py`; `tools/pcvr_null.ps1` on SteamVR's null driver).

## What carries over unchanged

These know nothing about Silent Hill 3. Copy them as they are (keep their SPDX lines and the credits below).

| Part | Files | What it does |
| --- | --- | --- |
| Headset layer | `src/vr/xr.h`, `src/vr/xr_openxr.cpp` | OpenXR on the Quest: session, swapchains, eyes, controllers, haptics, AppSW. |
| PC test rig | `src/vr/xr_sim.cpp`, `src/vr/rig.h`, `tools/sim/*.txt` | A scripted headset on a PC (`QUEST_SIM_HEADSET=1`, `QUEST_SIM_SCRIPT=...`, `QUEST_SIM_OUT=...` for pictures) running the very same game code. |
| Pointer | `src/vr/pointer.h` | The beam and dot on the 2D panel, the pull as a click. |
| Pad and menus | `src/vr/pad.h`, `src/vr/vr_menu.cpp/.h`, `src/vr/vr_options.cpp/.h` | Controllers to the game's pad; the in-game VR menu; the options store. |
| HUD pieces | `src/vr/crosshair.h`, `src/vr/glyphs.h`, `src/vr/heading.h`, `src/vr/notice.h`, `src/vr/wrist.h` | Crosshair, text, heading, notices, the wrist health display (first person: wrist HUD; third person: the game's own HUD, never both). |
| Hand model | `src/vr/hand.h` | Finger curls, thumb chain (CMC, MCP, IP), grasp poses. |
| Arm IK | `src/vr/sh3vr_ik.cpp` (the arm solver and its two-handed rules) | VRArmIK-style elbow, wrist limits, the two-handed stance and continuity (below). The bone mapping at its top is Heather's: redo it for the next body. |
| Weapon shapes | `src/vr/sh3vr_shape.cpp` | Each weapon's own shape read from its mesh as the game draws it in her hand, so fingers stop on it. |
| Manual reload | `src/vr/sh3vr_reload.cpp` | Magazines, shells, slide and pump by hand (built on Halo CE Quest VR's). |
| Hand sounds | `src/vr/sh3vr_sounds.cpp` | A sound for every hand action, heard where the hand is. |
| Android launcher | `android/` (`Options.java` holds every option, its default and its plain description) | The launcher, the game-folder copy, the updater (GitHub releases, SHA-256 and signing-key checks). |
| Checks | `tools/ik_check.py`, `tools/apkcheck.py` | The arms' logged checks (bone lengths, jumps, settled hand and elbow); an APK against the last one. |
| Builds | `tools/build_pc.bat`, `tools/build_quest.py` | The PC rig build and the release APK (NDK 27.2, SDK 34, JDK 17). |

## What is this game's own (redo it for the next game)

| Part | Files | For the next game |
| --- | --- | --- |
| Hooks into the game | `src/game/sh3.c` | Each hook wraps a recompiled function by address (`void sub_XXXXXXXX(void)` calling `sub_XXXXXXXX_gen`). A new wrapper needs `PY=<venv python> sh tools/regen.sh --recomp-only` and a `case 0xXXXXXXXXu:` line in `recomp_lookup_manual` (calls by address miss it otherwise); `tools/build_quest.py` checks both. |
| The game's addresses | `docs/GAME_FACTS.md` | Camera, player, weapons, click zones, cursor, menus, saves: find each again in the next exe. |
| Weapons | `src/vr/sh3vr_combat.cpp` (weapon table, mesh signatures, bone palette, holsters) | The weapon list, their meshes and grips (anchors: her index knuckle's place, turn and tilt on the grip). |
| Body | `src/vr/sh3vr_body.cpp`, `src/vr/sh3vr_ik.cpp`'s bone table, `src/vr/sh3vr_parts.cpp` | The player's skeleton (Heather's 73 bones), how the weapon is drawn in passes, the flashlight's place in the fist. |
| Text | `src/vr/sh3vr_tips.cpp`, `src/vr/sh3vr_menu.cpp`, `android/app/src/main/assets/*.txt` | Hints, menu rows, what's new. |
| Recompile | `tools/regen.sh`, `tools/patch_exe.py`, `third_party/xboxrecomp` | The pipeline carries over; the exe, its patches and its CRT addresses (`--setjmp`, `--longjmp`) are the game's. |

## The values that were tuned to be right (keep them)

- **Grips: one architecture**, controller → hand → weapon anchors → IK. A weapon's grip is an anchor (her index
  knuckle's place on the weapon, its turn and tilt), never a patched offset. Fingers close until they meet the
  weapon's own shape; the thumb is a CMC/MCP/IP chain wrapped round the grip.
- **The second hand on a pistol** (0.1.16): its palm on the grip's free side, its fingers round the front of the main
  hand's fingers, its thumb forward along the frame (`second_anchors`, `support_curls` 0.65 0.68 0.71 0.74,
  `support_thumb` in sh3vr_combat.cpp and sh3vr_body.cpp), mirrored for a left-handed player.
- **Hold weapons anywhere** (on to start): within 12 cm of the two-hand grip the hand takes the two-hand grip;
  elsewhere it closes on the part under it only where her palm is within 1.5 cm of it (`surface_hold_at`), else it
  stays open. Never a grip on the air.
- **Elbows on a two-handed hold** (0.1.16, the power isosceles stance): the support elbow hangs 39 degrees from
  straight down toward the outside (`kTwoHangOut` 0.8 in sh3vr_ik.cpp); the main elbow goes out from there as far as
  the wrist's range allows (within range its wrist strain weighs 0.05 on a two-handed hold). The elbow goes on from
  last frame's place (3-degree steps, 30 a frame at most) so it never jumps round its circle; past range for more
  than 0.4 s it glides 3 degrees a frame to a better place.
- **Holsters and pockets** (radii, all options): weapon holsters 18 cm, ammo pouch 14 cm, chest flashlight 7 cm
  (0.1.17: small, so a hand on the gun near the chest never takes it), belt pouch 13 cm.
- **Pointer**: the game's own mouse cursor is not drawn while the VR pointer is on a screen (0.1.17, `sub_004DD300`
  in sh3.c); the game still counts its cursor as shown so its click zones answer.
- **Options**: named as players say them; the port's own VR features on to start, bundled mods off unless asked;
  every option in the launcher (`Options.java`) and the in-game VR menu with the same key.

## Starting the next port from here

1. Copy this tree at tag `port-base` into the new port's repository (keep `CREDITS.md`, `NOTICE` and the SPDX lines;
   add the new base project's credits).
2. Put the new game's recompiled tree (its `-nx` project) where `src/game` and `src/recomp` are, and its exe facts
   into a new `docs/GAME_FACTS.md`.
3. Hook the camera first (the view the frame is drawn from), then the 2D panel and pointer, then the player's body
   and bones, then weapons and their anchors. Each step on the PC rig with pictures before the next.
4. Carry each feature in the tables above over and check it on the rig against this tree's pictures: the same hold,
   the same elbow stance, the same radii. Note anything that cannot carry over in the new port's release notes.
5. Release as this repository does (`docs/RELEASE-NOTES-*.md`, the APK checked with `tools/apkcheck.py`, tag, GitHub
   release with the SHA-256 in its notes).

## Credits to keep

sh3-nx (the Silent Hill 3 recompilation this port runs on, [docs/README-sh3-nx.md](README-sh3-nx.md)), NotGodlikeUwU's
Silent Hill 3 PC VR mod (weapon meshes, bone palette, calibrations), the Ratchet & Clank and Jak and Daxter Quest VR
headset layer, Halo CE Quest VR's manual reload, and xboxrecomp. See [CREDITS.md](../CREDITS.md).

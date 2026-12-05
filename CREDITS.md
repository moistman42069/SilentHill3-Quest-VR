# Credits

SH3 Quest VR is built directly on other people's work. Every one of them made this possible.

| Who | What | Used for |
|-----|------|----------|
| **cutarev** | [sh3-nx](https://github.com/cutarev/sh3-nx) (and [sh2-nx](https://github.com/cutarev/sh2-nx)) | The whole port underneath: the recompiled game, its runtime (Direct3D 8 on OpenGL, DirectSound, DirectInput, kernel32), the launcher, the widescreen work. Built on directly. |
| **NotGodlikeUwU** | [Silent Hill 3 VR mod](https://github.com/NotGodlikeUwU/Silent-Hill-3-VR-Mod) (PC) | Its findings, taken and refined: Heather's weapons by mesh signature and their bone palette, the calibration angles and sh3vr_weapons.ini format, melee reaches and swing thresholds, the native hit volumes through clBattleAddQue (and lengthening them by the weapon's radius), the attack pulses, the aim direction from the controller, camera-relative movement, the 165 cm player height and world scale, the drifting fog replayed on a far layer (TransformBatchedFogVertex8), the picture settings (brightness, contrast, saturation, vignette, FXAA). |
| **heathercherymason-beep** | [SH3AndroidEvolved](https://github.com/heathercherymason-beep/SH3AndroidEvolved) | Showed sh3-nx's runtime running on Android GLES, taking whatever sh3.exe it is given: 0.1.4's wider exe check (any 2003 PC copy, the disc's protected exe too) follows its lead. |
| **sp00nznet** | xboxrecomp (MIT) | The static recompiler sh3-nx uses to lift sh3.exe to C. |
| **ThirteenAG** | [WidescreenFixesPack](https://github.com/ThirteenAG/WidescreenFixesPack) (MIT) | sh3-nx's widescreen fixes. |
| **zealottormunds** | [sh3cammod](https://github.com/zealottormunds/sh3cammod) | The first-person camera idea the PC VR mod used. |
| **Steam006** | Silent Hill 3 PC Fix | The PC fixes the PC VR mod is set up with. |
| **The Khronos Group** | OpenXR loader and headers (Apache-2.0), OpenGL ES headers | VR on the Quest. |
| **SDL** (Sam Lantinga and contributors) | SDL2 (zlib) | Window, input, sound and the Android activity. |
| **Dominic Szablewski** | [pl_mpeg](https://github.com/phoboslab/pl_mpeg) (MIT) | The movies: the MPEG-1 video, the Layer II sound and the program stream, decoded once the port has unscrambled the game's .000 files. |
| **Mathias Parger** | [VRArmIK](https://github.com/dabeschte/VRArmIK) (MIT; with Mueller, Schmalstieg and Steinberger, "Human Upper-Body Inverse Kinematics for Increased Embodiment in Consumer-Grade Virtual Reality", VRST 2018) | 0.1.12's arm is VRArmIK's, ported to C++: its elbow's steps in its order with its own settings (the elbow's natural place from where the hand is, kept out of the body near the shoulder, turned with the hand's roll and bend past their dead zones) and its collar (ShoulderPoser's rotateShoulderUp). Its MIT notice is in NOTICE. `tools/vrarmik_check.py` is an independent Python copy of its steps that checks the port against the game's own numbers. |
| **jbusfield** | [SH2_UEVR](https://github.com/jbusfield/SH2_UEVR) (MIT) | Studied for 0.1.12's elbow: from a natural place, swung by 0.35 of the wrist's turn (75 degrees of it at most) and eased; its twist bones taking a share of the wrist's bend (tried, and left off: Heather's twist bone sits near her elbow, not at her wrist). Ideas only, no code. |
| Also studied for 0.1.12's arms and hands | [SHF_UEVR](https://github.com/letmein-vr/SHF_UEVR) (MIT, letmein), [FRIK](https://github.com/rollingrock/Fallout-4-VR-Body) (GPL-3), [ROCK](https://github.com/brunocatani/ROCK) (GPL-3.0, Bruno Catani), [godot-xr-tools](https://github.com/GodotVR/godot-xr-tools) (MIT, Bastiaan Olij), [ozz-animation](https://github.com/guillaumeblanc/ozz-animation) (MIT), [Doom3Quest](https://github.com/Team-Beef-Studios/Doom3Quest) (GPL-3), [DOOM-3-BFG-VR](https://github.com/CarlKenner/DOOM-3-BFG-VR) (GPL-3) | Ideas only, no code: the two-handed weapon's turn as FRIK and ROCK turn it (the shortest turn of the weapon onto the line between the hands, about the main hand's grip, the roll from the main hand), which ours already was; ROCK's and godot-xr-tools' second hand held on the weapon every frame (0.1.12's second hand no longer trails its grip); FRIK's elbow pole from the hand, kept from spinning on a straight arm; godot-xr-tools' holding hand's fingers; BONELAB's way (a hand stops at the body's reach, the weapon held back with it), as 0.1.11 already did. |
| Our Ratchet & Clank and Jak and Daxter Quest VR ports | The headset layer (OpenXR, the pointer, the rig, haptics) and the launcher | Reused and adapted here. |

Silent Hill 3 is © Konami. This is an unofficial fan project; it includes no game files: it runs your own copy of
the PC game.

## About the projects without a license

sh3-nx, the PC VR mod and the Android port carry no license file. The owner of this project decided, on 2026-11-24,
to build directly on their code and credit every author here, in NOTICE and in the release notes.

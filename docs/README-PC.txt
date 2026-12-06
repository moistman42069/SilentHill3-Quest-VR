Silent Hill 3 Quest VR - PC VR (Windows, OpenXR)
================================================

The same game and VR as the Quest release, on a Windows PC with a PC VR headset: SteamVR (Index, Vive, Pico, Quest
over Link, Air Link, Virtual Desktop or Steam Link, and others) or any OpenXR runtime with OpenGL. Your own copy of
Silent Hill 3 for the PC is needed; this download has no game files.

What you need
- Windows 10 or 11, 64-bit.
- Silent Hill 3 for the PC installed (the folder with sh3.exe and the "data" folder). The same copies the Quest
  release takes work here.
- SteamVR (or your headset's PC app, set as the OpenXR runtime). A runtime without OpenGL (Windows Mixed Reality's
  own) gives way to SteamVR's by itself when SteamVR is installed.
- A graphics driver that makes OpenGL ES 3.2 contexts with GL_OVR_multiview2, as the Quest has (NVIDIA's does;
  AMD's recent drivers list it). If yours does not, a box says so and the game runs flat on the monitor.

Start
1. Unpack this zip anywhere (its own folder, or straight into your Silent Hill 3 folder).
2. Start SteamVR (or your headset's PC app) and put the headset on.
3. Run SH3QuestVR.exe. The first time, pick your Silent Hill 3 folder (the one with sh3.exe and data); it is
   remembered in sh3vr_game_folder.txt beside SH3QuestVR.exe (delete that file to pick another). Unpacked into the
   game's folder, it starts there at once.
   You can also give the folder on the command line: SH3QuestVR.exe "C:\Games\Silent Hill 3"

Leave the black console window open while you play (it shows the log; closing it ends the game).

Controls and options
- The controls are the Quest release's (CONTROLS.md on the project page). Hold the left menu button for a second for
  the VR menu: every option is there (the Quest launcher's options, the same names).
- Settings are kept in sh3vr.ini in the game folder, the same file as on the Quest.
- Saves are the game's own, in the game folder's savedata folder, the same as the PC game's. The controllers'
  buttons are kept apart from the keyboard's (savedata\keyvr.ini), so the PC game's key settings are not changed.

If something goes wrong
- VR did not start: a box says why and the game runs flat on the monitor. Start SteamVR first, make it the OpenXR
  runtime (SteamVR's Settings, OpenXR), and start SH3QuestVR.exe again.
- The game stopped: a box says why. sh3.log, sh3-crash.log and sh3vr.ini in the game folder tell what happened; please
  attach them to a GitHub issue: https://github.com/moistman42069/SilentHill3-Quest-VR/issues

Files
- SH3QuestVR.exe: the game (statically recompiled from the PC game's own code, sh3-nx) and the VR.
- sh3.pdb: its names, so a crash report says where it stopped.
- SDL2.dll: window, sound and input (zlib License).
- openxr_loader.dll: the Khronos OpenXR loader 1.1.63 (Apache License 2.0).
- NOTICE, CREDITS.md, licenses\: the third-party notices and licenses.

Silent Hill 3 is (c) Konami. This is an unofficial fan project; it contains no Konami game files.

# Silent Hill 3 Quest VR 0.1.18

The next release after 0.1.17: **Silent Hill 3 in VR, standalone on Meta Quest** and, new in 0.1.18, **on PC VR
headsets** (Windows), running your own copy of the PC game.
An unofficial fan port, built directly on [sh3-nx](https://github.com/cutarev/sh3-nx) by cutarev (the game's own x86
code statically recompiled to C and then to ARM64, no emulator) with the findings of NotGodlikeUwU's
[Silent Hill 3 VR mod](https://github.com/NotGodlikeUwU/Silent-Hill-3-VR-Mod) for the PC, taken and refined, and the
VR layer and launcher of our Ratchet & Clank and Jak and Daxter Quest VR ports. Everyone is credited below, in
[CREDITS.md](https://github.com/moistman42069/SilentHill3-Quest-VR/blob/main/CREDITS.md) and in
[NOTICE](https://github.com/moistman42069/SilentHill3-Quest-VR/blob/main/NOTICE).

New here? Everything you need is on this page: [Which copies of the game work](#which-copies-of-silent-hill-3-work),
[Installing](#installing) and the rest below; on a PC, [Playing on a PC VR headset](#playing-on-a-pc-vr-headset-windows).
Already on 0.1.0 to 0.1.17? See [Updating](#updating-from-an-earlier-version).

## What's new in 0.1.18

0.1.18 answers a player's report (GitHub issue 4): doors and items that stopped working in fights, magazines that
were hard to grab, heavy melee weapons that barely hit, a guide dot that did not line up with the gun, and a wish for
a PC version. Everything else stays as 0.1.17 has it.

- **Doors and items work during and after a fight.** The hand holding your weapon can now open a door or take an
  item too. Before, a weapon in your hand made that hand use nothing, so with your gun still out after a fight, doors
  and items seemed to stop working. And when your hand closes while the game is still busy, right after a shot or a
  swing as Heather lowers the weapon, your hand's use is asked again for up to 2 seconds instead of being lost. Pulling
  the trigger or swinging ends it, so it never holds back a shot. A swing's attack still under way no longer turns your
  hand's use into an attack.
- **Magazines from your belt or over your shoulder.** Reach over your other hand's shoulder (the left one; the right one
  when left-handed) and squeeze the grip for a new magazine, shells or the stun gun's battery, as at the ammo pouch at
  the front of your belt. **Magazines over your shoulder** (Hands and weapons) is on to start; Ammo pouch radius sets
  how near your hand must come to either. **Grab magazines anywhere** (off to start) lets your other hand take a new
  magazine wherever it squeezes once the old one is dropped (not on the gun, a door or an item your hand is on). The
  reload hint names the belt and the shoulder.
- **Heavy weapons hit when they touch.** The steel pipe, the katana, the maul and the beam saber now hit a monster where
  they touch it in a real swing, with that weapon's own damage from the game, and a whoosh for each swing. Before,
  each swing started the game's own heavy swing: it held Heather still for over a second and hit only if the game's
  swing met the monster, so the pipe felt useless. **Heavy weapon swing animation** (Hands and weapons, off to start)
  brings the game's swing back. The knife is as it was.
- **The guide dot stays on the gun's line.** The red dot was drawn where the barrel had pointed a frame or two before
  (where the world was measured), so it trailed a moving gun. It is now drawn on the barrel's line as it is, at the
  distance measured: where the shot goes.
- **A downed monster's stomp is never taken for a weapon's swing.** Each melee weapon's attack is now known from the
  start instead of learned from your first swings (the knife's too), and a stomp is never learned as one.
- **A PC VR version** for Windows: `SH3QuestVR-0.1.18-PC.zip` below, for SteamVR, Virtual Desktop, Quest Link and other
  OpenXR runtimes. See [Playing on a PC VR headset](#playing-on-a-pc-vr-headset-windows).

### How 0.1.18 was checked

On this release's own build, on our PC test rig (a scripted headset running the very same game code):

- **Doors after a shot**: with the handgun still in her hand right after a shot, the gun hand took the door's handle
  and pulled; the game, still busy with the shot, was asked again 11 times and then opened the door.
- **Magazines**: over the left shoulder (taken 0.0 cm from the pocket), seated and reloaded; a squeeze out to the side
  took nothing (Grab magazines anywhere off); from the belt's pouch.
- **The steel pipe on a dog**: four swings hit where the pipe touched it, each with the pipe's own damage, with no game
  swing holding Heather still, and the dog died. The game counted two of them (its health 735.8, then 255.8, then
  dead); the two in between came less than a second after the hit before, and the game did not count them.
- **The guide dot** drawn on the barrel's line on every frame, where 0.1.17 drew it about 1 degree off while the gun
  moved, and up to 47 degrees off as it came up.
- **Nothing else moved**: the inventory by pointer (the same click zones and tabs as 0.1.17, no game cursor), the chest
  flashlight (taken 0.4 cm from its pocket, within 7, as 0.1.17), and every weapon held in both hands from every side,
  checked picture by picture against 0.1.17's: the arm check passes, the same pictures past the wrist's range, and no
  wrist more than 1 point apart.

**The PC VR version** ran on SteamVR with its test headset (SteamVR's null driver): the session, both eyes, the opening
movie, the title and the game in 3D. On Virtual Desktop's runtime with no headset connected it said so in a box and
ran flat. It has not been played on a PC headset yet (see [Known for now](#known-for-now)).

Not yet played on a headset: please tell us how it does.

## What came in 0.1.17

0.1.17 makes two small changes a player asked for after 0.1.16, and leaves everything else as 0.1.16 has it.

- **The chest flashlight takes less room.** Your hand now has to come within 7 cm of the flashlight on your chest to
  take it (it was 13 cm), so a hand on your gun near your chest takes the gun, not the flashlight. A new option,
  **Chest flashlight radius** (Hands and weapons, 4 to 20 cm), makes it larger if the flashlight is hard to reach.
- **No game cursor under the pointer.** The game's own mouse cursor is no longer drawn while your VR pointer is on a
  screen; the pointer's beam and dot show where you point, and a pull still picks what is under it. Before, the
  game's small cursor showed under the dot.
- **A base for the other Silent Hill ports.** [docs/PORTING-BASE.md](https://github.com/moistman42069/SilentHill3-Quest-VR/blob/main/docs/PORTING-BASE.md) and the tag `port-base` mark
  this release as the base our next Silent Hill Quest VR ports start from: what carries over as it is, what is this
  game's own, and the grips, elbows, holsters and pointer as they are here.

### How 0.1.17 was checked

> [!IMPORTANT]
> **Testers wanted.** Everything here was checked on our PC test rig, which runs the very same game code with a
> scripted headset at the Quest's own controller angle. **It has not yet been played on a headset.**
>
> - **On the rig, on the release build itself:** the inventory opened and two of its tabs picked with the pointer
>   (the game's cursor not drawn, each pull over the tab it pointed at, the tab opening); the flashlight taken off her
>   chest, pointed, switched and put back (taken 0.4 cm from it, within the 7); every weapon held right-handed in the
>   rig's poses against 0.1.16's pictures (the arm check passed; 57 pictures with a wrist past its range, as in
>   0.1.16). The APK itself was checked piece by piece against 0.1.16's.

## What came in 0.1.16

0.1.16 fixes how your other hand holds the handgun, as a player's 0.1.15 video showed it, and how her elbows hang on every two-handed hold.

- **A real two-handed pistol grip.** Your other hand on the handgun now holds it as a shooter does, and as VR games
  pose a support hand: its palm on the grip's free side, facing the grip; its fingers wrapped round the front of your
  main hand's fingers; its thumb laid forward along the frame, resting on it. Before, it kept a place fitted round your
  main fist, under the grip with the palm up, and each finger closed until it met something, so some stayed half open
  on your main hand and the rest curled into a fist on the air. Now the hand, its fingers and its thumb are posed as
  one, fitted on the rig from every side, and a left-handed player's right hand takes the same hold mirrored.
- **Both elbows in a shooter's stance on a two-handed hold, and staying put.** With both hands on any weapon her
  elbows now take the stance of a two-handed hold, as shooters teach it (the power isosceles: the support elbow down,
  the shooting elbow out) and as VR bodies pose it: her other elbow down and out, 39 degrees from straight down
  (0.1.15 turned it 60% of the way down from where the arm solver put it: 42 degrees on the handgun), and her main
  elbow turned out toward her side as far as her wrist's range lets it. Before, her main elbow went to wherever her
  wrist bent least, which on the handgun was 53 degrees in toward her body, under the gun, so in the rig's pictures
  from her eyes her forearms came up to it side by side. Now it sits 36 degrees in from straight down (the handgun's
  grip in your hand, as the Quest's controller holds it, lets it no further out), and her forearms come up to the
  gun from either side. Her main wrist bends more for it, still within its range: the handgun 84 to 89% of its range
  (0.1.15: 46 to 67%), the submachine gun 89 to 91% (48 to 49%); the steel pipe 79 to 84% (89 to 91%), the katana 70
  to 71% (83 to 85%), the beam saber 77 to 78% (75%) and the flamethrower 21 to 26% (19 to 23%); on the shotgun past
  it, as in 0.1.15 (see [Known for now](#known-for-now)). Left-handed the same, mirrored: her main elbow 31 to 33
  degrees in on the handgun (0.1.15: 34 to 44), her other elbow 35 to 36 out; her main wrist on the handgun 84 to 88%
  (0.1.15: 45 to 67%), the submachine gun 86 to 87% (47 to 49%), the steel pipe 61% (99 to 103%), the katana 72 to
  75% (102 to 103%), the maul 42 to 43% (86 to 90%), the beam saber 72 to 75% (93 to 94%) and the flamethrower 75 to
  76% (48 to 50%); on the shotgun past it, as in 0.1.15.
  Her main elbow also goes on from where it was, following the place where her wrist and forearm strain least near
  it as your hands move. Before, the arm solver took that place afresh every frame, round the whole of the elbow's
  circle, so it could jump to the other side: on the test rig, with both hands held still on the handgun, her main
  elbow moved 33 cm in all, and as the other hand took hold it swung 34 cm round its circle and back over about half
  a second. Now it moves 5 cm with your hands still and stays within 9 cm of where it was as the other hand takes
  hold (her other elbow the same, settling to its place). Turning, tipping, raising or lowering the weapon in both
  hands, her elbows go along with it, never round to the other side of their circle (on the rig, the handgun and the
  shotgun turned 45 degrees each way, tipped 30 down and 40 up, raised toward your eyes and lowered: about 5 cm in two
  frames at most). Her other elbow goes farther out only where that would bring her forearm within 18 cm of your eyes
  or her elbow into her body.
- **Hold weapons anywhere closes only on what your hand reaches.** Within 12 cm of the two-hand grip your hand takes
  this hold; farther along the gun it wraps the part it is on (the slide, the barrel) as before, but only where her palm
  comes within 1.5 cm of that part. In 0.1.15 a take behind the slide could close her hand 6 cm off the gun, on the
  air; now her hand stays open there until you take hold on the gun. The other weapons' two-hand holds are as in
  0.1.15.

### How 0.1.16 was checked

> [!IMPORTANT]
> **Testers wanted.** Everything here was checked on our PC test rig, which runs the very same game code with a
> scripted headset at the Quest's own controller angle. **It has not yet been played on a headset.**
>
> - **On the rig, on the release build itself:** the handgun held in both hands from her eyes, from above, from the
>   left and from the right, at a dozen places tried for the other hand and its thumb (her hand's wrist, knuckles,
>   thumb and fingertips read in the gun's own measure each time); every weapon held right- and left-handed in the
>   rig's poses, against 0.1.15's pictures, and from outside (above, the front, the left and the right); the
>   handgun and the shotgun turned, tipped, raised and lowered in both hands; a take behind the slide and the slide's
>   sides. Her arm check passed on every run; with both hands still on the handgun her main elbow moved 4.5 cm in all,
>   and as the other hand took hold it stayed within 9.4 cm; 57 of the right-handed pictures and 43 of the 328
>   left-handed ones had a wrist past its range (0.1.15: 57 and 66).
>   The APK itself was checked piece by piece against 0.1.15's.

## What came in 0.1.15

0.1.15 fixes what a player's 0.1.14 video showed with both hands on the handgun, and keeps the grip options simple.

- **Your other hand grips the weapon, never the air.** Within 12 cm of a weapon's two-hand grip it snaps onto that
  grip; farther along, only onto a part it can close round (a barrel, a pump, a shaft); anywhere else it takes
  nothing. In 0.1.14, with Two-hand grip spot left on Adjust, every take moved the handgun's grip spot to wherever the
  hand closed, 4 to 9 cm off the gun, and her hand was drawn closed on the air there. A saved spot where no part of
  the weapon lies now takes the natural grip.
- **Only Hold weapons anywhere is on.** Updating clears every weapon's saved Two-hand grip spot once and sets that row
  back to As saved. Its Adjust is now **Adjust once**: it sets the spot where your hand takes hold (on a part of the
  weapon, or the natural grip where there is none under your hand) and then turns itself off.
- **Her other arm's elbow hangs lower.** With both hands on a weapon her other elbow sat out level with her shoulder
  (VRArmIK turns it out as her hand wraps round the main fist, and the wrist's guard kept it to the side), so her
  forearm crossed the view from far out at her side. It now turns down and a little out, as a two-handed hold's elbow
  hangs, 60% of the way from where it was (less where that would bring her forearm within 18 cm of the eyes or her
  elbow into her body).

### How 0.1.15 was checked

> [!IMPORTANT]
> **Testers wanted.** Everything here was checked on our PC test rig, which runs the very same game code with a
> scripted headset at the Quest's own controller angle. **It has not yet been played on a headset.**
>
> - **On the rig, on the release build itself:** the handgun with a saved Two-hand grip spot in the air (one a
>   headset saved: 3 cm right, 5 up and 5 back of its grip) and the row on Adjust once: the natural grip drawn, the hand 16 cm ahead in the air
>   taking nothing, Adjust's take saved as the natural grip and the row back to As saved; the update step (every
>   weapon's spot cleared once); every weapon's other hand 16 cm ahead of its two-hand grip, 14 cm behind it and 8 cm
>   ahead; every weapon held right- and left-handed in the rig's poses; each two-handed weapon's let-go; against
>   0.1.14's and 0.1.13's pictures. The arm check passed over every frame of those runs: bones keep their length,
>   the elbow stays within 1.1 mm of where it should be, and the largest turn of the arm in one frame was 17 degrees.
>   The pictures that changed are the two-handed holds, her other forearm now rising to the grip from below. The APK
>   itself was checked piece by piece against 0.1.14's.

## What came in 0.1.14

0.1.14 fixes three things in a player's 0.1.13 video: the free thumb, the second hand floating onto the grip, and the
elbow snapping round.

- **Her free thumb bends as a thumb does.** With your thumb on the stick or a button it folds in along her palm, and
  closing your hand tucks it over her fingers. 0.1.13 and before turned all three of its joints about the axis that
  is a finger's bend but a thumb's sideways sweep, so whenever your thumb touched the controller it stood out to the
  side, hooked. Now it flexes toward her palm, closing by how far her fingers close, from about half of the wrap it
  takes round a weapon's grip with the hand open to all of it in a fist. Lift your thumb for a thumbs up, as before.
  On a weapon, on a reload's magazine or shell, or stopped by the world, it rests as before.
- **The second hand grips at once.** Your other hand now goes onto a weapon's grip in about a twentieth of a second,
  where it eased on over a fifth, and lets go in about a thirteenth, where it slid off over a third. It no longer
  floats onto and off the grip.
- **Her elbow no longer snaps round.** Her elbow followed its place each frame with nothing to smooth it, and could go
  round its circle 15 degrees a frame (over 1000 degrees a second). It now eases there over about 30 ms and goes round
  at most 8 degrees a frame (576 a second, an arm's own quick swing). The turn VRArmIK gives the elbow for your hand's
  roll read the roll within half a turn either way. So a hand rolled past half a turn took that turn from 75 degrees
  one way to 35 the other at once, and the elbow swung 110 degrees round. It is now followed from frame to frame and
  held at the half turn.

### How 0.1.14 was checked

> [!IMPORTANT]
> **Testers wanted.** Everything here was checked on our PC test rig, which runs the very same game code with a
> scripted headset at the Quest's own controller angle. **It has not yet been played on a headset.**
>
> - **On the rig, on the release build itself:** both free hands with the thumb on the controller and off it, the
>   grip open, half closed and closed, from three sides, against 0.1.13's pictures; every weapon held right- and
>   left-handed in the rig's poses, each two-handed weapon's let-go and the reload, against 0.1.13's pictures.
>   The arm check passed over every frame of those runs: bones keep their length, the elbow stays within 0.7 mm of
>   where it should be, and the largest turn of the arm in one frame was 17 degrees (the elbow's sudden flip is
>   gone). Most pictures differ from 0.1.13's by under 1%; the free thumb's pictures are the ones that changed. On the
>   rig the next weapon's swap sometimes lands a few frames before the last picture of a weapon, which then shows the
>   hand empty: that is the rig's timing, not the game. The APK itself was checked piece by piece against 0.1.13's.

## What came in 0.1.13

0.1.13 makes **Hold weapons anywhere** the default, with a better sense of where to take hold, and counts a straight
arm near the eyes for what it is.

- **Hold weapons anywhere, on to start.** Your other hand takes hold of a weapon where you grip it: along a gun's
  barrel or pump, or up a melee weapon's shaft, wrapped round that part. It is on to start, and turned on once as you
  update (turn it off in Options or the VR menu, Hands and weapons). With it on, 0.1.12 took the weapon's two-hand grip
  only within 6 cm of it. A hand 6 to 12 cm off, where the switch off takes the grip, often took nothing: on the rig,
  the handgun, the submachine gun, the katana and the beam saber with the hand 9 cm ahead of their grips or 8 cm
  behind. It could also close her hand on the air before a gun's muzzle, lay it flat under the flamethrower's box of a
  body, or lay it on her own main hand. Now within 12 cm of the two-hand grip your hand takes that grip, as with the
  switch off. Farther out it takes only a part her fist closes round (3.5 cm round at most), never one by her main hand
  (within 8 cm of its grip), and only where her hand can be laid on it; elsewhere it takes nothing, as with the switch
  off. The one-handed grips are as in 0.1.12.
- **Her arm checks: an arm all but straight.** The game checks her arms as it draws them (0.1.12). On 0.1.12's let-go
  run on the rig it failed for 7 frames. Her left arm was straight, past her reach, as the rig moved her hand onto the
  shotgun's pump. Its forearm passed 15.9 cm from the eyes, just inside where her arm starts to fade, and the best place
  for her elbow round its circle (1.2 cm round) kept it only 16.2 cm off. Such an arm has no elbow to move, so within a
  centimetre of its best it is now counted apart, as a pose her arm cannot take. Nothing drawn changes.

### How 0.1.13 was checked

> [!IMPORTANT]
> **Testers wanted.** Everything here was checked on our PC test rig, which runs the very same game code with a
> scripted headset at the Quest's own controller angle. **It has not yet been played on a headset.**
>
> - **On the rig, on the release build itself:** every two-handed weapon's other hand taking hold 16 cm ahead of its
>   two-hand grip, 14 cm behind it and 8 cm ahead, each from the eyes and from both sides; the holsters with and
>   without the wait; the Weapon in hand rows, right- and left-handed; the melee weapons' swings; each two-handed
>   weapon's let-go; and the reload. Every weapon held right- and left-handed in the rig's poses was checked against
>   0.1.12's pictures on the build before (the same grip code, less the two limits that keep her hand off the air
>   before a muzzle and off the flamethrower's body). The checks this change does not reach (her body, her shadow, the
>   mirror, third person, her footsteps and the rest) stand from 0.1.12. Every picture was checked whole. Her arms passed the game's own checks in all 13 runs on the release build (18,000 frames), the let-go run's 7 frames of an all but straight arm counted apart.
>   The APK itself was checked piece by piece against 0.1.12's.

## What came in 0.1.12

0.1.12 builds on 0.1.11: ladders that climb in first person, Smoother frames without warping by walls, a 2D
cutscenes switch, a new arm for Heather (VRArmIK's, with her wrist kept within a real wrist's range) that is never
stretched, her thumb round every gun's grip, the second hand turned on its grip with its fingers closed round what
they hold, the two-handed guns held where Heather holds them in the game (the flamethrower from the hip), no more
lock after a stomp, and her footsteps in both ears. Her arms are now also checked by the game itself every frame
(see [How 0.1.12 was checked](#how-0112-was-checked)).

- **Ladders climb in first person.** A player on 0.1.11 used the ladder by the coat hook, and Heather hung on it for
  good, so the game could only be left from its menu. Their log showed why. On a ladder the game climbs a rung only
  while the left stick is pushed up or down (past 40% of its throw). In first person VR gave the game no stick during
  any of the game's own moves, since 0.1.8, so that a walk could never cut a pick-up's bend short. On a ladder the
  stick now goes to the game, as on the PC: forward climbs up, back climbs down. Her other moves (an item's pick-up,
  the game's reload) are as before; the game reads no stick in them. A hint says so the first time she is on a ladder
  (it is on the Hints page too), and the log notes each ladder and how far the stick was pushed on it.
- **Smoother frames (AppSW) without warping by walls.** A Quest 3 player saw "weird distortion" in places with
  Smoother frames on, gone with it off. The headset makes every other frame from the last one and how each pixel
  moves. To keep Heather's own body still in those frames, everything within a metre of your eyes was given no
  motion, walls, crates and door frames too. So walking or turning by them, the near thing stood still while the world
  past it moved: a warped seam about a metre out. Her own body is now told by the mark the game's draws of her leave in
  the picture (her body and the weapon in her hand, the same mark her shadow and the hands' wall test use), with 15 cm
  round each controller for anything held. Everything else near you moves with the world. The same player's white
  specks on the floor with Smoother frames on are not explained yet (see [Known for now](#known-for-now)).
- **2D cutscenes, as a switch.** A new switch, **2D cutscenes** (Options, View, and the VR menu), plays every cutscene
  flat on a big screen before you, whatever the Cutscenes row says, and the row's choice comes back when it is off.
  In a cutscene, click the right stick to switch it on or off there and then; a short buzz says it took, and it is
  saved as the switch is. It is off to start, so cutscenes are as before. (The game's movies are on the screen
  either way, and both sticks clicked together still recentre.)
- **A new arm: her elbow where a real arm puts it, her wrist within its range.** Players' headset videos of 0.1.11
  showed the back of her hand bent hard at the wrist, with the handgun tipped up near the face, and her forearm across
  the face when the gun was brought in close. Her elbow came from a fixed guess off the controller's angle, and nothing
  weighed how far that left her wrist bent. Her wrist's skin is shared between her hand and her forearm, so a sharp
  bend pulls it flat. Heather's arm is now VRArmIK's (MIT, Mathias Parger and others, built from a study of what
  players find natural in VR), ported to the game and checked number for number against its own code. It places her
  elbow from where your hand is and how it is turned, and turns her collar toward a far or raised hand. On top of it
  her wrist and forearm keep within a real arm's range (the wrist 80 degrees toward the palm, 70 back, 20 toward the
  thumb and 30 toward the little finger; the forearm's turn 80 each way). Where VRArmIK's elbow would take her wrist
  further, her elbow goes round the line from her shoulder to her hand to where her wrist strains least. It never goes
  into your eyes or her body, never rises over her shoulder higher than her hand, and never turns her forearm's skin
  over. It goes round over a few frames, never in a jump, and the way round that keeps her arm out of your eyes. On the
  test rig, holding the handgun in every pose of the players' videos, her wrist now bends (degrees, and in brackets how
  far into its range; 0.1.11's elbow on the same build and the same poses):

  | Pose | 0.1.11 | 0.1.12 |
  |---|---|---|
  | Rolled left 90 degrees | 27 (93%) | 27 (33%) |
  | Tipped down 40 degrees | 43 (142%) | 29 (65%) |
  | Held close | 34 (112%) | 28 (95%) |
  | Close in, turned left 40 degrees | 30 (99%) | 24 (34%) |
  | Rolled left 60 degrees | 15 (45%) | 17 (22%) |
  | Close in, rolled left 70 degrees | 21 (65%) | 16 (53%) |
  | Rolled right 60 degrees | 18 (28%) | 22 (34%) |
  | Held level, straight ahead | 11 (18%) | 17 (43%) |
  | Held far out | 17 (51%) | 21 (59%) |
  | Turned right 45 degrees | 46 (68%) | 50 (87%) |
  | Turned left 45 degrees | 27 (69%) | 32 (100%) |
  | Close in, tipped up 60 degrees | 45 (213%) | 45 (223%) |
  | Tipped up 45 degrees | 56 (276%) | 61 (306%) |
  | Tipped up 45, rolled left 45 | 39 (167%) | 47 (222%) |
  | Tipped up 45, rolled right 45 | 64 (310%) | 70 (350%) |
  | Tipped up 80 degrees | 84 (420%) | 94 (513%) |

  In every pose but the last five her wrist is now within its range (turned left 45, right at its edge), where
  0.1.11's elbow took it past its range tipped down and held close too. Where both keep it within, 0.1.11's elbow
  sometimes bent it a little less (held level, say). (A wrist's range is wider toward the palm than to the side, so
  the same degrees can be less of its range, as rolled left 90.)
  Tipped well up, no place of her elbow keeps her wrist within its range: your hand is turned further than hers can
  turn from her shoulder, so her wrist bends as little as her arm allows (the log notes each such pose, "past its
  range on the least strained elbow"). There 0.1.11's elbow bent it up to 10 degrees less. Its shoulder came from the
  game's animation of her stance, where VRArmIK's starts from her rest pose every frame (as FRIK, the Fallout 4 VR
  body mod, does), so that no hit she takes and no stance of the game moves the arm you hold.
- **No more stretched arms.** To reach a controller past her reach, her arm used to grow up to 12% longer. Now her
  arm keeps its own length. Her collar turns forward and up toward a far or raised hand, or toward a two-handed
  weapon's second grip, as a shoulder does (VRArmIK's own shoulder, up to 33 degrees each way). Past that her hand
  stays at the end of her arm, the gun with it (as 0.1.11 already held it), and the log says so.
- **Her arms never flip.** When your hand turned past where her forearm can turn, or a monster's hit turned her body
  under a still hand, her forearm's skin could turn over in one frame and her upper arm could roll round at once.
  Each now turns over a few frames, a straight arm's roll too, and where her arm's roll and her forearm's twist go
  the same way round at once, the twist waits, so no bone of her forearm turns more than 20 degrees a frame (on the
  rig, her free arm held straight past her reach as the game bent her to pick something up had turned 32 in a
  frame). With your hand held still her elbow stays where it is, even while a monster's hit throws her body about.
  And when a controller is found again after losing tracking, her hand in a new place at once, her arm is set there
  at once instead of swinging round after it.
- **Her hand where the game's own hand holds each gun.** The game draws its own gun hand as one rigid piece, and the
  handgun, the submachine gun and the flamethrower were all modelled round the same place for it. Our hand on each
  gun was placed by its grip point (the middle of your fist round the controller) on the middle of the gun's grip.
  On her model that point lies 4.5 cm behind and 3 cm under her index knuckle, so her fist closed on the air in front
  of the grip, her fingers straight out past it. Now each gun's hand is placed by her index knuckle, at the knuckles
  of the game's own hand on that gun, turned so that her wrist sits behind the grip: her fingers close round the front
  of the grip and her index lies on the trigger. On the shotgun her knuckle sits lower, on the stock's wrist, with her
  middle, ring and little fingers under the trigger guard; higher up, at the game's own place, her index lay in the
  receiver and her wrist bent 158 to 303% of its range. On the handgun the grip runs 15 degrees slantwise across her
  palm, as a grip does from the web of the hand to its heel; at 20 her wrist bent past its range with the gun turned
  45 degrees either way in the players' poses. On the flamethrower, whose model has no trigger, her index
  lies along the frame under it. Her model's palm is one rigid piece that cannot cup a grip as a real palm does. At
  these places its skin lies a few millimetres inside the grip, hidden there in every picture, while her knuckles,
  fingers and thumb are clear of it. Moving her hand out to clear it lifted her knuckles off the grip and her index
  off the trigger, so the palm keeps its place.
- **Her hand on each weapon pointing as yours does.** With the new arm, her main wrist still bent past its range
  toward the little finger on many weapons in the rig's pictures (in 74 of its 154 pictures of her main hand
  right-handed, 75 left-handed). The hand drawn on each weapon pointed square across the handle, where a real hand
  round a handle points along the controller's aim, about 30 degrees off on the Quest. So no place of her elbow could
  line her forearm up with it. The stun gun's and the melee weapons' main hands are now turned on their grips toward
  the aim as far as her whole hand stays out of the weapon: the stun gun's 24 degrees and the knife's 15, with the
  maul and the beam saber placed again with her wrist weighed as her arm will draw it. Left-handed, each is the
  right-handed hold mirrored and turned further where her hand still stays out of the weapon: the knife 12 degrees
  further, the steel pipe 4, the katana 8 and the beam saber 16. Her body keeps the game's right-handed stance, so a
  left hand turned only as far as the right reaches less far round. Her other hand's holds on those weapons were
  placed again to match, and her left arm settles as her right one does, mirrored: the middle of its forearm's turn
  and the way its elbow bends are learned from the game's animation of her right arm, not her off arm. As with each
  arm's own, her left arm takes them on only while your left hand moves, so a still hand keeps a still elbow. (On the
  rig her left elbow first moved a centimetre with the shotgun shouldered and her hand still, as the right arm's
  middle went on being learned while her right hand worked the pump.) The rig's
  pictures now hold 164 poses of her main hand each way. Her main wrist bends past its range in 9 of them
  right-handed and 21 left-handed: right-handed, 6 with the shotgun in both hands (150 to 200% of its range), 2
  with it turned left in one hand, the trigger pulled (109 and 126%), and 1 with the submachine gun's trigger fully
  pulled (105%); left-handed, 6 with the shotgun in both hands (192 to 233%), all 14 of the katana's just past (101 to
  103%) and 1 with the submachine gun's trigger fully pulled (104%); see [Known for now](#known-for-now). Your free hand,
  holding nothing, is drawn pointing as your hand does too, no longer bent back at the wrist.
- **Her thumb round the grip.** On 0.1.11 her thumb lay along the gun's frame. Its model could only bend a little at
  its root, and every bent try met the frame. Her thumb is now a chain of joints like a real one. Its root turns
  toward the palm, out from it and round (as a thumb's base joint does), and its two outer joints bend, each within a
  real thumb's range. On each weapon one search lays it, as her hand takes the weapon: 134 ways for its root, each
  closed until the thumb rests on the weapon or on her fingers, never in either, and none pushing the skin round its
  root deeper into the weapon than her palm already lies. The search is split over frames, a quarter of a millisecond
  a frame on the PC rig, so taking a weapon costs the headset no frame; meanwhile the root that weapon's last search
  chose is shown, closed onto it. It is made again once her fingers stop closing, and after that only if the thumb no
  longer rests. Its place is found against her trigger finger fully pulled, so it stays put through a pull. Her thumb
  now wraps round the grip of every weapon, right- and left-handed, resting on the grip itself or on her fingers
  closed round it (on the shotgun and the submachine gun on her fingers, on the handgun, the stun gun and the
  flamethrower on the grip).
- **The second hand closes its fingers.** Under the handgun, her other hand's ring and little fingers stood
  1.6 cm off, straight. They could only close with all three joints together, and from where they were, every way in
  touched first. Each finger of the second hand now closes as a hand closes round what it holds: a joint can open
  first to lift the fingertip over an edge, a finger that meets nothing closes all the way, and one that meets the
  weapon or her other hand rests on it joint by joint. Her main hand's fingers close round each grip the same way,
  knuckle first. A finger closes only as far as all of its skin, as drawn, stays out of the weapon and her other
  hand.
- **A weapon's first draw, her hand round the weapon itself.** Her fingers and thumb close on each weapon's own
  shape, built from the weapon as the game draws it. On 0.1.11 that shape was built only 36 frames (a third to half a
  second) into a weapon's first draw of each game, and until then her hand closed round a rough stand-in fatter than
  the weapon. On the rig her hand as drawn lay 1 to 15 mm in the weapon itself on those frames, on every weapon. Now
  each weapon's shape is built from the game's first frame drawing it in her hand and kept in the game's folder
  (`sh3quest_shapes.bin`), along with where the game's own hand holds it (`sh3quest_grips.bin`). From then on, in
  every game, it is ready before you draw it. On a weapon's very first draw ever, the weapon is held back, not drawn,
  until its shape is built (a tenth to two fifths of a second on the rig; never longer than a second and a half). Her
  hand opens as you hold yours, and closes round the weapon once it shows. Deleting the two files only means each
  weapon is built again on its next draw.
- **The second hand takes hold cleanly.** As her other hand took a two-handed weapon's second grip, its fingers eased
  from the free hand's fist through the weapon to where they meet it. On the rig her knuckles and thumb were up to
  22 mm in, for up to 15 frames. Now each finger goes straight to where it meets the grip, then closes. Where easing
  on would take her palm, or any of her hand as it is drawn, into the weapon (or the grip is past her arm's reach,
  your arms longer than hers), her hand goes onto the grip at once, fingers and thumb round it. (On the rig the
  left-handed beam saber's other hand eased round onto the hilt with its thumb up to 18 mm inside it for 6 frames:
  its palm alone read clear. It now goes on at once, as every other take there does.) A thumb never eases further into the weapon than it is:
  letting go with the hand still on the grip, it stays where it was until its way off is clear. A weapon's second
  grip is taken once the weapon has been in her main hand 8 frames (a tenth of a second at most), not while her main
  hand's fingers are still closing round it from the last weapon's grip (on the rig the submachine gun, drawn with
  her other hand on the shotgun's pump, took its grip 8 to 15 mm into it). As her hand takes a gun, her trigger
  finger goes onto the trigger at once, not easing through the trigger guard from the last weapon's curl.
- **The second hand turns on its grip.** On 0.1.11 the second hand sat on each weapon at one fixed turn, fitted to the
  game's own stances. With your hands held any other way its wrist bent hard: with the weapon raised to your eyes on
  the rig, 103 degrees on the handgun, 80 on the shotgun, 53 on the submachine gun, 77 on the steel pipe, 72 on the
  katana, 33 on the maul, 111 on the beam saber and 78 on the flamethrower (right-handed). A hand on a handle can
  turn round it and hold it slanted across the palm (Napier's power grip). Now the second hand does both, within what
  each grip allows, to where its wrist strains least. It turns only where every finger still closes round the grip as
  it does at the fitted hold and her whole hand, drawn there, stays out of the weapon and her other hand. It gets
  there smoothly, never in a snap, and only along a way where every turn holds the same. Where a turn moves where
  its thumb rests, from round the grip to beside it say, the thumb goes there at once, never easing through the
  weapon on the way (on the rig, its hand turned to and fro on the steel pipe: without this, up to 16.7 mm into it;
  now it never eases into it, and in every picture both thumbs are clear of it). Her main hand's thumb does the
  same. While your hands stay put it stays put too: settled within her wrist's range it stays; settled past it, it moves on once at most, to the turn that reads easiest from
  there, and never back to a turn it has left, so it never swings back and forth between two (on the rig, with the
  hands still after the take, the katana's second hand went between two turns past the range and back, its wrist at
  156% of its range for a moment, and the left-handed handgun's three times; kept from moving on at all, the
  left-handed handgun's stayed where it first took hold, 228% at your eyes, where the turn it moves on to is 203%). As
  your hands move, every turn is read afresh, and with every turn past her wrist's range it goes to the one that
  reads least past it. Which turns hold on each weapon was worked out once on our test rig, so the headset spends no
  time on it while you play. Raised to your eyes on the rig its wrist now bends 60 degrees on the handgun, 31 on the
  shotgun, 38 on the submachine gun, 46 on the steel pipe, 68 on the katana, 40 on the maul, 49 on the beam saber and
  77 on the flamethrower; left-handed 51, 27, 27, 9, 25, 9, 31 and 58 (0.1.11: 79, 80, 70, 57, 52, 64, 81 and 80).
  Where it bends more than on 0.1.11 (the maul right-handed, 40 against 33), see
  [Known for now](#known-for-now).
- **Both hands on a two-handed gun, even past her reach.** When a two-handed gun's second grip is further than her
  other arm reaches (your arms longer than Heather's, say), three things now bring her hand to it, in turn. Her collar
  turns forward toward the grip, as a shoulder does reaching (VRArmIK's own collar turn, up to 33 degrees). On the
  shotgun her hand slides back along the pump as far as the pump has room, about 4.5 cm, never off the pump, so it
  still works it. What is still lacking moves the gun back toward her, both hands with it, as 0.1.11 did, but never
  bringing your main hand nearer her eyes than it is at your controller (or 30 cm): where straight back would, the gun
  goes round her eyes instead, to the nearest place where her hand still takes hold. With the new arm, held straight
  back, the shotgun came into her face and folded her main wrist right over (88 to 118 degrees in the rig's poses);
  now it bends 52 degrees right-handed and 57 left-handed (0.1.11: 70 to 91). The gun moves 20 cm at most; past that
  her other hand stays at her arm's end, just short of the grip, and the log says so.
- **The beam saber's two hands apart.** With her main hand's fingers closing knuckle first (above), they close
  further round the beam saber's hilt, and at 0.1.11's place her other hand took her main ring finger 2.6 cm into its
  palm; the other hand's thumb could also rest inside her main hand. Her other hand now holds the hilt 3 cm further
  toward its end, just below her main hand, turned on its grip as above, and its thumb rests out of her main hand as
  it is drawn, not just out of a simpler stand-in for it. With the beam saber held in each weapon's stance on the
  rig, the hands stay apart (9.4 mm at the least), no finger or thumb is in the hilt (only her main palm, 1.5 mm,
  hidden inside her fist), and the other wrist bends 34 to 45 degrees, within its range (0.1.11: 111 at her eyes).
- **The two-handed guns held where Heather holds them.** In the game Heather fires the flamethrower from the hip in
  both hands, her left hand under its body just ahead of the tank. 0.1.11 had her other hand at the end of the
  nozzle, and its notes wrongly said she holds it "like a pistol". Now her other hand is just ahead of the tank, as
  the game holds it, 5.6 cm further back than before. The shotgun's pump hand moved nearly 4 cm back, from the pump's
  middle to its rear half, as in the game. Both were fitted again to her hand as drawn, right- and left-handed. The
  submachine gun's, the handgun's and the melee weapons' two-handed holds already matched the game's own and are
  unchanged.
- **No snap as your hands come together.** The gun's turn toward the second hand was dropped at once when your hands
  came within 8 cm of each other, so the gun snapped as you crossed your arms or brought one hand onto the other. It
  now eases out between 8 and 6 cm.
- **No lock after a stomp.** A player told us that after rapid fire they began to glide forward wherever they aimed,
  could not open doors, and monsters ignored them. Their logs, on 0.1.9 and 0.1.11, showed stomps on a downed monster
  with the stick held and Sprint on; for the rest of the run there was no hit, no action button and no door. While VR
  walked Heather, it set her walking speed in the game in almost every state, and the game times her animation from
  that speed. So the stomp's animation never reached its end, and the game waited on it for good. Now VR walks and
  turns her only in the states in which the game itself walks her. It clears its walk as soon as she starts anything
  else, and only a walk it set itself, so the game's own walking (third person included) is left alone. If one of
  her actions ever lasts 6 seconds with VR's walk still in it, VR clears it and the log says so. A quick gun raise
  (the trigger pulled with the gun lowered) now speeds only the raise and the shot, not her walk or run.
- **Footsteps in both ears.** A player heard her footsteps in the left ear only. With Spatial sound on, the sounds
  are heard from your eyes. The game sets a sound's left and right by its direction across the floor alone, and her
  footsteps are right under you: from your eyes, a few centimetres to one side of them is "fully to that side" across
  the floor. Now a sound's left and right come from its whole direction from your head. A step at her feet is heard
  in both ears alike, and a sound out to one side still comes from that side.

Your saves, options and the copied game are kept when you update. 0.1.12 adds two options, both off to start:
**2D cutscenes** (Options, View, and the VR menu; above), and, meant for testing, **Grip debug lines** (Options, Hands
and weapons, and the VR menu), which draws over the picture where each hand is aimed on the weapon, her arm's bones,
the circle her elbow moves on and where it was placed, and her wrist's bend (green easy, yellow far, red past its
range). They change no other option.

### How 0.1.12 was checked

> [!IMPORTANT]
> **Testers wanted.** Everything here was checked on our PC test rig, which runs the very same game code with a
> scripted headset, now at the Quest's own controller angle. **It has not yet been played on a headset.**
>
> - **On the rig:** every weapon held one- and two-handed, right- and left-handed, from her eyes, looking down, close
>   and from the side (the thumb, the second hand's fingers, the flamethrower's and shotgun's other hands, the
>   wrist, the forearm near the face); the game's own two-handed stances seen in third person, to match; the stomp
>   from the player's logs (a monster downed, stomped with the stick held and Sprint on, then walking, firing and the
>   action button); rapid fire walking and running; her footsteps with your head to either side; the door by hand;
>   every gun's manual reload; the holsters; the Weapon in hand and Two-hand grip spot rows; the handgun in the
>   players' poses as a 160 cm and as a 198 cm player; her body crouched, reaching far and past her reach; every
>   melee weapon's swings; the second hand let go of each two-handed weapon; each weapon's first draw in a first game
>   and a later one, and every frame of each second grip's take and let-go read against the weapon; her shadow and
>   the restroom's mirror; a scene's switch to her eyes and the recentre. On the release build itself: every weapon
>   held, right- and left-handed, the two-handed grips, the second hand let go, the first draws, the reload, the
>   door, the ladder, walking and the scene's switch (its last change, how her thumb's grip is shown, reaches only
>   the hands on a weapon); the rest on the builds of 0.1.12 before it. Every picture was checked whole. The APK
>   itself was checked piece by piece against 0.1.11's.
> - **Checked by the game itself:** each frame her arms are drawn, it checks them: every bone's numbers sound and
>   every arm and finger bone at its own length (no stretching); no arm bone turning over 25 degrees in a frame while
>   your hand is still; and, with your hand held still, her hand on the controller within 5 mm and 3 degrees and her
>   elbow staying where it settled. On the release build's 16 runs that draw her arms (33,500 frames checked): every
>   bone at its length within 0.03%, no arm bone turning over 22 degrees in a frame, and with your hand still her hand
>   within 0.0 mm and 0.0 degrees of the controller and her elbow within 0.9 mm of where it settled. Once, for 7 frames,
>   her left forearm came 15.9 cm from the eyes, just inside where her arm starts to fade: her arm straight, past her
>   reach, as the rig moved her hand to the shotgun's pump, where no place of her elbow kept it over 16.2 cm off. Poses
>   her arm cannot take are counted apart, as such. `tools/ik_check.py` reads these lines from any log, a player's report too.
> - **Only a headset can show:** how the new elbow and thumb feel in your hands, and the footsteps' sound in
>   headphones (the rig's head never moves off her body unless a test moves it). If anything looks or sounds wrong,
>   please send the launcher's report with an issue (see [When something goes wrong](#when-something-goes-wrong)).

What 0.1.12's arms are built on: VRArmIK (MIT, Mathias Parger; Parger, Mueller, Schmalstieg and Steinberger, "Human
Upper-Body Inverse Kinematics for Increased Embodiment in Consumer-Grade Virtual Reality", VRST 2018) is now Heather's
arm, its elbow and collar ported to C++ and checked number for number against its own code (`tools/vrarmik_check.py`
runs the same steps in Python on the game's log). Her wrist's range on top of it comes from published work, not from
numbers of our own: each place of her elbow round its circle weighed as a reach posture is, by least discomfort
(Jung, Kee and Chung, "Upper body reach posture prediction for ergonomic evaluation models", International Journal of
Industrial Ergonomics 16, 1995), her wrist by the standard joint-limit cost of redundant IK (Zghal, Dubey and Euler,
"Efficient gradient projection optimization for manipulators with multiple degrees of redundancy", IEEE ICRA 1990)
against its range from the American Academy of Orthopaedic Surgeons' norms (Greene and Heckman, "The Clinical
Measurement of Joint Motion", 1994: toward the palm 80 degrees, back 70, toward the thumb 20, toward the little finger
30), a place within that range always taken before one past it; the elbow's circle round the line from shoulder
to hand as IK limits a joint (Tolani, Goswami and Badler, Graphical Models 2000); and the second hand's two turns on
its grip from Napier ("The prehensile movements of the human hand", 1956). Studied too (ideas only, no code copied):
SH2_UEVR (MIT, jbusfield), its elbow kept to a natural place and swung for the wrist, 75 degrees at most; its and
SHF_UEVR's (MIT, letmein) twist bones taking a share of the wrist's bend, tried and left off (her twist bone sits 4 cm
from her elbow, not at her wrist, and bent there her forearm bowed); FRIK (GPL-3), its elbow's pole from the hand;
godot-xr-tools (MIT, Bastiaan Olij) and ROCK (GPL-3, Bruno Catani), a holding hand's fingers closing and the second
hand held on the weapon each frame; ozz-animation (MIT), Doom3Quest and DOOM-3-BFG-VR (GPL-3). Where Heather's hands
go came from the game itself: its own two-handed stances, seen in third person, and a PC playthrough.

For developers, on the PC test rig: `SH3_GRIP_DEBUG=1` draws the grip debug view in the pictures (the controllers,
the weapon's frame, the hands' targets, the arms and the elbow's pole, the weapon's and hands' collision shapes, and
the final bones' axes); the play log's "at its most ... the controller for the PC rig" line gives the worst wrist pose
of each minute as the rig's own script numbers, so a player's pose can be played again on the rig
(`tools/ik_check.py --replay`).

## What came in 0.1.11

0.1.11 built on 0.1.10: the handgun held in her whole hand, the trigger finger always on the trigger, the gun kept in
her hand at full reach, a new way to move each weapon in her hand yourself (VR menu, "Weapon in hand"), holds closer to
the game's own on the melee weapons and the stun gun, the flamethrower's grip taken behind the tank, the left-handed
beam saber's second hand off her forearm, Dynamic resolution that helps where the graphics are the limit, two-handed
holds that cost less, and no lock from a weapon drawn in the middle of one of the game's own movements.

- **The handgun in her whole hand.** A player's headset video showed the handgun from behind, as you aim it: her palm
  lay on the grip's right panel with the back of the grip bare beside it, so her hand looked apart from the gun (all
  the more with her forearm hidden near your eyes). Her hand now sits 1 cm further back and 2 cm across, as a shooter
  holds one: the web of her hand round the back of the grip under the slide, her thumb along the left of the frame,
  her trigger finger on the trigger and her other fingers round the front of the grip. Checked from your eyes, raised
  to aim, from both sides, close up and looking down; left-handed the same, mirrored. Held in both hands, the second
  hand is fitted again round the new grip: it cups the first hand from below, its fingers under the first hand's,
  clear of the gun and of the other hand.
- **The trigger finger stays on the trigger.** Until now her trigger finger left the trigger whenever your finger
  rested off the controller's trigger (the controller feels your finger), lying along the frame or pointing past the
  trigger guard: on the headset that was much of the time, which the video showed. While a gun is in her hand her
  trigger finger now stays on its trigger, and still pulls it as far as you pull yours.
- **The gun stays in her hand at full reach.** The same player's log showed the controller held past her arm's reach
  over 200 times: her hand stopped at the end of her arm while the gun went on to the controller, the two apart. Now
  the gun is held back to her hand by what her arm lacks (up to 40 cm), so her hand never leaves its grip; it still
  points where your controller points.
- **Weapon in hand (new, VR menu).** Hold the left menu button for a second (the VR menu), Hands and weapons, then
  the rows after "Two-hand grip spot": they move the weapon you are holding (or have equipped) in her hand, left or
  right, down or up, back or forward (half a centimetre a step, up to 5 cm each way), with her hand staying where your
  controller is, and "Weapon angle" tilts it down or up with her hand (2 degrees a step). Each weapon keeps its own,
  saved at once (sh3quest_weapons.ini). Its shots, muzzle flash and guide dot always leave the barrel as it is drawn,
  wherever you put it. "Put this weapon back in place" and "Put every weapon back in place" undo it. Every weapon
  starts as fitted, so nothing changes until you move one. It is meant for small corrections, a step or two: her
  hand stays still while the gun moves in it, so moved a few centimetres the grip goes into her hand (you see it at
  once), and with both hands on the handgun her other hand can press into the first.
- **Holds closer to the game's own.** The game has its own models of Heather holding each weapon (the hands it draws
  in third person). They were the guide for 0.1.11, not copied exactly: how her hand is turned on each weapon and where
  it sits, with her own fingers still closing round it joint by joint as on 0.1.10. On 0.1.10 her hand on the melee
  weapons and the stun gun was turned 20 to 40 degrees away from your real hand, her wrist bent to make up for it. Now
  her hand on the stun gun, the knife, the steel pipe and the maul (left-handed, the katana too) turns within about 10
  degrees of your real hand, the weapon sitting in it as in the game's own hand. Each was fitted again to her hand as
  the game draws it and checked as you play: none of her hand in the weapon, her forearm clear of it. Held in both
  hands, the pipe's and the maul's second hands were fitted again with them, every finger round the handle. Kept as on
  0.1.10: the shotgun's and submachine gun's holds (nothing nearer the game's own came out clearly better; the
  handgun's is above), the right-handed katana (at the game's own turn its long handle ran back through her forearm)
  and the beam saber's main hand (at the game's turn the short hilt left no room for the second hand, and left-handed
  the hilt touched her forearm in some poses).
- **The flamethrower's grip.** On 0.1.10 her hand was turned over on the flamethrower's grip (156 degrees from your
  real hand) and the gun's body went into the top of her forearm. Her hand now takes the grip behind the tank, the
  thumb up the back of the frame, her forearm clear of the gun, right- and left-handed. (These notes said "held like a
  pistol" here, which was wrong: Heather holds the flamethrower from the hip in both hands, and 0.1.11 left the second
  hand at the end of the nozzle. 0.1.12 puts it where the game holds it.)
- **The left-handed beam saber in both hands.** Her right hand ran along the lower hilt, the hilt's end 5 mm into her
  right forearm. That hand now holds the hilt below the left, its forearm across from the side and more than 2 cm
  clear of the hilt, however her arms settle as you hold it.
- **Dynamic resolution where the graphics are the limit.** A player's log at 120 Hz showed Dynamic resolution
  stepping the 3D picture down 16 times and taking each step back a second later as "the game's own work", while the
  graphics took 9 to 13 ms a frame, longer than a refresh (8.3 ms). Each step was judged by the frame's work as a
  whole, which a smaller picture does not shorten when the game's own work takes as long. Where the headset reports
  the graphics' own time (the Quest does), a step is now judged by that: if the smaller picture makes the graphics
  quicker, it stays, and the picture goes back up a step at a time once the graphics would have room at the larger
  size. Where the game's own work is the limit and the graphics have room, the picture stays as it is, as before.
- **Two-handed holds cost less.** The same log showed the second hand's fingers fitted to the grip again every frame
  while the hand moved onto or off the handgun's grip (2 to 4 ms each on the headset). While the hand moves on or
  off, its fingers now close where they meet the grip, as before 0.1.10, and wrap it joint by joint once it holds.
- **No lock from a weapon drawn mid-movement.** A player told us of twice being able to walk but not to use anything
  or open the menus. That matches two faults fixed earlier (0.1.7: a monster's grab under VR's walk; 0.1.8: an item's
  pick-up cut short), and we found one more way into it: drawing a weapon from a holster, or putting one away, called
  the game's weapon change at once, even while Heather played one of the game's own movements that an event waits on
  (bending for an item, an event's gesture, the game's own reload) or a hit reaction. That could cut the movement short
  and leave the game waiting on it for good, the action button and the menus dead. The game itself changes weapons
  only from the inventory, never then. Now a draw or a put-away waits until the movement is over (a moment; if it
  takes more than about three seconds, the weapon stays in its holster). And the log now notes any event of the
  game's that holds for 20 seconds, with Heather's state, so the launcher's report would show where the game waited:
  if it ever happens to you, please send it.

Your saves, options and the copied game are kept when you update; 0.1.11 adds the Weapon in hand rows to the VR menu
(each weapon as fitted until you move it).

> [!IMPORTANT]
> **Testers wanted.** Checked on our PC test rig, which runs the very same game code with a scripted headset: every
> weapon held one-handed and two-handed, right-handed and left-handed, from her eyes, looking down, close and from
> both sides, each against the game's own hands on the same weapon; the handgun moved in her hand each way and tilted
> with the new rows, right- and left-handed, and fired each time (the shot leaving its muzzle as drawn); the door by
> hand; every gun's manual reload; all on the release build itself, with every picture checked whole. The APK itself
> was checked piece by piece. It has **not yet been played on a headset**, and two of the changes can only show there:
> Dynamic resolution and the second hand's cost (the rig has no headset's timing). If anything goes wrong, please
> send the launcher's report with an issue (see [When something goes wrong](#when-something-goes-wrong)).

## Updating from an earlier version

- **In the launcher**: open SH3 Quest VR. The launcher checks this page when it opens (at most every 6 hours), or press
  **Check now** under **Updates**.
  1. It shows **Download and install 0.1.18**. It downloads the APK and checks it against GitHub's SHA-256 and its
     size. It also checks that the APK is SH3 Quest VR, newer than yours and signed with the same key as yours, then
     hands it to Android's installer.
  2. The first time, Android may ask you to **allow Silent Hill 3 Quest VR to install updates** (a settings screen
     opens). Allow it, come back and press **Install 0.1.18**.
  3. Confirm the update in Android's installer.

  Please tell us if the updater does not work for you.
- **Or by hand**: install `SH3QuestVR-0.1.18.apk` over your version with SideQuest or
  `adb install -r SH3QuestVR-0.1.18.apk`. Do not uninstall first: uninstalling removes the app's folder, with the copied
  game and your saves.
- Either way your copied game and saves stay as they are, with no need to choose the game folder again. Your options
  stay as you set them; 0.1.18's new ones start at their defaults (Magazines over your shoulder on, Grab magazines
  anywhere and Heavy weapon swing animation off). From 0.1.14 or earlier, every weapon's saved Two-hand grip spot is
  cleared once and that row set back to As saved (0.1.15: only Hold weapons anywhere on). From 0.1.12 or earlier, Hold weapons anywhere is turned on once (0.1.13's new default; turn it off
  again if you like). From 0.1.11 or earlier also: 0.1.12's one new option, Grip debug lines, starts off (and from
  0.1.10 or earlier, 0.1.11's
  Weapon in hand rows start with every weapon as fitted until you move it). From 0.1.9 or earlier also: 0.1.10's new
  option, Open doors by hand, starts on. From 0.1.7 or earlier also: 0.1.8's new options start at their defaults
  (Swing strength needed Normal), and because the hands sit
  differently on the guns since 0.1.8, your weapon file's moves and turns for the guns and the stun gun, and every
  Two-hand grip spot, are put back once (sizes, aims, guide dots and the melee weapons' moves are kept). From 0.1.6 or
  earlier also: Melee damage 200% and Break-free bar when grabbed on, and the old "Heather's shadow" switch is gone
  (the game's own shadow, following her body, is the one). From 0.1.5 or earlier also: every Performance option set
  to its default once (120 Hz, Render resolution 1.0x, Dynamic resolution on, Smoother frames off, Foveated rendering
  Medium, CPU and GPU boost on, Sharpening off, Show performance off, the game on three cores); from 0.1.4 or
  earlier, the ghost hands turned off once.

**No game files are included.** You need the PC release of Silent Hill 3 (2003).

## Which copies of Silent Hill 3 work

**Silent Hill 3 for Windows PC, the 2003 release**, in any edition: North American, European or Asian, on CD or DVD.
As far as we know every edition has the same `sh3.exe` build, dated 2003-09-03; the languages are in its data files.
Any of these `sh3.exe` files works:

| Your sh3.exe | 0.1.4 to 0.1.12 | 0.1.3 and earlier |
|---|---|---|
| The unprotected exe (the North American copy the port was made from) | Yes | Yes |
| As installed from the disc, copy protection and all | Yes | No ("not the release") |
| A no-CD or no-DVD exe | Yes | No |
| Changed by a fix (the SH3 PC Fix and the like) | Yes, unless it moved the game's data (the launcher says so) | No |
| Another build, or not Silent Hill 3's | No, but "Try it anyway" is offered | No |

- **Does the European release work?** Yes: a player's European disc (its protected exe) played 0.1.4 in the headset.
  As far as we know it is the same 2003-09-03 build, and its other languages are in the data files, which no longer
  need the North American sizes. If yours does not play, please send the launcher's report.
- **Not these**: the PlayStation 2 game, and the Silent Hill HD Collection on PlayStation 3 and Xbox 360. They are not
  the PC game, so they have no `sh3.exe`.
- **How the launcher checks**: it compares the exe's data with the 2003-09-03 build's, 163 pieces of 4 KB each. A copy
  with up to 16 pieces changed by a patch still passes. The data files are only checked to be there (all 79, about
  5 GB), with their sizes compared and noted.
- **How the game uses your exe**: it reads only its data. It runs its own copy of the game's code, recompiled from the
  2003-09-03 build. The data inside the exe's code section (switch tables and the like) comes from that copy too, as
  does the list of Windows functions the game calls. The first lines of `sh3.log` say what it found, for example
  "the 2003-09-03 build's data, all 163 pages the same".

The other Android port of the game, SH3AndroidEvolved on sh3-nx's runtime, loads whatever `sh3.exe` it is given, with
no check at all. Since 0.1.4 this port runs the same range of copies, and more. A disc's protected exe, with its import table
wiped, still starts here because the function list comes from the build. The protected exe's encrypted code-section
data is replaced with the build's.

## What you need

- **A Meta Quest 3 or 3S** (the best picture and performance). **Quest 2 and Quest Pro** are supported too.
- **Developer mode** on the headset, to install an APK (SideQuest, Meta Quest Developer Hub or `adb`).
- **Your own copy of Silent Hill 3 for PC**, the 2003 release (see
  [Which copies of Silent Hill 3 work](#which-copies-of-silent-hill-3-work)): its "SILENT HILL 3" folder with
  `sh3.exe` and the `data` folder (79 files, about 5 GB).
- **Free space** on the headset: about 5 GB for the game, plus the .zip itself while it is imported if you use one.

## Installing

1. **Install `SH3QuestVR-0.1.18.apk`**: drag it onto SideQuest, or `adb install -r SH3QuestVR-0.1.18.apk`.
   If you installed a test build of SH3 Quest VR before (not a release), uninstall it first: the releases are signed
   with the project's own release key, and every later release installs over them.
2. **Copy your game to the headset**: the "SILENT HILL 3" folder, or a .zip of it, anywhere on the headset's storage
   (the Download folder is easiest), over USB or with SideQuest's file manager.
3. **Open SH3 Quest VR** (App Library, Unknown Sources). The launcher opens as a window.
4. **CHOOSE THE GAME FOLDER** (or **A .zip of it instead**) and pick it. The launcher copies the game into the app's
   own folder, `Android/data/dev.sh3quest.vr/files/game`, and checks every file. You can also copy the folder's
   contents there yourself over USB and press **Check again**. A folder copied one level too deep is moved up.
5. Optional: **Import PC saves (choose their folder)**: your PC saves go into the game's savedata folder, as on the
   PC (a save of the same name is replaced).
6. **PLAY IN VR**.

## Playing on a PC VR headset (Windows)

New in 0.1.18: the same game and VR on a Windows PC with a PC VR headset, through OpenXR: SteamVR (Index, Vive, Pico,
a Quest over Link, Air Link or Steam Link, and others), Virtual Desktop, or Meta's own runtime for Quest Link. Your own
copy of Silent Hill 3 for the PC is needed, the same copies as above; the download has no game files.

1. **Download `SH3QuestVR-0.1.18-PC.zip`** and unpack it anywhere: its own folder, or straight into your Silent Hill 3
   folder.
2. **Start your headset's PC app** (SteamVR, Virtual Desktop's Streamer, or the Meta Quest Link app) and put the
   headset on.
3. **Run `SH3QuestVR.exe`.** The first time, pick your Silent Hill 3 folder (the one with `sh3.exe` and `data`); it is
   remembered in `sh3vr_game_folder.txt` beside the exe (delete that file to pick another). Unpacked into the game's
   folder, it starts there at once. You can also give the folder on the command line:
   `SH3QuestVR.exe "C:\Games\Silent Hill 3"`.

- **What you need**: Windows 10 or 11, 64-bit; Silent Hill 3 for the PC installed; an OpenXR runtime with OpenGL
  (SteamVR's, Virtual Desktop's or Meta's; Windows Mixed Reality's own has no OpenGL, so SteamVR's is used for this
  game by itself when SteamVR is installed); a graphics driver that makes OpenGL ES 3.2 contexts with
  GL_OVR_multiview2, as the Quest has (NVIDIA's does; AMD's recent drivers list it).
- **Controls and options** are the Quest's: hold the left menu button for a second for the VR menu, where every option
  is (the Quest launcher's options, the same names). Settings are kept in `sh3vr.ini` in the game folder.
- **Saves** are the game's own, in the game folder's `savedata`, the same as the PC game's: play on in VR from your PC
  saves and back. The controllers' buttons are kept apart from the keyboard's (`savedata\keyvr.ini`).
- **If VR does not start**, a box says why and the game runs flat on the monitor. **If the game stops**, a box says
  why; `sh3.log`, `sh3-crash.log` and `sh3vr.ini` in the game folder tell what happened: please attach them to an
  issue.
- `README-PC.txt` in the zip says the same.

## Everything in 0.1.18

- **First person at Heather's eyes, 6DoF**: head and hands tracked; walk in your room and she walks; your height
  matched to hers and the world life size. **Third person** with the game's own camera, in stereo, whenever you like:
  the VR menu's "First person" switch. Places that need the game's camera switch by themselves.
- **Cutscenes in VR, dynamic**: through Heather's eyes while the scene shows her, in the scene at the game's camera
  when it shows something else or her face up close. Or always at the camera, first person, or a cinema screen: the
  VR menu's "Cutscenes" (View); or 2D, flat on a big screen, with the "2D cutscenes" switch (0.1.12; a right-stick
  click in a scene switches it).
- **The game's movies play**: the opening, the endings and the others, on a big cinema screen with their sound.
  Skip one with the game's own button, as on the PC.
- **Heather's whole body follows yours** (full-body IK): her own arms, hands and fingers go where your hands are, her
  elbow swinging with her wrist and her arm never stretched; she leans, crouches, turns her head and steps as you
  do; her body fades where it would fill your view. Look down and see her.
- **Hands that stop on surfaces**: her fingers stop on walls and objects, a ghost of her hand can show where yours went
  into a wall (VR menu; off to start), and your head in a wall darkens the view (held there 2 seconds, the view
  goes back to Heather). **Close your hand on an item, a handle or a door** to take or use it ("Take items with your
  hand"). **Open doors by hand**: grip a door's handle and pull it toward you (or push it) about 10 cm ("Open doors by
  hand", on to start).
- **Her watch**: turn your left wrist toward you for her health (pulsing when low, as the game's Life Display does)
  and her stamina. In first person the watch takes the place of the game's HUD; third person shows the game's own HUD.
  "Health and stamina on your wrist" (View) turns the bars off.
- **The flashlight on her chest** moves with her as you crouch or lean and lights your hands and arms in its beam;
  its spill keeps them in sight close by, even in the darkest rooms.
- **Her shadow** under the rooms' lamps, cast by her body as you move it and the weapon in her hand, in the game's
  own shadows, in play and in the scenes you see from her eyes. **Mirrors** show her with your body's pose: your head,
  hands and fingers, and the flashlight.
- **Every weapon in your hand**, at its size, aimed where the gun points (a red guide dot shows it), **held by
  Heather's own hand closing on its own shape**: each hand's place fitted against the weapon's own mesh, the game's own
  hands on each weapon the guide, her fingers round it and stopping on it, her **thumb round each gun's grip**, her
  **trigger finger on the trigger, pulling it** (the gun's trigger swings back as far as you pull); **two-hand
  grips** on the guns, the steel pipe, the katana, the maul and the beam saber, where Heather holds each in the game,
  the second hand's fingers closed round each, taken and let go smoothly, where it takes hold yours to set for each
  weapon, or anywhere you grip it ("Hold weapons anywhere", on to start from 0.1.13; within 12 cm of the two-hand grip, that grip; from 0.1.15 never on the air). Each finger **wraps the grip** joint by joint, every part of it resting on the weapon, in both hands.
  Each weapon yours to **move in her hand** (left, right, up, down, back, forward) or tilt, its shots following it.
- **Physical melee with everything**: a real swing hits where the weapon went, with the game's own damage, knock-back
  and sound, the reaction going the way the weapon went; just moving your arm does not swing ("Swing strength
  needed": Light, Normal, Hard). The steel pipe, katana, maul and beam saber hit where they touch, with no slow game
  swing after (from 0.1.18; "Heavy weapon swing animation" brings it back). **Punch** with empty hands (half the
  weakest weapon's hit); **club with a gun**.
  "Melee damage" (200% to start) sets how hard they hit.
- **Block**: hold your weapon or your forearm up between you and a monster and its hit does less damage.
- **Shake to break free** when a monster knocks Heather down or grabs her (the buttons still work too), with the
  game's purple break-free bar in front of you; hit the monster holding her to break its hold.
- **Holsters on your body**: your gun on your right hip, your melee weapon over your right shoulder (or the other way
  round: "Gun on the hip, melee on the shoulder" off), each giving back the one you last put there; supplies in a belt
  pouch, the flashlight in your chest pocket. Left-handed mirrors it. "Weapon holster radius", "Ammo pouch radius" and
  "Chest flashlight radius" (7 cm to start, from 0.1.17) set how near your hand must come.
- **Manual reload**: drop the magazine (right stick down), take a new one from the ammo pouch at the front of your
  belt or over your other hand's shoulder (from 0.1.18; "Grab magazines anywhere" lets that hand take one anywhere)
  and push it in; shells into the shotgun one at a time; then rack the handgun's slide, the submachine gun's knob
  or the shotgun's pump and see them move. The game's own ammo counts and reload sounds, nothing free.
- **Hints**, each shown once: a short line in front of you the first time something new comes up (the controls as
  you start, a door or an item within reach, your hand on a door's handle, a grab, your first weapons, the flashlight,
  low health, each gun's first reload, the first puzzle's screen). The VR menu's Hints page lists them all to read
  again.
- **Spatial sound**: every sound in the world comes from where it is around your head, left and right by its whole
  direction (her own footsteps under you in both ears); sounds behind you are softer.
- **A sound for everything your hands do**, heard from where they are: holsters, the pouch, the slide, the pump, a
  magazine, a hand on a wall, a gun knocked on one, the VR menu opening and closing.
- **Vibration** for shots, hits, holsters, weapon changes, walls and floors under your hands, pickups and footsteps,
  and a heartbeat at low health. Each kind can be turned off.
- **The picture as the game draws it**: no film grain, fog, sharpening, smoothing or vignette to start; no lens
  flares, depth of field or shaking double picture (they are the camera's, not the world's); the game's effects at
  their place in the world, facing you, the muzzle flash at the muzzle. Film grain, Drifting fog (far off in the world), Brightness, Contrast, Color saturation,
  Darker edges and Smooth edges, as the PC VR mod has them, in the VR menu.
- **A Silent Hill pointer for every screen**: menus, the inventory, the map, memos, puzzles. Point at what you want and
  pull the trigger; your hand ticks and the dot grows on each thing a pull can choose. The game's own mouse cursor
  is hidden under it (from 0.1.17). Fades and black screens show
  none.
- **Screens made for VR**: the inventory, the map, memos and menus open whole in front of you and stay put while you
  point at them; what Heather says about a thing shows next to it; subtitles sit low in your view.
- **Comfort**: smooth turning (or snap), a vignette while turning if you want one, seated play, your height, a
  sprint toggle (on to start). In first person Heather faces where you look while she walks, backing up included.
- **Performance**: both eyes drawn together in one pass, 120 Hz (your head's turns redrawn 120 times a second),
  **Smoother frames (AppSW)** if you want it (off to start; the headset makes the frame between each two from the
  motion the game gives it), foveated rendering, and Dynamic resolution drawing the 3D picture a little
  smaller for a moment if the graphics fall behind (judged by their own time; back again if that does not help, and
  back up once they have room). "Recommended performance options" puts them back in one press.
- **Every input mapped**, none missing and no two on the same button: the launcher's Controls tab and
  [docs/CONTROLS.md](https://github.com/moistman42069/SilentHill3-Quest-VR/blob/main/docs/CONTROLS.md).
- **Every VR feature is on from the start** except Smoother frames and the ghost hands, the
  screen filters off; each one can be changed in the launcher's
  Options or in the VR menu in the game (hold the left menu button for a second).
- **The launcher**: copies the game in from a folder or a .zip (any PC copy of the 2003 game: the disc's, a no-CD
  exe, a fix's) and checks every file, imports your PC saves, Options,
  Controls, What's new, Credits, the logs and a report, and **updates from this page's releases**.
- **PC VR** (from 0.1.18): the same game and VR on Windows with a PC VR headset, through OpenXR (SteamVR, Virtual
  Desktop, Quest Link): see [Playing on a PC VR headset](#playing-on-a-pc-vr-headset-windows).

## Controls (in play)

| Action | Control |
|---|---|
| Move | Left stick (towards where you look, or the left hand: Options, Comfort). Walking in the room moves her too. |
| Turn | Right stick (smooth, or snap 45 degrees) |
| Run | Left stick click: she runs until you click again or let the stick go (Sprint toggle, Options, Comfort; off: hold it in) |
| Climb a ladder | A at the ladder, then the left stick: forward climbs up, back climbs down (0.1.12) |
| Action, examine, talk | A, or reach out and grip; doors: grip the handle and pull it toward you (or push it) about 10 cm |
| Ready the weapon | Main trigger held |
| Attack, fire | Main trigger; melee weapons: swing them; empty hands: punch |
| Stomp a downed monster | A by it, the trigger released (the game's own stomp or kick) |
| Flashlight | Off-hand trigger, or grip at your chest pocket |
| Map / Inventory / Supplies | X / Y / B (supplies also: grip at the belt pouch) |
| Search view | Right stick click |
| Recentre the view | Both sticks clicked together |
| 2D cutscenes on / off | Right stick click in a cutscene (0.1.12; also Options, View, "2D cutscenes") |
| Pause, skip a scene | Left menu button, a short press |
| VR menu | Hold the left menu button for a second, anywhere (in play the game pauses under it) |
| First / third person | VR menu, View, "First person" |
| Hints, to read again | VR menu, Hints page (each hint shows once in play; "Show every hint again" brings them back) |
| Draw a weapon | Main hand to its holster (gun: right hip; melee weapon: over the right shoulder; swapped with "Gun on the hip, melee on the shoulder" off), grip; let go there to put it back |
| Reload by hand | Right stick down drops the magazine; a new one from the front of your belt, pushed up into the grip |
| Menus, map, memos, puzzles | Point with either controller and pull the trigger; or the left stick and A. Back: B |

Left-handed (Options, Hands and weapons) swaps the hands.

## When something goes wrong

- The game writes its own logs in its folder (`Android/data/dev.sh3quest.vr/files/game`): `sh3.log` for each run and
  `sh3-crash.log` after a crash, which explains itself: what the game was doing, what VR was doing, and both stacks.
- In the launcher: **Save a report to Download** (it goes to `Download/SH3QuestVR`) or **Share the report**, then
  attach it to an issue on this repository. It holds the logs of the last run and the game files check, nothing else.
- "sh3.exe is not the game's 2003-09-03 build": the launcher says why (another build, its data still encrypted,
  or not a Windows program) and what works (see
  [Which copies of Silent Hill 3 work](#which-copies-of-silent-hill-3-work)). **Play in VR anyway** still tries it;
  if it stops, `sh3.log`'s first lines say what the game found in the exe. Please send the report.
- On a PC: `sh3.log`, `sh3-crash.log` and `sh3vr.ini` in the game folder; a box says why VR did not start or why the
  game stopped.

## Known for now

- **The PC VR version is new and has not been played on a PC headset yet.** It was checked on our PC with SteamVR's
  own test headset (SteamVR's null driver): the session starts, both eyes are drawn, the opening movie plays on its
  screen, the title and the game in 3D come up, and the frames keep time. On Virtual Desktop's runtime with no
  headset connected, a box says to connect the headset and the game runs flat, as it should. It was checked on an
  NVIDIA card; AMD and Intel cards have not been tried (AMD's recent drivers list the multiview extension it needs).
  The controllers' buttons are set for Touch, Index, Vive, Windows Mixed Reality, Pico and Vive Cosmos controllers;
  only the Touch layout was played (on the Quest). Please tell us how yours does, with `sh3.log` from the game folder.
- On our PC (an AMD EPYC 7543P and an NVIDIA RTX A4500) with SteamVR's test headset at 90 Hz, the title ran at the
  full 90 frames a second and the game's first scene at about 80, the same whether the pictures were drawn at 80% or
  100% of their size: the frame's own work is the limit, not the pictures. SteamVR's motion smoothing fills the frames
  between. `sh3.log` has a `[vr-perf]` line every 10 seconds; please send yours.

- No Asian `sh3.exe` has been tried yet (the North American exe, a European disc's, and exes made like a disc's, a
  no-CD exe's and a fix's have): please tell us how yours does.
- At 120 Hz the game itself makes about 55 to 95 frames a second on a Quest 3 (10 to 14.5 ms each), so the headset
  shows some of its frames twice. Your head's turns stay smooth at 120 Hz either way. If the world's motion looks
  uneven to you somewhere, 90 or 72 Hz are in Options, Performance; please tell us where.
- Smoother frames is off to start (with it on in 0.1.4 some players saw stutters and black cuts). If you turn it
  on and the picture wobbles or smears at edges as you walk or turn, turn it off again (VR menu, Performance) and
  tell us where. A Quest 3 player on 0.1.11 saw white specks on the floor now and then with it on (render scale 1.5),
  gone with it off. Their cause is not found yet: the PC test rig makes the motion the headset is given, and its
  pictures of that motion show nothing that would make them, but it cannot show the headset's in-between frames. If
  you see them on 0.1.12, please send a clip with the launcher's report.
- The flashlight's storeroom in the Nightmare Mall: a player saw things look flat and objects vanish as they came
  close, in the dark once the room's light is switched off; pressing A at the boxes in the corner still takes the
  flashlight. Our test rig cannot reach that room (it has no saves), so the cause is not confirmed. In first person
  the game still picks which of its glows of light to draw by what its own camera sees, and that camera is not your
  head; VR puts the glows it draws back at their places in the world, the small ones facing you. The splash of light
  among the boxes may be one. (The models a room hides, we found, are hidden only in the game's own scenes, never in
  play, so they are not the cause.) 0.1.12's log counts, in first person, how many of the game's glows were drawn
  whole, faded at the edge or left out. If you meet it, please send the launcher's report from that room, and a clip
  if you can.
- Checked only on the PC test rig so far, so the feel of things on a headset is still to be tuned with your reports:
  the strength a swing needs (Swing strength needed sets it), the guard's angle for a block, the comfort options'
  defaults, the puzzles' screens with the pointer, and the manual reload's reach (where the ammo pouch, the shoulder's
  ammo pocket (0.1.18), a gun's
  magazine well and its slide, knob or pump sit under your hand: each was checked by hand on the rig, for the handgun,
  the shotgun, the submachine gun and the stun gun, not yet in a headset).
- Her wrist with the gun tipped well up (from about 45 degrees, or 60 close in): no place of her elbow keeps it
  within its range there (your hand turned further than hers can turn from her shoulder), so it bends past it, up
  to 10 degrees more than 0.1.11's elbow bent it (see the table above). The log notes each such pose ("past its range on
  the least strained elbow"); if one looks wrong to you, please send the report and say how you held the gun.
- Her main wrist on the shotgun: it bends past its range held in both hands, in every view of the rig's pictures
  (right-handed 154 to 199% of its range, left-handed 183 to 232%), and right-handed in one hand with the trigger
  pulled, turned to your left or right (185 to 227%; 0.1.15 181 to 227%; older notes gave older figures). Her hand holds
  it where the game's own hand does, low on the stock's wrist with her index on the trigger; turned on it any further
  toward your aim, her hand would go into the receiver. Left-handed in both hands, the only elbow that eased it was
  one raised over her shoulder (a chicken wing), which her arm never takes. Past it a little too, left-handed: the
  steel pipe's held in one hand (102 to 105%, as in 0.1.15) and the submachine gun's held in one hand with the
  trigger fully pulled (112%; 0.1.15: 113%), as where her elbow settles depends a little on how your arm came there.
  (The left-handed katana's, 101 to 103% in 0.1.15, is now within its range, 72 to 75%.) The log notes each such
  pose ("past its range on the least strained elbow").
- The second hand's wrist on the two-handed weapons is past its range in the rig's poses (0.1.16's pictures,
  right-handed and then left-handed): the handgun 174 to 187% of it and 175 to 192% (0.1.15: 307 to 324% and 178 to
  192%), the shotgun 116 to 139% and 112 to 140% (125 to 145% and 117 to 145%), the submachine gun 152% and within it,
  81% (162 to 163% and within it, 92 to 93%), the steel pipe 157 to 159% and within it, 88 to 89% (152 to 154% and 93
  to 94%), the katana 302 to 305% and 172 to 173% (309 to 312% and 165%), the maul 174 to 175% and within it, 99 to
  100% (168 to 169% and 104 to 105%), the beam saber 165 to 167% and 130 to 131% (186 to 188% and 136 to 137%), and the
  flamethrower 326 to 329% and 258 to 261% (371 to 377% and 267 to 271%): no further than 0.1.15's but on the
  right-handed steel pipe and maul and the left-handed katana, a few % further.
  An elbow placed to keep this wrist within its range instead put her forearm out level at her side, as in 0.1.14,
  and made her elbow jump between the two as your hands moved (tried on the rig for 0.1.16). The handgun's other hand is
  posed round the grip as a whole (0.1.16); on the others it is at the turn least past its range of those where every
  finger still closes round the grip and her whole hand stays out of the weapon and her other hand; the flamethrower's
  front holds at its fitted turn alone.
- The new arm, the second hand's turn, the thumb and the second hand's fingers, and her footsteps in both ears, were
  checked on the PC test rig only: how they look and sound in a headset is still to come from your reports.
- Letting go of a two-handed weapon's second grip without moving your hand away: her hand eases back to your
  controller's angle and then is drawn where your hand is, which is in the middle of the grip, so for that moment it
  shows through the weapon. Her free hand is drawn where yours is, as anywhere else; move it off the grip as you let go.
- The hands' places on each weapon were fitted on the rig against each weapon's own shape and checked in its
  pictures. If one looks off to you in the headset, "Two-hand grip spot" moves the second hand's and "Hold weapons
  anywhere" lets it take hold where you like; please tell us which weapon and how.
- A finds what you look at within about a metre and a quarter, a little either side. If a door or an item does not
  answer, step closer and look straight at it, and tell us where.
- A door you open by hand does not swing open in the picture: the game has no open door to show, so the screen fades
  to the next area as it does with A.
- In a player's video, two things in scenes we have not found the cause of yet: walls showing flat grey for a few
  seconds in two of Douglas's scenes, and, as a couple of scenes began, the picture squeezed into a narrow strip for a
  moment. 0.1.9's log now notes when the game draws a scene into only part of the picture; if you see either, please
  send the launcher's report and say which scene.

## Updating

The launcher checks this page's releases when it opens (at most every 6 hours; Updates, "Check now" any time, or turn
the automatic checks off) and, when you agree, downloads the next APK, checks it is ours and hands it to Android's
installer.

## Credits

| Who | What |
|---|---|
| **cutarev** | [sh3-nx](https://github.com/cutarev/sh3-nx) (and sh2-nx): the whole port underneath (the recompiled game and its runtime), built on directly |
| **NotGodlikeUwU** | The [Silent Hill 3 VR mod](https://github.com/NotGodlikeUwU/Silent-Hill-3-VR-Mod) for the PC: its findings, taken and refined (weapons, calibration, melee, the hit volumes, aiming, movement, scale, the fog's far layer, the picture settings) |
| **heathercherymason-beep** | [SH3AndroidEvolved](https://github.com/heathercherymason-beep/SH3AndroidEvolved): sh3-nx's runtime on Android GLES, and an Android port that takes whatever sh3.exe it is given (0.1.4's wider check follows its lead) |
| **sp00nznet** | xboxrecomp, the static recompiler sh3-nx uses |
| **ThirteenAG** | [WidescreenFixesPack](https://github.com/ThirteenAG/WidescreenFixesPack): sh3-nx's widescreen fixes |
| **zealottormunds** | [sh3cammod](https://github.com/zealottormunds/sh3cammod): the first-person camera idea |
| **Steam006** | Silent Hill 3 PC Fix |
| **The Khronos Group** | The OpenXR loader and headers, the OpenGL ES headers |
| **SDL** (Sam Lantinga and contributors) | SDL2 |
| **Dominic Szablewski** | [pl_mpeg](https://github.com/phoboslab/pl_mpeg): the movies |
| **Mathias Parger** | [VRArmIK](https://github.com/dabeschte/VRArmIK) (MIT; with Mueller, Schmalstieg and Steinberger, "Human Upper-Body Inverse Kinematics for Increased Embodiment in Consumer-Grade Virtual Reality", VRST 2018): Heather's arm since 0.1.12, its elbow and collar ported to C++ and checked number for number against its own code |
| **jbusfield** | [SH2_UEVR](https://github.com/jbusfield/SH2_UEVR) (MIT): its elbow kept to a natural place and swung for the wrist (75 degrees at most), and its twist bones, studied for 0.1.12 (ideas only, no code) |
| Also studied for 0.1.12 | [SHF_UEVR](https://github.com/letmein-vr/SHF_UEVR), [FRIK](https://github.com/rollingrock/Fallout-4-VR-Body), [ROCK](https://github.com/brunocatani/ROCK), [godot-xr-tools](https://github.com/GodotVR/godot-xr-tools), [ozz-animation](https://github.com/guillaumeblanc/ozz-animation), [Doom3Quest](https://github.com/Team-Beef-Studios/Doom3Quest), [DOOM-3-BFG-VR](https://github.com/CarlKenner/DOOM-3-BFG-VR) (ideas only, no code; see [CREDITS.md](https://github.com/moistman42069/SilentHill3-Quest-VR/blob/main/CREDITS.md)) |

Silent Hill 3 is © Konami. This is an unofficial fan project, not made or approved by Konami; it includes no game files
and runs your own copy of the PC game.

## Files

- **SH3QuestVR-0.1.18.apk** (versionCode 19): 9,858,390 bytes, SHA-256
  `9ec39e5d8aeaf414d63f717ac1450f428107ef2731d35a71966ac342eb2ca40a`,
  signed with the same release key as 0.1.0 to 0.1.17, whose
  certificate's SHA-256 is `38811d96c20802e5d592ea10e851defa5f6e1595c188d1942ef57057cd416e6a`.
- **SH3QuestVR-0.1.18-PC.zip** (Windows, PC VR): 46,274,347 bytes, SHA-256
  `f04c2248de1d5c008922a954cf38e9d376fa748b77710ee2cdc86a06a6aab7e6`. Inside: `SH3QuestVR.exe`, its
  `sh3.pdb`, `SDL2.dll`, the Khronos OpenXR loader (`openxr_loader.dll`, 1.1.63), `README-PC.txt`, `CONTROLS.md`,
  `NOTICE.txt`, `CREDITS.md` and `licenses\`.
- The source: this repository at tag `v0.1.18`. The recompiled game code is not in it: `tools/regen.sh` makes it from
  your own `sh3.exe` (see the README's "For developers").
- 0.1.0 to 0.1.17 stay on their own release pages,
  [v0.1.0](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.0),
  [v0.1.1](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.1),
  [v0.1.2](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.2),
  [v0.1.3](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.3),
  [v0.1.4](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.4),
  [v0.1.5](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.5),
  [v0.1.6](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.6),
  [v0.1.7](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.7),
  [v0.1.8](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.8),
  [v0.1.9](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.9),
  [v0.1.10](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.10),
  [v0.1.11](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.11),
  [v0.1.12](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.12),
  [v0.1.13](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.13),
  [v0.1.14](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.14),
  [v0.1.15](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.15),
  [v0.1.16](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.16) and
  [v0.1.17](https://github.com/moistman42069/SilentHill3-Quest-VR/releases/tag/v0.1.17).

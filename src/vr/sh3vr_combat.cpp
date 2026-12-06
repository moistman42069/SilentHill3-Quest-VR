// SPDX-License-Identifier: GPL-3.0-or-later
// SH3 Quest VR: weapons and combat (LIST 24-30), on the PC VR mod's findings (NotGodlikeUwU's Silent Hill 3 VR mod:
// the weapon meshes' signatures, their bone palette at c48, the calibration angles, the melee reaches and swing
// thresholds, the attack pulses, the native hit volumes through clBattleAddQue), refined:
//
// - Every weapon in the hand: the weapon's skinned draw (its mesh signature, data/chrwp.arc) has its bone palette
//   moved so its reference bone sits at the hand, with the player's calibration (sh3quest_weapons.ini, the PC mod's
//   format); hidden while holstered. Every weapon the game hands out has a profile (profile_of).
// - Aiming: shots go along the controller (sh3.c sets the game's attack direction from gun_ray), two hands on long
//   guns aim from the main hand through the other; damage, ammo, reloads and rates of fire stay the game's.
// - Physical melee: a real swing (speed, path, net travel; the knife easier, as the PC mod) presses the game's own
//   attack, and the hit volumes the game queues for it (kind 2/3) are replaced by the weapon's real path while the
//   attack lasts: the game's damage, knock-backs, stuns and hit sounds, from where the weapon actually went.
// - Punches (either empty hand) and guns swung as clubs add a hit volume of their own (the attack ids the game used
//   for the knife and the pipe, learned from its queue and kept in sh3quest_learned.ini): a punch lands the knife's
//   hit every second time (half the weakest melee hit's damage per punch; the game has no smaller hit to give), a gun
//   lands the pipe's (a club's full damage).
// - Holsters on the body, the flashlight's place, grabbing (the game's own action under the reaching hand).

#include "sh3vr_internal.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" float sh3_rig_attacker_at[4];  // testing: sh3.c's SH3_STEER_AT_ATTACKER (the kept attacker's place, w 1)

namespace sh3q {

namespace {

// ---------------------------------------------------------------- the weapons

enum WeaponKind { kGun = 0, kStun, kLight, kHeavy, kUnknown };
// The owner's layout (2026-11-24, session 3: "you can only really have one weapon equipped at a time anyway. so go ahead
// and make it so right shoulder is gun holster, and right hip is melee. both can be grabbed whenever, recognizing
// whichever gun/melee weapon you last holstered"): every gun in one holster, every melee weapon in the other (0.1.6,
// owner 122: the gun at the main-hand hip, the melee weapon over the main-hand shoulder, "Gun on the hip, melee on the
// shoulder"; off, the 2026-11-24 layout); the belt pouch (supplies) and the chest pocket (flashlight) as before. LIST
// 46: the ammo pouch at the front of the belt on the off hand's side gives that hand magazines, shells and batteries
// (sh3vr_reload.cpp).
enum HolsterId { kGunHolster = 0, kMeleeHolster, kPouch, kLightPocket, kAmmo, kAmmoShoulder, kHolsterCount };

struct WeaponInfo {
    const char* name;
    const char* section;     // sh3quest_weapons.ini (the PC mod's names)
    WeaponKind kind;
    uint32_t nv[4], np[4];   // mesh signatures (NumVertices, primitives) of its indexed draws (the extras that share
                             // its hold too, session 13)
    int sigs;
    float reach, radius;     // the hit capsule along the weapon (m); guns: as a club
    float foregrip;          // where the other hand holds it, metres along the weapon from the main hand (0: none)
    bool aims_two_handed;    // the other hand on it sets the aim (long guns, long melee)
    float muzzle;            // guns: metres from the hand to the muzzle
    float kick;              // degrees of recoil shown
    int holster;
};
constexpr int kProfiles = 10;  // the weapons with a measured hold (profile_of)
const WeaponInfo kWeapons[kProfiles] = {
    {"handgun", "Handgun", kGun, {368, 0}, {610, 0}, 1, 0.24f, 0.09f, 0.0f, false, 0.16f, 7.0f, kGunHolster},
    {"shotgun", "Shotgun", kGun, {290, 0}, {490, 0}, 1, 0.75f, 0.10f, 0.36f, true, 0.70f, 11.0f, kGunHolster},
    {"submachine gun", "Submachine Gun", kGun, {557, 0}, {890, 0}, 1, 0.42f, 0.10f, 0.22f, true, 0.36f, 3.0f, kGunHolster},
    {"stun gun", "Stun Gun", kStun, {132, 0}, {226, 0}, 1, 0.26f, 0.12f, 0.0f, false, 0.16f, 0.0f, kGunHolster},
    {"knife", "Knife", kLight, {166, 0}, {334, 0}, 1, 0.46f, 0.19f, 0.0f, false, 0.0f, 0.0f, kMeleeHolster},
    {"steel pipe", "Steel Pipe", kHeavy, {172, 170}, {294, 290}, 2, 0.82f, 0.14f, 0.18f, true, 0.0f, 0.0f, kMeleeHolster},
    {"katana", "Katana", kHeavy, {69, 72}, {122, 114}, 2, 0.95f, 0.12f, 0.12f, true, 0.0f, 0.0f, kMeleeHolster},
    {"maul", "Maul", kHeavy, {208, 0}, {426, 0}, 1, 0.76f, 0.22f, 0.22f, true, 0.0f, 0.0f, kMeleeHolster},
    // Session 13 (vr195 mesh dumps, SH3_MESH_DUMP=W; the extras after a clear): the beam saber, its hilt (bone 0,
    // 126/154) the game holds in its own right hand (group 34); the flamethrower, its body (238/434, bones 0-1) and its
    // tank under it (49/106), held in both of the game's own hands (groups 37, 38).
    {"beam saber", "Beam Saber", kHeavy, {126, 0}, {154, 0}, 1, 0.95f, 0.10f, 0.10f, true, 0.0f, 0.0f, kMeleeHolster},
    {"flamethrower", "Flamethrower", kGun, {238, 49}, {434, 106}, 2, 0.55f, 0.12f, 0.28f, true, 0.42f, 1.0f, kGunHolster},
};

// The game's inventory order of the weapons (short[0x6BDD4C + 2 i], item i = 1..13: checked in the exe, GAME_FACTS.md
// Weapons): a holster still empty takes the first weapon of its kind the player owns, in this order.
const int kInventoryOrder[13] = {4, 5, 7, 6, 9, 10, 13, 14, 8, 1, 2, 3, 17};

// A weapon number in its first mode (15, 16, 18 are the handgun, the submachine gun and 17 in their other mode; the
// game's equip picks the mode itself).
int base_slot(int w) { return w == 15 ? 1 : w == 16 ? 3 : w == 18 ? 17 : w; }

// Which holster a weapon goes to. The extras (no mesh signature known) by the game's own attack decision 0x494C40 (its
// class table at 0x494CD8, checked 2026-11-24): weapons 10 and 17 (18) are decided as the shotgun and the submachine
// gun are (loaded rounds, a reload when empty): the gun holster; 9, 13 and 14 as the pipe and the katana (light, heavy
// and third attacks): the melee holster.
int holster_of(int w);

// The game's weapon numbers (the drawn weapon 0x712C656 and the equipped slot 0x712CABF count the same way; checked in
// the exe 2026-11-24: 0x4711D0 sets the byte from 0x497980's 0x800 + slot): 0 none, 1 handgun, 2 shotgun,
// 3 submachine gun, 4 knife, 5 steel pipe, 6 katana, 7 maul, 8 stun gun; 9, 10, 13, 14, 17 the extras (each with a
// profile since session 13, profile_of; 11 and 12 none, never handed out); 15, 16, 18 the handgun, the submachine gun
// and 17 in their other mode (0x712CABC bit 2). The PC VR mod's comment "0 handgun .. 3 stun gun" is off by this; its melee 4-7 holds.
// kWeapons is in the PC mod's profile order; profile_of() maps a game number to it.
int profile_of(int w) {
    switch (w) {
    case 1:
    case 15: return 0;
    case 2: return 1;
    case 3:
    case 16:
    case 17:  // the unlimited submachine gun (session 13, vr192): the submachine gun's own model (557/890), held as it is
    case 18: return 2;
    case 8: return 3;
    case 4:
    case 5:
    case 6:
    case 7: return w;
    // Session 13 (vr195): the gold and silver pipes are the steel pipe's own model (170/290 against its 172/294: the
    // same tube, bounds and elbow to the unit) in the same hands of the game (groups 30, 31), so held as it is.
    case 13:
    case 14: return 5;
    case 9: return 8;    // the beam saber
    case 10: return 9;   // the flamethrower
    }
    return -1;
}
const WeaponInfo* info_of(int w) {
    const int p = profile_of(w);
    return p >= 0 ? &kWeapons[p] : nullptr;
}
int holster_of(int w) {
    if (const WeaponInfo* i = info_of(w)) return i->holster;
    switch (base_slot(w)) {
    case 9:
    case 13:
    case 14: return kMeleeHolster;
    case 10:
    case 17: return kGunHolster;
    }
    return -1;
}

// ---------------------------------------------------------------- how each weapon is held (LIST 24, 26; session 5)
//
// Session 4 found every gun held backwards: the PC mod's way put bone 1 at the hand, turned 90/90/45, and bone 1 is not
// the grip (each model has a body bone and a small part on a second bone: the handgun's and the submachine gun's at the
// slide and barrel, the stun gun's electrode head, the shotgun's stock). Now each weapon is held as it is made to be
// held, from its own model (the meshes drawn whole with tools/gun_view.py):
// - Guns: the barrel along the controller's pointing (the aim pose's -Z), the top up. Melee weapons and the stun gun:
//   the blade, shaft or prongs out of the fist along its rod (the grip pose's -Z), the edge or striking face forward.
// - The weapon sets the hand (the owner: "the hand positions and grip points on weapons should feel natural and
//   native"): Heather's hand is posed round the weapon's own grip (its fist centre on the grip, its rod along the grip,
//   the index finger on the trigger of a gun), and the other hand, when it takes the weapon's second grip point, is
//   posed there (the owner: "add good two hand grip points on all weapons as needed"): the handgun's support hand
//   wrapped round the main hand's fingers, the shotgun's pump, under the submachine gun's receiver, lower on the steel
//   pipe's, the katana's and the maul's handles. Long weapons held in both hands are turned so that their second grip
//   lies towards the other controller (their aim is the line between the hands).
// - The weapon's other bones keep the game's pose against the held one (B' = H inv(B_held) B), so faces stitched
//   between them stay as the game draws them.
// Model units are the world's (490 a metre). Every weapon's points are a right-handed player's; left-handed, the second
// grip is mirrored across the weapon's centre plane (the model itself is never mirrored).
struct Hold {
    bool known;            // measured from the model; else the weapon stays as the game draws it
    bool fist;             // along the fist (the grip pose), else along the pointing (the aim pose)
    int bone;              // the model bone the hand holds
    Vec3 fwd, up;          // model (unit): the barrel / blade / prongs, and the top (melee: the side away from the edge
                           // or striking face, which faces forward)
    Vec3 palm;             // model units: the main fist's centre round the grip (the controller's grip position)
    Vec3 rod;              // model (unit): that fist's rod, little finger to thumb, along the grip
    Vec3 tip;              // model units: a gun's muzzle (the shot leaves there), a melee weapon's far end
    bool second;           // a second grip point for the other hand
    Vec3 second_at;        // model units: the other fist's centre there
    Vec3 second_rod;       // model (unit): its rod
    Vec3 second_palm;      // model (unit): the way its palm faces
    float curl, second_curl;  // the fingers round each grip (0 open .. 1 a full fist): thicker grips, less
    // 0.1.7 (owner messages 129, 133: "weapon grips should look natural and accurately fitted to the guns", "whichever
    // looks best"): the second hand's thumb (0 straight .. 1 curled; -1: as its fingers, at most 0.7), and the second
    // hand moved from its point (model units: from the game's own left hand's place where there is one, else from
    // second_at) while the main hand holds at the game's own place (second_nudge(profile)), as the rig's pictures
    // showed best (vr312: the handgun's six ways and the submachine gun's).
    float second_thumb = -1.0f;
    Vec3 second_nudge{};
};
// By profile (kWeapons' order). Session 5's measurements (the meshes in tools/gun_view.py's pictures):
// - Handgun, bone 0: barrel +x, top +y; the grip's back strap from (20.8, -24) to (32.4, 30), its front strap from
//   (51.2, -23) to (57.2, 6): raked 12 degrees, 30 units (6 cm) deep, z -22.4 to -4.7; the fist's centre half way
//   between the straps at the middle finger's height. The tip at x 101.4, bone 0's end; the muzzle (session 22, owner
//   109) is the slide's front (bone 1, posed at 139.6 38.1 -13.1 in bone 0's frame: vr188), x 137.0 round y 38.1,
//   z -13.1: muzzle_point. At the tip the flash sat 7 cm back inside the slide. The second hand wraps round the main hand's
//   fingers from the left front, its palm against the grip's left side.
//   0.1.7 (vr312): with her main hand at the game's place (its fist 3 cm behind the measured one) the second hand sits
//   4 cm back and 1.4 cm up (second_nudge), its palm on the grip's left panel, its fingers round the main fist's front.
// - Submachine gun, bone 0: barrel +x, top +y; the grip (the magazine up through it) x 26.4-56.7, y -21 to 29, raked 6
//   degrees; the muzzle x 115.6, y 40-50. The second hand cups the receiver's front under the barrel, palm up, thumb
//   forward: the front block x 84-112 (z -23.8 to -0.2), its floor at y 29-31, ahead of the trigger guard (x 56-84,
//   hanging to y 6.6). Session 14 (vr197, owner 58): the fist's centre lies 1.9 cm over the palm's skin (her grip
//   space: the palm 1.9 cm behind the fist's centre), so a centre at y 16 left the palm at the guard's floor, 4.7 cm
//   under the receiver, the guard drawn across her fingers; at y 38.5 the palm lies on the floor, the fingers up its
//   right side, the little finger over the guard's front where it meets the receiver.
//   0.1.7 (vr312): at y 32.5 (the palm 1.2 cm under the floor) her fingers up its right side end at its top instead of
//   2 cm over it, and the thumb lies straight along its left side (curled, it stood up over the top).
// - Stun gun, bone 0: its body a box 13 x 6 x 3.8 cm whose long axis lies along (0.451, 0.891, -0.051) from (25, -40)
//   to (55, 19); the electrode head (bone 1) on its upper end. Held like a flashlight: the fist round the box's lower
//   half, the electrodes out of the thumb side.
// - Shotgun, bone 1 (the receiver and barrel; bone 0 is the stock, posed against it as the game does): barrel +x, the
//   muzzle's bore at the origin, top -y (y runs down); the receiver x -250 to -140 (y -4 to 20, 2.9 cm wide), the
//   trigger guard x -240 to -210 under it, the pump x -125 to -20 (y 9 to 27 under the barrel, 3.5 cm wide), the
//   stock's grip x -300 to -268 down to y 55 (its front edge raked along (0.28, -0.96)), the butt at x -400.
//   0.1.12 (owner 204: "make them match the normal silent hill 3 two hand grips as much as possible"): the game holds
//   the pump by its rear half, just ahead of the receiver (her own left fist read at -111.6 11.8 2.9 with the pump
//   forward, -147.4 racked; vr705's third-person picture, aiming: her fingers round the pump's rear half, her wrist at
//   its end); the other hand's cup moved from the pump's middle (x -72) 5.7 cm back to x -100, its whole width still
//   on the pump (x -121 to -79).
// - Knife, bone 0 (the blade bone 1 posed against it): the handle y -29 to 37 (4.1 x 2.3 cm) along (0.28, 0.955,
//   0.098), the blade on to its point at (71.4, 101.8, 0.1).
// - Steel pipe, bone 0: a 4 cm tube 92 cm long along (0.287, 0.954, 0.075) from y -114, its elbow (bone 1) at the top
//   (y 330 to 393).
// - Katana, bone 0: the handle y -70 to 38 (4.8 x 2.8 cm) along (0.396, 0.913, 0.099), the guard at y 40 to 50; the
//   blade (its own draw, bones 0 and 1) on along the same line.
// - Maul, bone 0: a 2.9 cm shaft along (0.284, 0.957, 0.06) from y -65, the spiked head (bone 1) round (200, 545, 25).
// Where the game has its own gripping hand for a weapon (native grips, below), the hand's place on it is the game's
// and the palm point here is only used until that is read (the first frames after the weapon is drawn).
const Hold kHolds[kProfiles] = {
    {true, false, 0, {1, 0, 0}, {0, 1, 0}, {39.3f, -8.0f, -13.9f}, {0.210f, 0.978f, 0}, {101.4f, 28.0f, -13.9f}, true,
     {58.0f, -10.0f, -18.0f}, {0.300f, 0.954f, 0}, {0, 0, 1}, 0.80f, 0.74f, -1.0f, {-20.0f, 7.0f, -2.0f}},
    {true, false, 1, {1, 0, 0}, {0, -1, 0}, {-282.0f, 33.0f, 0}, {0.28f, -0.96f, 0}, {0, 0, 0}, true,
     {-100.0f, 18.0f, 0}, {1, 0, 0}, {0, -1, 0}, 0.80f, 0.70f},
    {true, false, 0, {1, 0, 0}, {0, 1, 0}, {41.5f, 3.0f, -10.6f}, {0.105f, 0.994f, 0}, {115.6f, 45.0f, -11.9f}, true,
     {95.0f, 32.5f, -14.5f}, {1, 0, 0}, {0, 1, 0}, 0.78f, 0.70f, 0.15f},
    {true, true, 0, {0.451f, 0.891f, -0.051f}, {-0.892f, 0.452f, 0}, {34.9f, -19.8f, -12.1f}, {0.451f, 0.891f, -0.051f},
     {59.0f, 28.0f, -13.0f}, false, {}, {}, {}, 0.70f, 0},
    {true, true, 0, {0.28f, 0.955f, 0.098f}, {-0.96f, 0.28f, 0}, {41.0f, 5.0f, -11.0f}, {0.28f, 0.955f, 0.098f},
     {71.4f, 101.8f, 0.1f}, false, {}, {}, {}, 0.85f, 0},
    {true, true, 0, {0.287f, 0.954f, 0.075f}, {-0.957f, 0.288f, 0}, {20.3f, -45.0f, -17.9f}, {0.287f, 0.954f, 0.075f},
     {116.0f, 392.0f, 25.0f}, true, {3.75f, -100.0f, -22.2f}, {0.287f, 0.954f, 0.075f}, {0, 0, 1}, 0.82f, 0.82f},
    {true, true, 0, {0.396f, 0.913f, 0.099f}, {-0.917f, 0.398f, 0}, {37.2f, 15.0f, -16.3f}, {0.396f, 0.913f, 0.099f},
     {221.0f, 440.0f, 29.7f}, true, {11.1f, -45.0f, -22.7f}, {0.396f, 0.913f, 0.099f}, {0, 0, 1}, 0.80f, 0.80f},
    {true, true, 0, {0.284f, 0.957f, 0.0596f}, {-0.959f, 0.285f, 0}, {31.0f, -5.0f, -11.1f}, {0.284f, 0.957f, 0.0596f},
     {200.0f, 590.0f, 22.0f}, true, {15.3f, -58.0f, -14.4f}, {0.284f, 0.957f, 0.0596f}, {0, 0, 1}, 0.85f, 0.85f},
    // Beam saber (vr195 dump, bone 0): a hilt 31 cm long, 2.4 cm round, along (0.368, 0.921, 0.114) from its pommel
    // (y -84) to its emitter (y 60); the game's fist at its middle (24.4, -1.1, -14.3, on the hilt's line); the other
    // hand stacked under it (10 cm, as on the katana); the beam on 82 cm from the fist.
    {true, true, 0, {0.368f, 0.921f, 0.114f}, {-0.928f, 0.371f, 0}, {24.4f, -1.1f, -14.3f}, {0.368f, 0.921f, 0.114f},
     {171.6f, 367.3f, 31.3f}, true, {6.0f, -47.2f, -22.2f}, {0.368f, 0.921f, 0.114f}, {0, 0, 1}, 0.80f, 0.80f},
    // Flamethrower (vr195 dump, bone 0): barrel +x, top +y; its body x 3 to 231 (the nozzle x 219-231, y 13-38), the
    // pistol grip x 27-63 down to y -30 (the game's fist at 24.4, -1.1, -14.3, as on every weapon), its tank under the
    // body in front of the grip (x 63-90, y -65 to 25); the other hand cups the body's front under the barrel (x 147-159,
    // its floor at y 17 to 23 from x 144 to 172, z -28 to -3), palm up, thumb forward, as the submachine gun's; the
    // game's own left hand (group 38) is taken instead when it lies within 4 cm of it. Session 14 (vr197): its centre
    // at y 3 left the palm 4.7 cm under the body, as the submachine gun's; at y 26 the palm lies under the floor.
    // 0.1.12 (owner 204: "does heather hold the fucking flamethrower like a pistol in silent hill 3?"; 0.1.11's notes
    // called it "held like a pistol", its other hand under the nozzle's end): the game fires it from the hip in both
    // hands, her left hand under the body just ahead of the tank (a PC playthrough, "Silent Hill 3- Secret Weapons" at
    // 0:14-0:18; the game's own left hand, group 38, read at 112.5 32.4 -20.9, where its submachine gun's lies too: one
    // stance for both, vr578): the other hand's cup moved 7 cm back to there (with its fitted place's -7.4 along: 112.6),
    // its palm clear of the tank's front (x 90).
    {true, false, 0, {1, 0, 0}, {0, 1, 0}, {24.4f, -1.1f, -14.3f}, {0.21f, 0.978f, 0}, {231.0f, 26.0f, -20.0f}, true,
     {120.0f, 26.0f, -18.0f}, {1, 0, 0}, {0, 1, 0}, 0.80f, 0.70f, 0.15f},
};
const Hold* hold_of(int w) {
    const int p = profile_of(w);
    return p >= 0 && kHolds[p].known ? &kHolds[p] : nullptr;
}

// Testing (0.1.7, the rig's grip pictures): SH3_SECOND_TEST="frame:profile,dx,dy,dz,curl,thumb;..." each entry from its
// game frame on, for its profile: the second hand moved dx dy dz (model units) from its point, its fingers' curl and
// its thumb's (-1: the hold's own). Entries in frame order; the latest begun is used, logged as it begins.
struct SecondTest {
    int from, profile;
    Vec3 shift;
    float curl, thumb;
};
const SecondTest* second_test(int profile) {
    static SecondTest tests[48];
    static int n = -1, last[kProfiles];
    if (n < 0) {
        n = 0;
        for (int& l : last) l = -1;
        const char* s = getenv("SH3_SECOND_TEST");
        while (s && *s && n < 48) {
            SecondTest t{};
            if (std::sscanf(s, "%d:%d,%f,%f,%f,%f,%f", &t.from, &t.profile, &t.shift.x, &t.shift.y, &t.shift.z, &t.curl,
                            &t.thumb) == 7)
                tests[n++] = t;
            s = std::strchr(s, ';');
            if (s) s++;
        }
    }
    int at = -1;
    for (int i = 0; i < n; i++)
        if (tests[i].profile == profile && tests[i].from <= rt_frame) at = i;
    if (profile >= 0 && profile < kProfiles && at != last[profile]) {
        last[profile] = at;
        if (at >= 0)
            rt_log("VR: frame %d: second hand test %d (profile %d): moved %.1f %.1f %.1f, curl %.2f, thumb %.2f", rt_frame,
                   at, profile, tests[at].shift.x, tests[at].shift.y, tests[at].shift.z, tests[at].curl, tests[at].thumb);
    }
    return at >= 0 ? &tests[at] : nullptr;
}

// Where the shot leaves the gun (the held bone's model units): the hold's tip, but the handgun's muzzle is the front
// of its slide (bone 1, x 137.0 round y 38.1, z -13.1; see kHolds' measurements), 7 cm past its tip. Only the shot's
// line takes it (gun_ray: the shot's origin, so the game's flash, and the guide dot). The tip stays where it was for
// the weapon's reach (the wall probe, the club's capsule): build 223 put the tip itself on the slide's front face, and
// the probe's last sample then met the gun's own surface, read as a wall: the gun was held back from nothing all
// the time (vr278, vr281: drawn low and pulled back; vr277 with the old tip, whole in the hand).
Vec3 muzzle_point(const Hold* h) { return h == &kHolds[0] ? Vec3{137.0f, 38.1f, -13.1f} : h->tip; }

// Each weapon's shape as a few capsules (model units, the held bone's): her fingers close round them and stop on them
// (LIST 20, Half-Life: Alyx's fingers, on weapons too: the hand holding it wraps its real grip, the other hand's
// fingers stop on it where they touch it, with the touch's tick), and the probes take what the depth shows of them for
// the weapon itself, not the world (the weapon against the world: its own probes, sh3vr_body.cpp).
struct Cap {
    Vec3 a, b;
    float r;
};
constexpr int kCapMax = 8;
struct Shape {
    int n;
    Cap c[kCapMax];
};
// The grips from their cross-sections (session 5, scratchpad grip_slices.py: the faces' edges cut at each height):
// - Handgun: 31-32 units front to back and 20 across from y -20 to 12 (z -25.6 to -2.5, its centre drifting from -16 at
//   the bottom to -12 at the top), raked along (0.21, 0.978): a round capsule is too thin front to back, so the grip is
//   two capsules side by side along its depth (its back strap's half and its front strap's half), 10 units round each.
// - Submachine gun: its grip 24-27 units deep and only 10.7 across (z -17 to -6), so three thin capsules along its
//   depth; its magazine below (15 x 7.5) one more.
const Shape kShapes[kProfiles] = {
    // Handgun: the slide and barrel (y 25-50), the grip's back and front halves along its rake, the trigger guard's
    // floor.
    {4, {{{24, 37, -13.9f}, {100, 36, -13.9f}, 12}, {{30.6f, -22, -15.5f}, {39.6f, 20, -12.0f}, 10},
         {{41.6f, -22, -15.5f}, {50.6f, 20, -12.0f}, 10}, {{56, 2, -13.9f}, {76, 9, -13.9f}, 3}}},
    // Shotgun (y down): the barrel over its magazine tube, the pump, the receiver's upper and lower halves, the trigger
    // guard's floor, the stock's grip, the stock.
    {7, {{{-140, 4, 0}, {0, 4, 0}, 9}, {{-120, 18, 0}, {-30, 18, 0}, 9}, {{-250, 2, 0}, {-140, 2, 0}, 7},
         {{-250, 14, 0}, {-140, 14, 0}, 7}, {{-240, 33, 0}, {-212, 33, 0}, 3}, {{-272, 20, 0}, {-282, 50, 0}, 9},
         {{-300, 25, 0}, {-385, 45, 0}, 14}}},
    // Submachine gun: the receiver (y 28-62, 5 cm wide), the grip in three along its depth, the magazine under it, the
    // trigger guard's floor.
    {6, {{{-36, 45, -9.5f}, {114, 45, -9.5f}, 15}, {{32.7f, -18, -12.4f}, {37.1f, 24, -9.4f}, 5.4f},
         {{40.4f, -18, -12.4f}, {44.8f, 24, -9.4f}, 5.4f}, {{48.0f, -18, -12.4f}, {52.4f, 24, -9.4f}, 5.4f},
         {{40.5f, -42, -13.4f}, {44.5f, -19, -13.4f}, 7}, {{58, 7, -10.6f}, {80, 9, -10.6f}, 3}}},
    // Stun gun: its box (13 x 6 x 3.8 cm) along its long axis.
    {1, {{{25.0f, -39.7f, -9.7f}, {54.6f, 19.1f, -13.1f}, 13}}},
    // Knife: the handle, the blade.
    {2, {{{35.8f, -20, -13.25f}, {51.2f, 30, -7.9f}, 8}, {{54, 40, -6}, {70.5f, 98, -0.5f}, 5}}},
    // Steel pipe: the tube, its elbow in two.
    {3, {{{3.75f, -110, -22.2f}, {124, 300, 9.15f}, 9.8f}, {{124, 300, 9.15f}, {136, 365, 15}, 11},
         {{136, 365, 15}, {114, 392, 26}, 9}}},
    // Katana: the handle, the guard, the blade along the handle's line.
    {3, {{{10, -65, -23}, {42, 38, -15}, 9}, {{40, 45, -12}, {48, 47, -12}, 17}, {{48, 50, -12}, {221, 440, 29.7f}, 4}}},
    // Maul: the shaft, the spiked head.
    {2, {{{14.7f, -62, -14.5f}, {166, 460, 17.25f}, 7.2f}, {{200, 545, 25}, {200, 546, 25}, 40}}},
    // Beam saber: the hilt, the beam.
    {2, {{{-1.0f, -80, -26}, {48, 58, -10}, 12}, {{48, 58, -10}, {171.6f, 367.3f, 31.3f}, 4}}},
    // Flamethrower: the body and nozzle, the pistol grip, the tank.
    {3, {{{5, 45, -10}, {228, 26, -20}, 20}, {{30, -25, -11}, {40, 15, -11}, 8}, {{77, -58, -15}, {78, 18, -15}, 12}}},
};

// ---------------------------------------------------------------- the weapon's place this frame (tracking)

Quat quat_axis(Vec3 axis, float angle) {
    const Vec3 a = normalized(axis);
    const float s = std::sin(angle * 0.5f);
    return {a.x * s, a.y * s, a.z * s, std::cos(angle * 0.5f)};
}
// The rotation whose columns are the unit axes x, y, z (a right-handed frame).
Quat quat_of_axes(Vec3 x, Vec3 y, Vec3 z) {
    const float m00 = x.x, m11 = y.y, m22 = z.z, tr = m00 + m11 + m22;
    Quat q;
    if (tr > 0) {
        const float s = std::sqrt(tr + 1.0f) * 2.0f;
        q = {(y.z - z.y) / s, (z.x - x.z) / s, (x.y - y.x) / s, 0.25f * s};
    } else if (m00 > m11 && m00 > m22) {
        const float s = std::sqrt(1.0f + m00 - m11 - m22) * 2.0f;
        q = {0.25f * s, (y.x + x.y) / s, (z.x + x.z) / s, (y.z - z.y) / s};
    } else if (m11 > m22) {
        const float s = std::sqrt(1.0f + m11 - m00 - m22) * 2.0f;
        q = {(y.x + x.y) / s, 0.25f * s, (z.y + y.z) / s, (z.x - x.z) / s};
    } else {
        const float s = std::sqrt(1.0f + m22 - m00 - m11) * 2.0f;
        q = {(z.x + x.z) / s, (z.y + y.z) / s, 0.25f * s, (x.y - y.x) / s};
    }
    const float n = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return {q.x / n, q.y / n, q.z / n, q.w / n};
}
// The shortest turn taking unit `from` to unit `to`.
Quat quat_arc(Vec3 from, Vec3 to) {
    const Vec3 c = cross(from, to);
    const float d = dot(from, to);
    if (d < -0.9999f) return quat_axis(std::fabs(from.x) < 0.9f ? cross(from, Vec3{1, 0, 0}) : cross(from, Vec3{0, 1, 0}), kPi);
    const float w = 1.0f + d;
    const float n = std::sqrt(c.x * c.x + c.y * c.y + c.z * c.z + w * w);
    return {c.x / n, c.y / n, c.z / n, w / n};
}

// ---------------------------------------------------------------- the game's own grips (session 5)
//
// The owner: "i see the thumb clipping through the gun. i need proper grip poses for every gun/grip point". Heather's
// model has a rigid gripping hand made for each weapon (her parts' groups, GAME_FACTS.md): play shows her right hand
// group 12 and her left 13 empty, and with a weapon the game swaps in that weapon's own: the handgun's right hand 14,
// the knife's 15, the stun gun's 16, the katana's 24; both hands for the shotgun (18 right, 19 left on the pump), the
// submachine gun (21, 22), the maul (27, 28) and the steel pipe (30, 31) (run vr49's shown groups at each equip). The
// game holds the weapon against her hand bone where that hand fits its grip, thumb and fingers round it as Team Silent
// made them. VR shows the same hand on the weapon and keeps the same place: her hand bone in the weapon's held bone,
// read from the game's own pose of both (her hand from sh3vr_ik.cpp's copy of the game's pose, the weapon from its
// palette before VR moves it), taken once it has held still for 8 frames. Guns keep the barrel on the controller's
// pointing with the hand at the controller (the hand turned as the game's grip has it); the melee weapons and the stun
// gun are held by the hand at the controller as the game holds them. A left-handed player's main hand (the game's
// hands are a right-handed player's) and the hands without one of these keep the finger hand.
struct NativeGroups {
    int right, left;
};
const NativeGroups kNativeGroup[kProfiles] = {{14, -1}, {18, 19}, {21, 22}, {16, -1}, {15, -1}, {30, 31}, {24, -1}, {27, 28},
                                             {34, -1}, {37, 38}};  // session 13: the beam saber, the flamethrower
struct NativeGrip {
    bool have = false;
    Vec3 o, ax[3];             // her hand bone in the weapon's held bone: its origin (model units), its axes (unit)
    Vec3 palm;                 // the controller's grip point there (the fist's centre, model units)
    Vec3 last_o, last_ax[3];   // last frame's reading, and how many frames it has held still
    int still = 0;
    int seeded = 0;  // (session 56) known before it is read: 1 her hand bone itself, 2 kept from an earlier game
};
NativeGrip native[kProfiles][2];       // by profile, [kLeft] [kRight]
int native_shown[2] = {-1, -1};  // this frame: the group shown for each hand (sh3.c's part draw asks)

int native_group_of(int profile, int h) {
    if (profile < 0 || profile >= kProfiles) return -1;
    return h == kRight ? kNativeGroup[profile].right : kNativeGroup[profile].left;
}
// The native grip for hand h on the weapon of `profile`, when read and usable (a right-handed player).
// 0.1.7 (owner messages 129, 133: "weapon grips should look natural and accurately fitted to the guns", "whichever
// looks best"): a hand on a weapon with the game's own gripping hand is placed where the game holds it (its hand bone in
// the weapon's), and drawn either as that rigid hand (as Team Silent made it for the third-person view: vr302, the
// trigger finger straight past the trigger, the other fingers loose) or as her finger hand there, its fingers closed on
// the weapon and the trigger finger following the controller's trigger: kFingerHandOn says which, by profile.
// vr303: her finger hand round the old measured hold sat 3 cm ahead of the grip, its fingers closed on air.
// Testing: SH3_GRIP_HAND=0 her finger hand at the measured hold (the old way), 1 the game's own hand on every weapon
// that has one, 2 her finger hand at the game's place on every weapon (the rig's comparisons).
// Chosen from the rig's pictures (vr302 the game's hands, vr309 her finger hand at the game's place): the guns take her
// finger hand (her fist closed round the grip, the trigger finger at the trigger; the game's own has it straight past the
// trigger and the other fingers loose); the knife keeps the game's hand (her fingers splayed through its thin handle),
// and the pipe, katana, maul and beam saber too (alike either way, the game's made for them).
// 0.1.8 (owner messages 146-148: "by default though, make ALL guns and weapons/melee etc, grip properly and accurately",
// the fingers' collision "guns/weapons/melee weapons, etc."): every weapon in her finger hand, each finger closing on the
// weapon's own shape (sh3vr_shape.cpp) at its fitted place (the game's rigid hands do not close on the weapon in VR:
// the knife's fingers stood through its handle, the katana's past its grip, as the rig's pictures showed).
bool kFingerHandOn[kProfiles] = {true, true, true, true, true, true, true, true, true, true};
int grip_hand_test() {
    static int t = -2;
    if (t == -2) t = getenv("SH3_GRIP_HAND") ? atoi(getenv("SH3_GRIP_HAND")) : -1;
    return t;
}
bool finger_drawn(int profile) {
    const int t = grip_hand_test();
    if (t == 0 || t == 2) return true;
    if (t == 1) return false;
    return profile >= 0 && profile < kProfiles && kFingerHandOn[profile];
}
const NativeGrip* native_of(int profile, int h) {
    if (opt.left_handed || native_group_of(profile, h) < 0 || grip_hand_test() == 0) return nullptr;
    return native[profile][h].have ? &native[profile][h] : nullptr;
}
// 0.1.8: the main hand's own grip, the game's (its right hand's, read once it holds still). A left-handed player's main
// hand holds each weapon as the mirror image of it across the weapon's middle (main_hand_pose, build_frame: the game's
// hands are a right-handed player's, the weapon itself is never mirrored), so a left hand sits on every weapon as the
// right hand does, its trigger finger on the trigger; before 0.1.8 it kept the measured hold (3 cm off the grip).
int grip_fit_mode();
const NativeGrip* main_native(int profile) {
    if (!opt.left_handed) return native_of(profile, kRight);
    if (grip_fit_mode() == 0 || native_group_of(profile, kRight) < 0 || grip_hand_test() == 0) return nullptr;
    return native[profile][kRight].have ? &native[profile][kRight] : nullptr;
}

// Session 56 (build 382's vr1235: at each weapon's first draw in a game her palm as drawn lay 1.9 to 14.7 mm in the
// weapon for 3 to 8 frames, to the very frame the game's own grip was read (capture_native, once the game's hand has
// held still 8 frames), the weapon at 0.1.7's measured hold till then): a weapon the game holds by its root (its held
// bone 0: every weapon but the shotgun) is drawn on her right hand bone itself (every reading on the rig: her hand bone
// at its origin, its axes the weapon's), so its grip is known before it is read; and each grip read is kept in the
// game's folder (sh3quest_grips.bin) for the next game. Either is read again as the game holds the weapon, and the
// reading taken (logged where it differs). SH3_SHAPE_FILE=0: none kept or read, as the weapons' shapes.
bool grips_file_on() {
    static const bool on = !(std::getenv("SH3_SHAPE_FILE") && std::atoi(std::getenv("SH3_SHAPE_FILE")) == 0);
    return on;
}
constexpr char kGripsMagic[8] = {'S', 'H', '3', 'Q', 'G', 'R', 'P', '1'};
void save_grips() {
    if (!grips_file_on()) return;
    char path[600], tmp[620];
    std::snprintf(path, sizeof path, "%s/sh3quest_grips.bin", rt_game_dir);
    std::snprintf(tmp, sizeof tmp, "%s.new", path);
    int32_t count = 0;
    for (int p = 0; p < kProfiles; p++)
        for (int h = 0; h < 2; h++) count += native[p][h].have && native[p][h].seeded != 1 ? 1 : 0;
    FILE* fp = std::fopen(tmp, "wb");
    if (!fp) {
        rt_log("VR native grip: the game's own grips could not be kept for the next game: %s not written", tmp);
        return;
    }
    bool ok = std::fwrite(kGripsMagic, 1, 8, fp) == 8 && std::fwrite(&count, 4, 1, fp) == 1;
    for (int p = 0; p < kProfiles && ok; p++)
        for (int h = 0; h < 2 && ok; h++) {
            const NativeGrip& n = native[p][h];
            if (!n.have || n.seeded == 1) continue;
            const int32_t ph[2] = {p, h};
            const float v[15] = {n.o.x,     n.o.y,     n.o.z,     n.ax[0].x, n.ax[0].y, n.ax[0].z, n.ax[1].x, n.ax[1].y,
                                 n.ax[1].z, n.ax[2].x, n.ax[2].y, n.ax[2].z, n.palm.x,  n.palm.y,  n.palm.z};
            ok = std::fwrite(ph, 4, 2, fp) == 2 && std::fwrite(v, 4, 15, fp) == 15;
        }
    ok = std::fclose(fp) == 0 && ok;
    if (ok) {
        std::remove(path);
        ok = std::rename(tmp, path) == 0;
    }
    if (!ok) {
        std::remove(tmp);
        rt_log("VR native grip: the game's own grips could not be kept for the next game: %s not written whole", path);
        return;
    }
    rt_log("VR native grip: frame %d: the game's own grips kept for the next game: %d in %s", rt_frame, (int)count, path);
}
void load_grips() {
    if (!grips_file_on()) return;
    char path[600];
    std::snprintf(path, sizeof path, "%s/sh3quest_grips.bin", rt_game_dir);
    FILE* fp = std::fopen(path, "rb");
    if (!fp) {
        rt_log("VR native grip: none kept from an earlier game (%s)", path);
        return;
    }
    char magic[8];
    int32_t count = 0;
    bool ok = std::fread(magic, 1, 8, fp) == 8 && std::memcmp(magic, kGripsMagic, 8) == 0 &&
              std::fread(&count, 4, 1, fp) == 1 && count >= 0 && count <= kProfiles * 2;
    int32_t ph[kProfiles * 2][2];
    float v[kProfiles * 2][15];
    for (int i = 0; i < count && ok; i++) {
        ok = std::fread(ph[i], 4, 2, fp) == 2 && std::fread(v[i], 4, 15, fp) == 15 && ph[i][0] >= 0 &&
             ph[i][0] < kProfiles && ph[i][1] >= 0 && ph[i][1] <= 1;
        for (int k = 0; k < 15 && ok; k++) ok = std::isfinite(v[i][k]);
        for (int a = 0; a < 3 && ok; a++)
            ok = std::fabs(std::sqrt(v[i][3 + a * 3] * v[i][3 + a * 3] + v[i][4 + a * 3] * v[i][4 + a * 3] +
                                     v[i][5 + a * 3] * v[i][5 + a * 3]) - 1.0f) < 0.001f;
        for (int j = 0; j < i && ok; j++) ok = ph[j][0] != ph[i][0] || ph[j][1] != ph[i][1];
    }
    std::fclose(fp);
    if (!ok) {
        rt_log("VR native grip: the grips kept in %s could not be read (cut short or another file): each read as before",
               path);
        return;
    }
    static const char* const kSide[2] = {"left", "right"};
    for (int i = 0; i < count; i++) {
        NativeGrip& n = native[ph[i][0]][ph[i][1]];
        n.o = Vec3{v[i][0], v[i][1], v[i][2]};
        for (int a = 0; a < 3; a++) n.ax[a] = Vec3{v[i][3 + a * 3], v[i][4 + a * 3], v[i][5 + a * 3]};
        n.palm = Vec3{v[i][12], v[i][13], v[i][14]};
        n.have = true, n.seeded = 2, n.still = 0;
        rt_log("VR native grip: %s, %s hand: kept from an earlier game (the fist's centre at %.1f %.1f %.1f), read again "
               "as the game holds it", kWeapons[ph[i][0]].name, kSide[ph[i][1]], n.palm.x, n.palm.y, n.palm.z);
    }
}
// The weapons the game holds by a bone of their own, not their root: where its right hand bone lies in that bone (its
// origin, model units, and its first two axes; every reading on the rig the same, vr1235 to vr1238). Session 56 (vr1237,
// a first game: the shotgun, held by its bone 1, drawn 3 frames at 0.1.7's measured hold before its grip was read, her
// palm 11.6 mm in it). Read again as the game holds it, as every grip known before it is read.
struct KnownGrip {
    int profile, bone;
    float o[3], ax0[3], ax1[3];
};
const KnownGrip kKnownGrips[] = {
    {1, 1, {-290.947266f, 12.985352f, -25.753906f}, {0.918197f, 0.356984f, 0.171687f}, {0.354059f, -0.933968f, 0.048433f}},
    // (the shotgun; vr1277)
};
// (each frame, from place_weapon, till done: the kept grips read once, then every weapon held by its root given her
// right hand bone's grip once her hand's model is read, and those in kKnownGrips theirs)
void seed_natives() {
    static bool loaded = false, ruled = false;
    if (!loaded) loaded = true, load_grips();
    if (ruled || grip_hand_test() == 0) return;
    Vec3 a0[3], o0;
    if (!ik_hand_bone_for_pose(kRight, Pose{}, a0, o0)) return;
    ruled = true;
    const Vec3 l = Vec3{dot(o0 * -1.0f, a0[0]), dot(o0 * -1.0f, a0[1]), dot(o0 * -1.0f, a0[2])} * kUnitsPerMetre;
    int n = 0, nk = 0;
    for (int p = 0; p < kProfiles; p++) {
        NativeGrip& g = native[p][kRight];
        const Hold& hd = kHolds[p];
        // (as capture_native takes one: the fist within 8 cm of the measured one on a gun, 12 on the rest)
        const float limit = (kWeapons[p].kind == kGun ? 0.08f : 0.12f) * kUnitsPerMetre;
        if (g.have || kNativeGroup[p].right < 0 || !hd.known) continue;
        Vec3 o{}, ax[3] = {Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, 0, 1}};
        if (hd.bone != 0) {
            const KnownGrip* k = nullptr;
            for (const KnownGrip& kg : kKnownGrips)
                if (kg.profile == p && kg.bone == hd.bone) k = &kg;
            if (!k) continue;
            o = Vec3{k->o[0], k->o[1], k->o[2]};
            ax[0] = normalized(Vec3{k->ax0[0], k->ax0[1], k->ax0[2]});
            ax[2] = normalized(cross(ax[0], Vec3{k->ax1[0], k->ax1[1], k->ax1[2]}));
            ax[1] = cross(ax[2], ax[0]);
        }
        const Vec3 palm = o + ax[0] * l.x + ax[1] * l.y + ax[2] * l.z;
        if (length(palm - hd.palm) > limit) continue;
        g.o = o;
        for (int a = 0; a < 3; a++) g.ax[a] = ax[a];
        g.palm = palm;
        g.have = true, g.seeded = 1, g.still = 0;
        (hd.bone != 0 ? nk : n)++;
    }
    rt_log("VR native grip: %d weapons held by their root on her right hand bone and %d by a bone of their own where the "
           "game holds them (kKnownGrips), their grips known before they are read (the fist's centre at %.1f %.1f %.1f "
           "in her hand bone)", n, nk, l.x, l.y, l.z);
}
// The second hand moved by the hold's second_nudge, which is set for the main hand at the game's own place (its fist
// there lies about 3 cm behind the measured hold's; mirrored for a left-handed player, main_native).
Vec3 second_nudge(int profile) {
    if (profile < 0 || profile >= kProfiles) return Vec3{};
    if (const SecondTest* t = second_test(profile)) return t->shift;
    return main_native(profile) ? kHolds[profile].second_nudge : Vec3{};
}

// ---------------------------------------------------------------- the hands' fitted places (0.1.8)
//
// Owner message 146 ("why is the default grip positions not actually perfect off the bat? ... the fuckin finger isnt
// even on the trigger and two hand grip hand is still a bit off"): 0.1.7 drew her finger hand where the game holds each
// gun (its own rigid hand's bone), but that hand is made for the third-person view. At its place her fist's centre lies
// on the handgun's back strap, so her fingers closed inside the grip (none came round its front), her palm stood behind
// it and her trigger finger stopped behind the trigger (the 0.1.7 rig's own pictures, vr309 and vr313, show it, as the
// owner's video does: the hand low on the grip). VR games pose a hand on a grab point and close each finger until it
// meets the object's shape, the trigger finger on its own trigger pose (HurricaneVR's grab points, Auto Hand's grab
// solver, Meta's hand grabs): so each gun's hands here are placed by a fit of her own hand (her fingers and palm as
// drawn, sh3vr_body.cpp body_grip_fit) against the weapon's own shape (its mesh as drawn, sh3vr_shape.cpp; kShapes'
// capsules only where that is not built) and its trigger (kTriggers): her knuckles
// and palm out of it, her palm against it, every finger starting clear and closing round it, the trigger finger's pad
// on the trigger's blade, the other hand's fingers round the weapon and the main hand's fingers. The search
// (SH3_GRIP_FIT=1 on the PC rig, fit_step: about 64,000 places and turns a hand) found the places below; the game uses
// them as they are, with no search on the headset. A place: the hand moved (model units) and turned (degrees about the
// weapon's right, then about the grip's own line) from where 0.1.7 put it, about its fist's centre. The main hand's
// fist's centre stays at the controller's grip point (the weapon moved against it by the shift); the turn turns the
// hand on the weapon, which keeps 0.1.7's way on the controller (build_frame): a gun aims where it aimed.
struct GripPlace {
    Vec3 shift;
    float pitch = 0, roll = 0;
    // Session 54 (owner 232; vr1153: the other hands' wrists past their range, the flamethrower's 297%, the handgun's
    // 248%, bent to the side; a turn about the weapon's right and about the grip's line never turns a hand about its own
    // palm, the way a wrist bends to the side): the other hand's turn across its palm, first, about the hold's palm
    // (degrees; place_turn). The main hands' 0.
    float yaw = 0;
};
// By profile: the main hand from the game's own place (once read; mirrored for a left-handed player); the weapons held in
// the fist keep 0.1.7's place along their handle (main_fit). 0.1.10 (owner 172: the guns' grips through her palm):
// fitted with her hand as drawn (SH3_GRIP_FIT=1; body_grip_fit's score: her drawn palm against the weapon and never more
// than 1 mm in, every finger closing round it, the trigger finger's pad on the trigger the whole pull; body_grip_mesh:
// her whole hand as drawn, every finger as drawn there, at least 0.2 mm out of the weapon). The handgun's main hand: the
// search at every turn about its grip (session 38, build 291, vr516; 0.1.8's turn, 52 degrees round from that place, held
// the grip across the middle of her palm) found {{17.7, -16.1, 10.5}, 20, 0}, clear but at the foot of the grip, her index
// rising 16 degrees to the trigger (vr517); then the climb up the grip's line from there, a fine search at each 2 mm
// (build 296, SH3_FIT_CLIMB, vr525), its highest: 20 mm up, the web of her hand under the slide's tang, her index 8
// degrees up to the trigger (none found from 22 mm up). Every other weapon fitted again on build 296 (vr526: the
// in-play thumb resting on her drawn skin, the trigger finger's rise weighed, the guns' main hands at every turn about
// their grips; the knife's, katana's and maul's places before no longer clear); the stun gun's the same as before.
// (Before: shotgun {{3.9, 1.3, 2.5}, -16, -16}, submachine gun {{22.4, -0.7, 9.4}, -8, -4}, knife {{7.3, -3.0, 6.5}, -8,
// 28}, steel pipe {{-0.9, -0.2, 6.0}, -12, 20}, katana {{-0.8, 0.3, -0.3}, -16, 36}, maul {{-4.9, 1.4, 0.2}, -12, -12},
// beam saber {{-6.2, 2.3, -0.6}, -16, 8}.) The flamethrower's kept from build 292 (vr517: 0.2 mm off it as played):
// vr526's {{12.5, -15.7, 2.7}, 20, -152}, 0.2 mm in the fit, came 6.8 mm into it as played (her thumb resting closed on
// her drawn skin) with her wrist bent 147 degrees (vr530, vr533). Every place is now taken from the pictures as played
// (the hand as drawn, by bone and by triangles), the fit's own reading the search's alone (SH3_FIT_PLAY=1 makes them
// one, build 301). (0.1.8's, build 266, vr400, against the
// hand model's palm: handgun {{25.5, -3.5, -8.0}, -4, -52}, shotgun {{-3.5, 5.5, 14.0}, -4, -32}, submachine gun
// {{15.0, 0.0, -9.0}, -8, -44}, stun gun {{31.9, 20.9, 0.8}, -16, 12}, knife {{1.4, -15.6, 0.1}, -16, 4}, steel pipe
// {{9.4, 23.6, -3.7}, -12, 20}, katana {{7.1, 21.9, -3.3}, -8, 12}, maul {{-12.4, -22.2, -3.8}, -20, -28}, beam saber
// {{-13.4, -24.1, 1.7}, -16, 40}, flamethrower {{10.0, -19.5, -3.0}, 0, 36}.)
// 0.1.11 (session 38, owners 183-186: every hold as natural as can be, the game's own models of her holding each weapon
// the reference, not a copy; the guns' grips kept unless clearly better): the game's own hand (place 0, its rigid hand
// groups drawn, SH3_GRIP_HAND=1, vr578) holds each melee weapon and the stun gun turned as the player's real hand is
// (its swing 0); 0.1.10's places were turned 20 to 48 degrees off it, her wrist swung to match. Each main hand searched
// round the game's own place, turned at most 8 degrees from it (SH3_FIT_TURN=8, vr576/577), at the game's turn alone
// where that was clear (SH3_FIT_TURN=0, vr583/584). Read as played (vr591/vr592), the steel pipe's and maul's came 0.3
// to 1.4 mm in at her wrist's blended skin: that skin moves with her arm as drawn, and the fit reads it as played only
// round the place her arm is drawn at; each searched again round its own place, her whole hand 0.4 mm off (SH3_FIT_SKIN,
// vr595/vr596; each 0.5 mm off as played), its other hand fitted with it. Three kept at 0.1.10's: the right-handed
// katana's handle ran back through her forearm at every place found off the game's turn (vr588, 16 degrees about the
// blade's right: 10 mm in, 6 cm behind her wrist, in every picture; at the game's own turn her palm 3.9 mm in, and
// nothing clear round it, vr583/vr593); the right-handed beam saber's other hand found no place beside a main hand at
// the game's turn (vr591, vr597: 24 mm into it); the left-handed beam saber's hilt came 5.4 mm into her forearm in some
// views (vr596: her body turns with her head, her forearm with it). The flamethrower's 0.1.10 hand was flipped (swing 156),
// its forearm 6.4 mm in the gun's body: none was found within 8 degrees (vr580/581, vr585; the slices, vr582: her index
// in the body's underside, its first bone in the grip); within 24 (vr586/587), a pistol hold on the grip behind the
// tank, her thumb up the frame's back, her forearm 24 mm out of the gun as played. The guns' (handgun, shotgun,
// submachine gun) unchanged: within 8 degrees of the game's the search found none clear, or one near the same.
// (0.1.10's: stun gun {{26.1, -12.8, 5.0}, -32,
// 16}, knife {{18.3, -5.9, 2.5}, -20, 32}, steel pipe {{10.6, -3.5, 4.6}, -24, 40}, katana {{2.2, -0.5, -2.1}, -8, 48},
// maul {{6.1, -2.0, 4.0}, 4, -28}, beam saber {{5.0, -1.8, 0.5}, -20, 32}, flamethrower {{16.0, -5.2, 0.7}, 12, -168};
// left-handed: stun gun {{26.0, -12.9, 2.5}, -4, 24}, knife and steel pipe the right-handed places, katana {{4.7, -1.5,
// 0.0}, 0, 40}, maul {{6.1, -2.0, 4.0}, 12, -36}, beam saber {{10.1, -4.2, 5.6}, -28, 44}, flamethrower {{16.6, -1.5,
// -4.3}, 16, -160}.)
// 0.1.11 (session 40, owner 193: "FORCE all hands to be in the proper position by default this update"; the owner's
// headset video: from behind the handgun her palm lay on the grip's right panel, its back strap bare, the hand looking
// apart from the gun): the handgun's main hand moved 1.2 cm back, 0.3 cm up and 1.9 cm across onto the back strap, each
// place tried as played (SH3_PLACE, vr636-vr638, vr651: from the eyes, close, raised, from the side, from its left,
// low): the web of her hand and her thumb's root round the back strap, her thumb along the frame's left side, her index
// inside the trigger guard on the trigger and her other fingers round the front strap (vr651 p0); every finger clear of
// the gun as drawn (0.5 mm and more), her palm 3.4 mm into the grip's right panel and the skin blended between her bones
// 10 mm in (both under her hand, unseen in every view). 2.5 cm back (vr638 p0, the back strap as covered)
// her index could not reach the trigger: from the gun's left it came out through the grip's front below the trigger
// (8.4 mm into the frame, vr640). Further across (vr651 p1) her index's root went into the frame; further forward
// (vr651 p2-p4) her palm went 4 to 9 mm into the panel, and less across the back strap showed again. Rolled either way her
// thumb stood up off the frame or her fingers went into the grip (vr638). Its other hand moved by the same (build 327)
// read 70.6 mm in her main hand right-handed and 64.0 left-handed (vr654/vr655: a false depth, hand_skin_between now
// counts a vertex in the other hand only within 3 cm of its skin; then 24.2 and 29.3 mm, vr662/vr663: its thumb up the
// grip's left side where her main thumb lies): fitted again with this main hand (SH3_FIT_SECOND, SH3_FIT_PLAY, her whole
// hand 0.4 mm off, vr664/vr665), cupping her main fist from below, its fingers under her main hand's, its palm on the
// grip's lower left, 3.6 mm off her main hand. (0.1.10's: {{16.3, -6.3, 12.5}, -2, -8}, both hands; other hand
// {{-12.1, -14.1, -5.3}, -32, -24}, left-handed {{-7.1, -12.2, -3.5}, -32, -28}; build 327's {{-18.2, -12.6, -14.8},
// -32, -24}, left-handed {{-13.2, -10.7, -13.0}, -32, -28}.)
// 0.1.12 (session 54, owner 232: every wrist within its range): the grip pose lays her hand's along axis on the grip's
// -Y, square to the handle, where a real hand on a handle points along the controller's aim ray (about 30 degrees
// above it on the Quest); hands placed near -Y bent 60 to 87 degrees toward the little finger at every elbow place
// (vr1144: 109 of 212 hands past range in pics383). The shotgun's, stun gun's and knife's main hands turned toward the
// aim about the grip's right (vr1153/vr1154: the shotgun 180% of its range to 97, the stun gun 170 to 73, the knife 87;
// the stun gun at 30 took her forearm 6.7 mm into it in one two-hand pose, vr1158, so 24: vr1160, 82%, 7.6 mm off);
// the maul's and beam saber's refitted with her wrist weighed as her arm will draw it (vr1155, SH3_FIT_STRAIN: the
// maul 125% to 71-94 and its other hand 110 to 80, the beam saber 63 and 54, the hands 6.7 mm apart). The steel pipe's
// and katana's kept (vr1155's refits drew the pipe at 100%, 74 here, and the katana's other hand at 210%). Session 55:
// the shotgun's 30 put her hand 13.4 mm into the receiver and her trigger finger off the trigger in every pull (vr1209,
// read by her hand's clearance, not her wrist alone); turned 4 to 24 in one run (vr1211) her hand stays clear only to 8
// (0.1 mm at rest, 1.5 to 1.7 into the trigger guard at the pulls as every gun's index, the trigger finger on the
// trigger in all 8, her wrist 141 to 160% against 180 at 0; 12 read 1.3 in at rest, 16 6.7, 20 7.9). There her thumb
// rests along the side of the grip, 1.1 mm clear (no wrap clear: its root in the stock or closing past it); moved
// across 2 to 10 units as the handgun's (vr1216/vr1217) her hand went 7.9 to 12.8 mm into the stock, so it stays. (Before:
// shotgun {{4.4, 1.3, 2.5}, -16, -16}, stun gun {{19.5, -9.2, 9.5}, 0, 0}, knife {{10.7, -3.7, 3.7}, 8, -8}, maul
// {{-2.4, 0.5, 2.5}, -4, -4}, beam saber {{5.0, -1.8, 0.5}, -20, 32}.)
// The handgun's (owner 228: "the thumb on pistol still sticking out and not wrapping around it"): at session 40's
// place her thumb's root lay inside the grip, so no wrap was clear and it lay along the frame 14.8 mm into the gun,
// its tip out at the top left of the grip from her eyes (vr1158). 5 units across toward the right panel (vr1164, five
// places tried in one run: 3 units across and three steps toward vr1146's place riding up the frame kept the root
// in) her thumb closes round the back of the grip (0.88 across her palm, its skin 0.6 mm off the gun), nothing sticks
// out from her eyes or the gun's left, the hand covers the grip from behind and the right as before, her index on
// the trigger, her other hand 4.9 mm off her main hand. (Session 40's: {{10.2, -4.8, 3.0}, -1, -4}.) There, in every
// trigger pull, her thumb fell back along the frame, 2.3 mm into the gun (vr1166); 2 more across (vr1168/vr1169: 7 to
// 12 tried) it stays round the grip through the pull left-handed, her forearm 21 mm off the gun, her other hand 5.7 mm
// off her main hand, the wrists as at 8; 12 lays it along the frame again. (With thumb_wrap reading her trigger finger
// fully pulled, sh3vr_body.cpp session 54, the wrap holds through the pull right-handed too.)
GripPlace fit_main[kProfiles] = {
    {{10.2f, -4.8f, 10.0f}, -1.0f, -4.0f},     // handgun (session 40's, 7 across: the thumb round the grip, vr1169)
    {{4.4f, 1.3f, 2.5f}, -8.0f, -16.0f},       // shotgun (vr526's, turned 8 toward the aim: vr1211, clear; 141-160%)
    {{21.8f, -0.7f, 9.4f}, -8.0f, -4.0f},      // submachine gun (vr526: 5.79, index 2 up; 0.3 mm)
    {{19.5f, -9.2f, 9.5f}, 24.0f, 0.0f},       // stun gun (vr583's, turned 24 toward the aim: vr1160, 82%)
    {{10.7f, -3.7f, 3.7f}, 23.0f, -8.0f},      // knife (vr576's, turned 15 toward the aim: vr1154, 87%)
    {{4.9f, -1.8f, 4.5f}, 8.0f, 8.0f},         // steel pipe (vr595, round vr576's, 8 off the game's turn: 5.52; 0.5 mm)
    {{2.2f, -0.5f, -2.1f}, -8.0f, 48.0f},      // katana (0.1.10's, vr526: 6.90; 0.3 mm; see above)
    {{6.2f, -2.1f, 4.5f}, 12.0f, 20.0f},       // maul (vr1155, her wrist weighed: 6.24; 71-94%)
    {{8.9f, -2.9f, -2.1f}, -12.0f, 64.0f},     // beam saber (vr1155, her wrist weighed: 6.08; 68%)
    {{12.0f, -13.0f, 6.5f}, 16.0f, 24.0f},     // flamethrower (vr586, 24 from the game's turn: 3.73; forearm 24 mm)
};
// By profile: the other hand on the second grip (mirrored for a left-handed player), fitted as fit_main with the main
// hand at its place there, its skin also kept off her main hand's as drawn (session 38: hand_skin_between). The
// two-handed melee weapons' other hands: a move and turn from the main hand's mirrored place (second_hand_pose; session
// 38: until then the mirror alone, vr517: the beam saber's 5.8 mm into it, the pipe's 0.2). vr526 (build 296) with
// each main hand at its place above; the shotgun's pump the same as before. Build 297 (SH3_FIT_SECOND, the other hand
// alone): the handgun's round its main hand's place 20 mm higher (vr527; 3.0 mm into the grip there before), the
// submachine gun's front searched at every turn, free of its grip's line (vr528: her palm on the receiver's left side,
// her fingers over its top: owner 178, "who ... holds a smg like that", rejected). Build 299: an other hand that cups
// the weapon (its hold's palm up: the submachine gun's front, the shotgun's pump, the flamethrower's front) is searched
// only round a palm-up place (fit_step's cup rule), and the melee weapons' other hands close every finger round the
// handle, the index too (body_grip_fit; vr530: the maul's index lay straight). vr533 (build 299): the submachine gun's
// front cupped under the receiver's front, her fingers up its side; the pipe's and the maul's every finger round the
// handle (each 1.1 to 1.2 mm in as played before, vr530; now 0.3 to 0.4 mm off). The katana's and beam saber's kept
// (vr533's crowded her main hand). The maul's from vr533 came 3.3 mm into the shaft as played (vr536: its thumb rested
// against her main hand's skin in the fit alone): fitted as played (build 301, SH3_FIT_PLAY=1, vr539), its fingers
// round the shaft from below, the thumb along it. (Before: handgun {{-12.1, -14.1, -5.3}, -24, -24} with the main hand
// at the foot of its grip; submachine gun vr528's {{17.8, 10.2, 14.0}, -32, -84}, 0.1.8's {{0.5, 10.0, 5.0}, -48, 8} 15
// mm into the receiver with her palm as drawn; steel pipe {{11.0, 17.1, 3.2}, 8, -8}; maul {{-2.0, -3.1, 0.0}, 12, -28}
// and vr533's {{-2.0, -3.1, 0.0}, 8, -32};
// flamethrower vr526's {{-1.5, -4.2, 6.0}, -8, 12} with its main hand there. 0.1.8's: handgun {{1.6, -7.7, -2.6},
// -16, -24}, shotgun none (0.1.7's place), flamethrower {{-7.5, 8.0, -1.5}, 28, 12}.)
// 0.1.11 (session 38, with fit_main's 0.1.11 main hands): the other hands those crowded or went into the weapon there
// (vr583/vr584; the right-handed pipe's 10.8 mm in, the maul's 12.3) fitted round their places as played, each with
// its main hand (SH3_FIT_SECOND, SH3_FIT_LOCAL, her whole hand 0.4 mm off: vr592, vr595, vr596), the left-handed steel
// pipe's round 0's turns about its place (SH3_FIT_NARROW, vr598). The left-handed beam saber's, with 0.1.10's main
// hand, fitted with her right forearm kept out (SH3_FIT_ARM=2, SH3_FIT_NARROW, vr598): 0.1.10's ran along the hilt, its
// end 5.1 mm into her forearm in the two-hand stance (vr555/556); vr598's place read 8 to 11 mm off it by the fit's
// estimate, but 5.4 to 6.0 mm in as drawn in the full list (vr601): session 39's place, chosen as played in both of the
// arm's stances, is above fit_main_left (vr604/vr605: 21.5 mm or more off her forearm). The flamethrower's kept: clear
// with its new main hand (vr586/vr587: 0.2 and 0.5 mm, over 1 cm off her main hand). (0.1.10's: steel pipe {{4.0,
// -8.7, 3.0}, 8, -32}, maul {{-5.6, -15.2, 1.8}, 12, -16}; left-handed steel pipe {{4.0, -8.7, 3.0}, 8, -32}, katana
// {{-15.0, -15.5, -1.0}, -8, -12}, maul {{-4.0, -15.2, 2.0}, 12, -8}, beam saber {{2.6, 17.8, 0.2}, 0, 36}.)
// 0.1.12 (owner 204, the game's own two-hand stances; vr708 right-handed, vr709 left-handed, build 331, tilt 60, as
// played, her whole hand 0.4 mm off): the flamethrower's and shotgun's other hands searched again at their new points
// (kHolds: the flamethrower's just ahead of the tank, x 120, her fingers closing round the tank's front under the body;
// the shotgun's on the pump's rear half, x -100: the place before, x -100, had her skin within 0.4 mm of the pump, and
// the search took x -90.5, a fist round the pump's rear half, 5.3 cm ahead of the game's own fist at -111.6). 0.1.11's:
// shotgun {{0, 5, 0}, -16, 0} (both hands), flamethrower {{-7.4, -10.6, 0.1}, 8, 24}, left-handed {{-2.8, -7.9, 4.9},
// 0, 28}, under the nozzle's end.
GripPlace fit_second[kProfiles] = {
    {{-9.0f, -12.8f, -5.2f}, -40.0f, 0.0f},    // handgun (vr664, with its session-40 main hand: 5.46; 3.6 mm off it)
    {{9.5f, 5.0f, -3.0f}, -16.0f, -8.0f},      // shotgun (vr708, at the pump's rear half, x -100: 5.76; 0.6 mm)
    {{5.0f, -14.0f, 5.0f}, -8.0f, 8.0f},       // submachine gun (vr533, cupped under its front: 5.81; 0.5 mm as played)
    {}, {},                                    // stun gun, knife (one hand)
    {{3.4f, -8.1f, -4.0f}, 12.0f, -40.0f},     // steel pipe (vr595, with its main hand above: 4.63; 0.4 mm as played)
    {{-1.8f, -7.9f, -2.2f}, 0.0f, 32.0f},      // katana (vr526: 5.99; 0.4 mm)
    {{-2.0f, -15.6f, -4.1f}, 4.0f, -24.0f},    // maul (vr595, with its main hand above: 5.87; 0.4 mm as played)
    {{2.8f, 0.9f, -2.1f}, -20.0f, 0.0f},       // beam saber (vr1093's, 3 cm down the hilt as played, vr1101; see below)
    {{0.2f, -6.5f, 5.7f}, -16.0f, 20.0f},      // flamethrower (vr708, just ahead of the tank, x 120: 5.72; 0.5 mm)
};
// 0.1.12 (session 52): the finger wraps of session 51 close her main hand's knuckles further round the beam saber's
// hilt (its ring finger 0.65/0.30/0.01, 0.1.11's 0.45/0.45/0.45), and at vr526's other-hand place {{0.7, 26.6, -4.0},
// -16, 20} her main hand's ring finger went 26.3 mm into the other hand's palm (vr1091/vr1092, build 358/359; the fit
// there: -1.00, why 4, finger 1). Fitted again with her main hand as drawn now (vr1093, build 359: SH3_GRIP_FIT=1
// SH3_FIT_SECOND=1 SH3_FIT_PLAY=1 SH3_FIT_SKIN=0.4): 6.03, every finger round the hilt (curls 0.59 0.57 0.50 0.51, the
// thumb 0.15), its palm 2.8 mm off the hilt, her whole hand 0.5 mm off it (its ring finger), the hands kept 0.4 mm
// apart or more, the wrist 45 degrees from the controller's (34 at the place before).
// 0.1.12 (session 53): as played that place did not hold (vr1094, build 360, the sweep with SH3_TURN_TABLE=1): her
// main hand 3.1 to 13.8 mm into the other hand in all six two-hand pictures, the other wrist bent 58 to 69 degrees; the
// fit's hand does not take in her palm's skin as it folds at a wrist bent that far. So the place was moved down the
// hilt toward its pommel (along -u, u = (0.333, 0.937, 0.109) the hilt's line toward the beam), the same turn, and
// tried as played (SH3_PLACE, SH3_EQUIP=9: the beam saber in each of pics383's ten picture sets, 60 two-hand pictures;
// SH3_TURN_TABLE=1): 1 cm (vr1099): the hands 18.2 to 19.8 mm in each other in 54 pictures; 2 cm (vr1100): apart in
// all 60 (1.4 mm the least), but the other hand 0.6 mm into the hilt in one set; 3 cm (vr1101, this place): apart in
// all 60 (1.6 mm the least, 2.7 at the beam saber's own set), the other hand never in the hilt (0.4 mm the least by
// its bones, 0.2 by its skin), its wrist 20 to 42 degrees (33 on average; 0.1.11's 111 at the eyes, vr668), its
// fingers round the hilt below her main hand and short of the pommel's cap in every view.
// 0.1.10 (session 38, vr537: the first left-handed pictures of every weapon read with her hand as drawn; vr518's and
// session 37's vr500 drew the handgun alone, SH3_EQUIP=1): the right-handed places, mirrored, took her left hand
// 6.7 mm into the katana's handle, 15 into the beam saber's, 9.3 into the flamethrower's grip, 1.6 into the stun gun's,
// and the submachine gun's front hand 8.3 into it; the knife's and the pipe's, the weapons alike on both sides, stayed
// clear.
// The weapons are not the same on both sides and her hands as drawn not quite each other's mirror, so a left-handed
// player has places of their own, fitted with her left hand as drawn (SH3_GRIP_FIT=1 with left_handed = 1, the same
// mirrored convention: main_hand_pose, second_hand_pose); main_fit and second_fit give these to a left-handed player.
// Each started as the right-handed place. vr540 (build 302, SH3_GRIP_FIT=1 SH3_FIT_PLAY=1, left_handed = 1: the fit
// as played) fitted the submachine gun's, stun gun's, katana's, beam saber's and flamethrower's main hands and the beam
// saber's and flamethrower's other hands; vr541 (SH3_FIT_SECOND=1) the maul's other hand. Each chosen by its pictures
// as played (vr540/vr541: every one round its grip as the right-handed hold is; the readings below as played). Three
// of the fit's other hands were clear but not natural, and are not taken: the submachine gun's front {{7.0, -11.5,
// 11.0}, -20, 8} (its fingers spread in the air beside the receiver), the katana's {{-7.7, -10.6, -4.1}, -20, 16}
// (under the end of its handle, its main hand turned 24 degrees off the right-handed one) and the handgun's {{-3.0,
// -18.6, -1.2}, -64, -4} (her wrist bent 117 degrees, the fingers hanging under the grip). Instead: the handgun's other
// hand searched only round the right-handed place (SH3_FIT_LOCAL=1, vr542); the submachine gun's front the
// right-handed place itself, clear with this main hand and cupped as the right-handed one (vr543; searched round it, it
// went back to the spread fingers); the katana's main hand searched round the right-handed place (vr544: turned 40
// degrees, as the right-handed 48), then its other hand from the right-handed place (vr546: round the end of the
// handle behind the main hand, every finger closed; the right-handed place itself 3.5 mm in, 2 mm out still 1.7).
// Her forearms as drawn (session 38, vr555/556, the rig's forearm reading): at the right-handed place the maul's end
// went 10 mm into her left forearm 4.5 cm behind the wrist, its metal cap out through the skin in the pictures from
// her eyes (vr549). Its main hand searched round that place with her forearm kept out (SH3_FIT_ARM=1, SH3_FIT_LOCAL=1,
// vr557): turned 8 degrees more each way, the forearm then 20 mm off as played, the shaft's end beside it as on 0.1.9,
// her wrist bent 31 degrees as drawn (102 before); its other hand, the main hand's mirror, fitted from there.
// Session 39 (vr601, the release checks of build 321: the beam saber's other hand, vr598's {{-1.4, 6.5, -1.2}, 4, 32},
// put the hilt's end 5.4 to 5.9 mm into her right forearm 6.3 cm behind the wrist; the fit's reading of her forearm,
// 2.8 mm off, was not her forearm as drawn). vr603 (the beam saber held through every picture set, SH3_ARM_LOG): the
// same place reads her forearm 8.5 to 11.6 mm clear in the first sets and 5.4 to 6.0 mm in from about frame 9600 on:
// there the game's own animation turns, her left elbow's swing for its hand's twist goes from 30 to 15 degrees, her
// right elbow bends 87 degrees, not 99 to 103, and her right wrist 80, not 60. So each place was tried as played in
// both stances (SH3_PLACE, a place a set, vr604/vr605): turned 8 about the handle (not 32), her right forearm 21.5 mm
// or more off the hilt in both (24.5 the reading's most), her hand 0.5 mm off it, her palm 0.6, the hands 5.5 mm apart
// (0.1.11's 5.8); her right hand round the hilt below the left, her forearm across from the side as the right-handed
// hold's, the hilt's end out beyond her hand. Turned 4 or 16 the hands met (33.5 and 0.4 mm into each other), 56 her
// hand went into the hilt (4.4 mm), the right-handed place's values put the hands 3.6 mm into each other, and 0.1.10's
// place read -5.1 (owner 183).
// 0.1.12 (session 54, as fit_main above; the mirrored pitch turns the left hand toward its aim alike): vr1145 drew
// the left-handed shotgun's main hand at 209% of its range, the stun gun's 179, the knife's 197, the katana's 161, the
// beam saber's 135 and the maul's 114 (all toward the little finger), each turned toward the aim as the right-handed
// one (the katana by the beam saber's 24, the maul 12; the knife 15 drew 161%, 24 133%, 30 116%, so 40: vr1165, 85%,
// its forearm 23 mm off). The handgun's moved across as the right-handed one (its thumb along the frame there too,
// vr1159; at 7 across round the grip through every pull, vr1168, its forearm 26 mm off). Session 55: those turns put
// her hand into the weapon (vr1210: the shotgun 13.4 mm, the stun gun 13.0, the katana 11.7, the knife 9.1, the beam
// saber 5.0, the maul's other hand 12.4), so each was turned in steps (vr1212/vr1213) to the most that keeps both hands
// clear: the shotgun 8 (0.1 mm at rest, the trigger finger on the trigger, 178-181% against 204; 12 2.7 in), the stun
// gun 18 (0.3 mm, 96%, its thumb round the grip, her forearm 6.3 mm off; 24 12.9 in), the katana 8 (0.1, the other hand
// 0.2, 138%; 12 put the other hand 1.2 in), the beam saber 4 (0.0, its bone 0.3, the other hand 0.3, 127%; 8 1.2 in),
// the knife 15 (vr1159: 0.4, 161%, its index curled round the grip; 18 drew it straight out under the blade, 24 8.9
// in); turned even 4 the maul's other hand went 11.5 mm into it, so the maul keeps vr596's. (Before: handgun {{10.2, -4.8, 3.0}, -1, -4}, shotgun {{4.4, 1.3, 2.5}, -16, -16}, stun gun {{19.4, -9.4,
// 6.0}, 0, 0}, knife {{6.9, -2.1, -0.1}, -8, -4}, katana {{4.5, -1.1, -3.7}, 0, 0}, maul {{-2.8, 0.5, 4.5}, -8, 8},
// beam saber {{10.1, -4.2, 5.6}, -28, 44}.)
// 0.1.12 (session 59, build 412): the melee weapons left-handed held as the right-handed ones, mirrored, both hands,
// turned further toward the aim where her wrist needs it. With the arm itself mirrored (sh3vr_ik.cpp twist_mid,
// hinge_dir) the places above left her main wrist past its range toward the little finger in every pose of the rig's
// pictures on the knife (152-161%), katana (130-138), beam saber (133-136), maul (126-129), pipe (102-108) and in 10 of
// 14 on the stun gun (vr1539): each of their hands sat at another angle to the controller than the right-handed one
// (the katana 8 degrees off it along it against 41 right-handed, the knife 8 against 24). Mirrored (vr1540), each sits
// as the right-handed one: the stun gun 0 of 14 past (81% at the eyes) and the maul 0 (80%), but the knife 118-127%,
// katana 110, beam saber 118, pipe 3 at 101: her trunk is the game's right-handed stance, which nothing mirrors, so
// round her left elbow's circle her wrist eases less (the knife's side bend 44 degrees at the least against the right's
// 9: vr1541/vr1542, SH3_WL_LOG). Turned further, from where each hand's index finger still closes round the handle and
// only her palm's hidden overlap (her palm and the blended skin, a rigid shell, as on the guns) is in it: the knife 35
// (vr1543: 0 of 14 past, 76% at the eyes, its hand 0.3 mm off; 41 put its blended skin 8.3 mm in), the pipe 12 (0 of
// 14, 92%, 0.1 mm off, its other hand 0.6 in; 16 put the other hand 16.4 in), the beam saber 4 (vr1544: 0 of 14, 94%;
// its blended skin 16.6 mm in, inside the hilt in every picture; -4 104%), the katana 0 (vr1545, turns -1 to 3 a set:
// its palm 6.2 mm in at 0, its index curled 0.58; at 1 the index stood straight, 0.25, and from 2 went 10.3 mm into
// the handle; vr1543's -2 101-102%). The other hands at the right-handed places mirrored with them. (Before: stun gun
// {{19.4, -9.4, 6.0}, 18, 0}, knife {{6.9, -2.1, -0.1}, 7, -4}, steel pipe {{10.8, -3.4, 2.9}, 8, 4}, katana {{4.5, -1.1,
// -3.7}, 8, 0}, maul {{-2.8, 0.5, 4.5}, -8, 8}, beam saber {{10.1, -4.2, 5.6}, -24, 44}; other hands: steel pipe
// {{-12.3, -10.0, -1.2}, 0, -8}, katana {{-20.1, -12.2, -5.8}, -12, -16}, maul {{-2.5, -14.6, -1.3}, 12, -8}, beam saber
// {{-1.4, 10.5, -1.2}, 4, 8}.)
GripPlace fit_main_left[kProfiles] = {
    {{10.2f, -4.8f, 10.0f}, -1.0f, -4.0f},     // handgun (the right-handed place, session 54: vr1168)
    {{4.4f, 1.3f, 2.5f}, -8.0f, -16.0f},       // shotgun (the right-handed place, turned 8 toward the aim: vr1212)
    {{21.2f, -1.7f, 10.3f}, -4.0f, -8.0f},     // submachine gun (vr540: 6.34; 0.3 mm; its trigger pad 0.5 mm off)
    {{19.5f, -9.2f, 9.5f}, 24.0f, 0.0f},       // stun gun (the right-handed place: vr1540, 81%)
    {{10.7f, -3.7f, 3.7f}, 35.0f, -8.0f},      // knife (the right-handed place turned 12 more: vr1543, 76%)
    {{4.9f, -1.8f, 4.5f}, 12.0f, 8.0f},        // steel pipe (the right-handed place turned 4 more: vr1543, 92%)
    {{2.2f, -0.5f, -2.1f}, 0.0f, 48.0f},       // katana (the right-handed place turned 8 more: vr1545)
    {{6.2f, -2.1f, 4.5f}, 12.0f, 20.0f},       // maul (the right-handed place: vr1540, 80%)
    {{8.9f, -2.9f, -2.1f}, 4.0f, 64.0f},       // beam saber (the right-handed place turned 16 more: vr1544, 94%)
    {{10.3f, -18.7f, 4.0f}, 16.0f, 24.0f},     // flamethrower (vr587, 24 from the game's turn: 3.89)
};
GripPlace fit_second_left[kProfiles] = {
    {{-13.6f, -4.7f, -5.2f}, -24.0f, -4.0f},   // handgun (vr665, with its session-40 main hand: 4.70; 4.9 mm off it)
    {{10.0f, 5.0f, -3.0f}, -16.0f, -8.0f},     // shotgun (vr709, at the pump's rear half, x -100: 5.77)
    {{5.0f, -14.0f, 5.0f}, -8.0f, 8.0f},       // submachine gun (the right-handed place; vr543: 0.5 mm, cupped)
    {}, {},                                    // stun gun, knife (one hand)
    {{3.4f, -8.1f, -4.0f}, 12.0f, -40.0f},     // steel pipe (the right-handed place: vr1543, 0.6 mm in)
    {{-1.8f, -7.9f, -2.2f}, 0.0f, 32.0f},      // katana (the right-handed place: vr1545)
    {{-2.0f, -15.6f, -4.1f}, 4.0f, -24.0f},    // maul (the right-handed place: vr1540)
    {{2.8f, 0.9f, -2.1f}, -20.0f, 0.0f},       // beam saber (the right-handed place, 3 cm down the hilt: vr1544)
    {{-7.3f, -5.9f, 1.8f}, -20.0f, 32.0f},     // flamethrower (vr709, just ahead of the tank, x 120: 5.84)
};
// Testing: SH3_GRIP_FIT=0 no fitted places (0.1.7's), 1 the search (fit_step) on each weapon drawn, its places taken.
int grip_fit_mode() {
    static int m = -2;
    if (m == -2) m = std::getenv("SH3_GRIP_FIT") ? std::atoi(std::getenv("SH3_GRIP_FIT")) : -1;
    return m;
}
// Testing (session 38, owner 183: the flamethrower's main hands and the left-handed beam saber's other hand refitted,
// each place tried as played): SH3_PLACE="t:p:x,y,z,pitch,roll[@frame];..." sets places (t: m fit_main, s fit_second,
// ml fit_main_left, sl fit_second_left; p the profile), each from its frame on (none: before any is read), each logged
// as it is set; the search (SH3_GRIP_FIT=1) starts from the place there. With one weapon drawn the rig's picture sets
// (pics383, lefty384: 7316 + 600 k) each show one place, in each set's own arm poses. Never set on the headset.
struct PlaceAt {
    char t[4];
    int p, frame;
    GripPlace g;
    bool done;
};
void place_env_frame() {
    static PlaceAt list[24];
    static int n = -1;
    if (n < 0) {
        n = 0;
        const char* v = std::getenv("SH3_PLACE");
        while (v && *v && n < 24) {
            PlaceAt& e = list[n];
            e = PlaceAt{};
            e.p = -1;
            int used = 0;
            float x = 0, y = 0, z = 0, pitch = 0, roll = 0, yaw = 0;
            const int got = std::sscanf(v, "%3[a-z]:%d:%f,%f,%f,%f,%f%n", e.t, &e.p, &x, &y, &z, &pitch, &roll, &used);
            if (got != 7 || used <= 0) {
                rt_log("VR: SH3_PLACE: \"%s\" not read (t:p:x,y,z,pitch,roll[,yaw][@frame])", v);
                break;
            }
            v += used;
            if (*v == ',') {  // (session 54: an other hand's turn across its palm)
                int u3 = 0;
                if (std::sscanf(v, ",%f%n", &yaw, &u3) == 1 && u3 > 0) v += u3;
            }
            if (*v == '@') {
                int f = 0, u2 = 0;
                if (std::sscanf(v, "@%d%n", &f, &u2) == 1 && u2 > 0) e.frame = f, v += u2;
            }
            e.g = GripPlace{{x, y, z}, pitch, roll, yaw};
            n++;
            while (*v == ';' || *v == ' ') v++;
        }
    }
    for (int i = 0; i < n; i++) {
        PlaceAt& e = list[i];
        if (e.done || rt_frame < e.frame) continue;
        e.done = true;
        GripPlace* table = !std::strcmp(e.t, "m") ? fit_main : !std::strcmp(e.t, "s") ? fit_second
                         : !std::strcmp(e.t, "ml") ? fit_main_left : !std::strcmp(e.t, "sl") ? fit_second_left : nullptr;
        if (!table || e.p < 0 || e.p >= kProfiles) {
            rt_log("VR: SH3_PLACE: entry %d (%s:%d) not a table's place", i, e.t, e.p);
            continue;
        }
        table[e.p] = e.g;
        rt_log("VR: frame %d: SH3_PLACE: %s[%d] = {{%.1f, %.1f, %.1f}, %.0f, %.0f, %.0f}", rt_frame, e.t, e.p, e.g.shift.x,
               e.g.shift.y, e.g.shift.z, e.g.pitch, e.g.roll, e.g.yaw);
    }
}
// Each gun's trigger: its blade's middle line and half its thickness (model units, the held bone), from the mesh dumps
// (tools/grip_fit.py points, scratchpad pictures an146): the handgun's from (70.3, 21.5) under the frame down to its
// curled tip at (76.1, 11.1), z -9.8 to -14.9; the shotgun's (bone 1, y down) a thin blade at x -232 from y 23.5 to its
// tip at 31.3; the submachine gun's from (65.4, 24.5) to its tip at (70.9, 11.4). The flamethrower's model has no
// trigger: its trigger finger closes on the grip's front with the others, as the stun gun's.
// Session 31 (owner message 151: "make sure the fingers can actually be seen properly pulling the triggers"): each
// trigger also turns about its pin as it is pulled, its blade swinging back towards the grip as a real one does
// (sh3vr_parts.cpp draws its own faces turned; the finger's pad stays on it, body_trigger_pull_curls). The pin: just
// above the blade's front top corner, inside the frame (from the dumps: the handgun's blade's top runs from (68.6,
// 21.7) to (74.1, 23.6), the submachine gun's from (63.8, 25.2) to (67.1, 24.9), the shotgun's (y down) from (-230.8,
// 20.7) to (-226.8, 20.8)), so the blade's top turns up into the frame and no gap opens under it. The turn all the way:
// the pad's travel about 6 to 7 mm (a pistol trigger's travel), the tip well clear of the guard.
struct TriggerBlade {
    bool on;
    Vec3 a, b;
    float r;
    Vec3 pin;    // model units, the held bone
    float turn;  // degrees, pulled all the way
};
const TriggerBlade kTriggers[kProfiles] = {
    {true, {70.3f, 21.5f, -12.8f}, {72.2f, 13.5f, -12.8f}, 1.6f, {74.2f, 24.0f, -12.3f}, 24.0f},
    {true, {-231.7f, 23.5f, 0.0f}, {-232.0f, 30.5f, 0.0f}, 1.0f, {-227.2f, 20.3f, 0.0f}, 22.0f},
    {true, {65.4f, 24.5f, -10.8f}, {67.2f, 15.0f, -10.8f}, 1.5f, {67.1f, 25.4f, -10.7f}, 26.0f},
    {false, {}, {}, 0, {}, 0}, {false, {}, {}, 0, {}, 0}, {false, {}, {}, 0, {}, 0}, {false, {}, {}, 0, {}, 0},
    {false, {}, {}, 0, {}, 0}, {false, {}, {}, 0, {}, 0}, {false, {}, {}, 0, {}, 0},
};
// 0.1.10 (session 38, vr530: her trigger finger as drawn against the trigger as drawn, hand_skin_trigger): the
// shotgun's index, its pad laid on the blade by the finger's model (8.5 mm of skin round its line), came 0.7 mm into the
// blade at rest and 1.4 mm all the way pulled, and as far into the guard behind it (the handgun's 0.9 to 1.9 mm off,
// the submachine gun's 0.5 to 1.8). Her drawn pad is fuller than the model where it meets that thin blade side-on: on
// the shotgun the pad stops 2 mm sooner (metres, added to the blade's thickness where the finger closes on it,
// pad_on_blade; the blade itself, drawn and turned, is the same).
const float kTriggerPad[kProfiles] = {0.0f, 0.002f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
// The trigger of profile p turned by `pull` (0 at rest .. 1 all the way) about its pin: the turn (model units), its
// axis such that the blade's tip swings back, against the weapon's forward (`fwd`, model: the frame's).
Quat trigger_turn(int p, Vec3 fwd, float pull) {
    const TriggerBlade& k = kTriggers[p];
    const Vec3 n = cross(k.b - k.pin, Vec3{} - fwd);
    if (dot(n, n) < 1e-8f) return Quat{};
    return quat_axis(normalized(n), std::clamp(pull, 0.0f, 1.0f) * k.turn * kPi / 180.0f);
}
Vec3 trigger_moved(int p, Quat q, Vec3 x) { return kTriggers[p].pin + rotate(q, x - kTriggers[p].pin); }
// The main hand's fitted place on the weapon of `profile` (held in hand h, the main hand): from the game's own place
// once it is read (before that, the first frames after the draw, 0.1.7's), mirrored for a left-handed player
// (main_native); none where the game's own rigid hand is drawn (SH3_GRIP_HAND=1, the rig's comparisons).
// 0.1.8 (vr400; owner: "regress nothing", "make sure beam saber is still alligned and looks right"): a weapon held in
// the fist (the knife, stun gun, steel pipe, katana, maul, beam saber) keeps 0.1.7's place ALONG its handle in the main
// hand; only its place round it (across the handle) and its turn are the fit's. Along a plain handle every place grips
// alike, so the fit's choice there was chance (vr400: the maul's 4.5 cm and the beam saber's 4.9 cm towards the pommel,
// the pipe's and katana's 4.8 cm towards the head, the stun gun's 6.7 cm up to its prongs); it moved the weapon in the
// hand by as much (its reach, the beam's, the prongs') and left the maul's other hand no room on its shaft (its fingers
// past the end, vr400's g7-maul-2close). 0.1.7's place is the game's own fist's, with room for both hands. (The search,
// SH3_GRIP_FIT=1, works on the full place.)
// 0.1.10 (owner, after 169: "WHY ... IS THE GUN STILL CLIPPING THROUGH THE HAND"): the main hand moved out of the
// weapon by its palm as drawn, by weapon, for a right-handed player [0] and a left-handed one [1] (the place's shift
// units; testing only, SH3_HEEL_SETTLE=1: settle_heel finds it once, main_fit adds it to the fitted place; zero in play,
// the places being fitted with her palm as drawn).
Vec3 heel_extra[kProfiles][2];
int heel_seen[kProfiles][2];
bool heel_done[kProfiles][2];
Vec3 in_hand_shift(int profile);  // 0.1.11 (owner 194): the player's move of the weapon in her hand (below)
const GripPlace* main_fit(int profile, int h) {
    (void)h;
    place_env_frame();
    if (profile < 0 || profile >= kProfiles || grip_fit_mode() == 0) return nullptr;
    if (!main_native(profile) || !finger_drawn(profile)) return nullptr;
    // (session 38, vr537: a left-handed player's own places, fit_main_left)
    GripPlace* const table = opt.left_handed ? fit_main_left : fit_main;
    const GripPlace* base = &table[profile];
    // (0.1.10: the search too works on the place played, along the handle 0.1.7's: fit_candidate)
    if (kHolds[profile].fist && kShapes[profile].n > 0 && grip_fit_mode() == 1) {
        const Cap& c0 = kShapes[profile].c[0];
        const Vec3 u = normalized(c0.b - c0.a);
        table[profile].shift = table[profile].shift - u * dot(table[profile].shift, u);
        return base;
    }
    if (kHolds[profile].fist && kShapes[profile].n > 0 && grip_fit_mode() != 1) {
        static GripPlace kept[kProfiles];
        const Cap& c0 = kShapes[profile].c[0];
        const Vec3 u = normalized(c0.b - c0.a);
        kept[profile] = table[profile];
        kept[profile].shift = table[profile].shift - u * dot(table[profile].shift, u);
        base = &kept[profile];
    }
    if (grip_fit_mode() == 1) return base;  // (the search works on the fitted places themselves)
    static GripPlace adj[kProfiles];
    adj[profile] = *base;
    adj[profile].shift = base->shift + heel_extra[profile][opt.left_handed ? 1 : 0] + in_hand_shift(profile);
    return &adj[profile];
}
// The other hand's fitted place on the second grip (her finger hand there; mirrored for a left-handed player by
// second_natural and second_hand_pose; the game's own left hand keeps its place where it is drawn, SH3_GRIP_HAND=1).
const GripPlace* second_fit(int profile) {
    place_env_frame();
    if (profile < 0 || profile >= kProfiles || grip_fit_mode() == 0) return nullptr;
    if (native_of(profile, kLeft) && !opt.left_handed && main_hand() == kRight && !finger_drawn(profile)) return nullptr;
    // the handgun's other hand wraps the main fist: its place was fitted with the main hand at its own (the game's place
    // read); before that, none
    if (native_group_of(profile, kRight) >= 0 && !main_native(profile)) return nullptr;
    // (0.1.8, vr395: a two-handed melee weapon's other hand is its main hand's mirrored, second_hand_pose; 0.1.10,
    // session 38: then moved and turned by its fitted place, fit_second, from that mirrored pose)
    return opt.left_handed ? &fit_second_left[profile] : &fit_second[profile];  // (session 38: fit_second_left)
}

struct WeaponFrame {
    bool placed = false;       // a known weapon drawn in the main hand (first person)
    const Hold* hold = nullptr;
    const Shape* shape = nullptr;
    int profile = -1;
    Vec3 fwd, up, right;       // the hold's model axes, made orthonormal
    Vec3 palm;                 // model units: the point at `base` (the game's grip's fist centre, else the hold's)
    Vec3 base;                 // tracking: the palm point's place (the main fist's centre)
    Quat turn;                 // tracking: the weapon's frame (-Z its barrel or blade, +Y its top, +X its right)
    Quat aim_turn;             // the same without the recoil's kick (the shots, the guide dot)
    float scale = 1;           // metres a model unit
    bool mirror = false;       // left-handed: the second grip mirrored across the weapon's centre plane
    float held_back = 0;       // metres the weapon is held back from a wall (eased)
};
WeaponFrame wf, wf_one_hand;   // this frame's, and the main hand's alone (the second grip's place to take it)

// A model direction (unit) in the frame's own axes (x right, y up, -z forward).
Vec3 frame_local(const WeaponFrame& f, Vec3 v) { return {dot(v, f.right), dot(v, f.up), -dot(v, f.fwd)}; }
Vec3 mirrored_dir(const WeaponFrame& f, Vec3 v) { return f.mirror ? v - f.right * (2.0f * dot(v, f.right)) : v; }
Vec3 mirrored_point(const WeaponFrame& f, Vec3 p) {
    // (0.1.8: across the measured hold's plane, the weapon's middle: the fitted main hand may sit off it)
    return f.mirror ? p - f.right * (2.0f * dot(p - f.hold->palm, f.right)) : p;
}
Vec3 frame_point(const WeaponFrame& f, Vec3 model) {
    return f.base + rotate(f.turn, frame_local(f, model - f.palm) * f.scale);
}
Vec3 frame_dir(const WeaponFrame& f, Vec3 model) { return normalized(rotate(f.turn, frame_local(f, normalized(model)))); }
// The second grip's point (model units): the fist's centre of the game's own left hand where it holds the weapon (the
// shotgun's pump, ...), else the hold's (mirrored for a left-handed player); 0.1.7: moved by the player's own two-hand
// grip spot (second_offset, "Two-hand grip spot").
Vec3 second_offset(const WeaponFrame& f);
// 0.1.8: moved by its fitted place (second_fit; the fit search's candidates by `trial`).
Vec3 anchor_second_point(const WeaponFrame& f, Vec3 model);  // (session 58: below, with the anchors)
struct GripAnchor;
const GripAnchor* second_anchor_of(int p);                                   // (session 65: below, with the anchors)
Vec3 second_anchor_point(const WeaponFrame& f, const GripAnchor& a);
Vec3 second_natural(const WeaponFrame& f, const GripPlace* trial = nullptr) {
    // (session 65: the handgun's other hand on its own anchor, wrapped over her main hand's fingers)
    if (const GripAnchor* sa = second_anchor_of(f.profile)) return second_anchor_point(f, *sa);
    const NativeGrip* ng = native_of(f.profile, kLeft);
    const Vec3 nudge = second_nudge(f.profile);
    // (0.1.8: her finger hand on the second grip takes the hold's point and its fitted place, every time: the game's own
    // left hand, read only in some of its poses, moved it between the two from one draw to the next)
    if (ng && !f.mirror && main_hand() == kRight && !finger_drawn(f.profile)) return ng->palm + nudge;
    const GripPlace* g = trial ? trial : second_fit(f.profile);
    // 0.1.11 (owner 194): the handgun's other hand wraps the main fist (kHolds' notes), so where the player moved the
    // handgun in the main hand it keeps to that fist, moved on the weapon as the main hand is; the other weapons' other
    // hands keep to their own grips on the weapon (the pump, the foregrip, the handle). Session 58: its drawn hand too
    // (second_hand_pose passes its fitted place as `trial`, so the hand as drawn did not keep to the fist; the rig's
    // search has no move in hand, in_hand_shift)
    const Vec3 with_main = f.profile == 0 && main_fit(f.profile, main_hand()) ? in_hand_shift(f.profile) : Vec3{};
    // (session 58: the handgun's other hand goes with her fist from build 392's place to its anchor, turned as her fist
    // is turned, anchor_second_point; second_hand_pose turns the hand itself with it)
    return anchor_second_point(f, mirrored_point(f, f.hold->second_at + nudge + (g ? g->shift : Vec3{}) + with_main));
}
Vec3 second_point(const WeaponFrame& f);  // (0.1.8: below, after the holds where the hand took hold)

// A hand's pose round a grip of the weapon: its fist's centre at `at` (tracking), its rod along `rod`, its palm facing
// `palm` (tracking, unit) — OpenXR's grip pose: -Z the rod, +X out of the palm on the left hand and into it on the right.
Pose hand_round(int h, Vec3 at, Vec3 rod, Vec3 palm) {
    const Vec3 z = normalized(rod * -1.0f);
    const float mx = h == kLeft ? -1.0f : 1.0f;
    Vec3 x = palm * -mx;
    x = normalized(x - z * dot(x, z));
    if (length(x) < 0.5f) x = normalized(cross(Vec3{0, 1, 0}, z));
    const Vec3 y = cross(z, x);
    return {at, quat_of_axes(x, y, z)};
}



// The player's adjustments (sh3quest_weapons.ini, written with the defaults on the first run): each weapon moved and
// turned from its natural place in the hand, in its own axes; the hand follows it.
// 3 (0.1.8): the guns' hands fitted to them anew (owner message 146), so a 0.1.7 file's gun moves and turns and every
// two-hand grip spot (made against 0.1.7's hand places) are put back once; its sizes, aims and guide dots are kept, and
// the melee weapons' moves and turns (their hands as before).
constexpr int kCalibVersion = 3;
struct Calib {
    float scale = 1.0f;
    float move_cm[3]{};      // right, up, forward
    float turn_deg[3]{};     // muzzle up (about its right), muzzle left (about its up), roll right (about its forward)
    float aim_pitch = 0, aim_yaw = 0;  // degrees: the shot's line from the barrel
    bool guide_dot = true;
    float second_cm[3]{};    // 0.1.7 (owner message 124): the two-hand grip moved from its natural spot (right, up, forward)
    float hand_cm[3]{};      // 0.1.11 (owner 194): the weapon moved in her hand (right, up, forward), the hand kept still
};
Calib calib[kProfiles];  // by profile
bool calib_loaded = false;
const Calib& calib_of(int w) {
    static const Calib kNone{};
    const int p = profile_of(w);
    return p >= 0 ? calib[p] : kNone;
}

// 0.1.7 (owner message 124: "two hand grip calibration which makes it so you can adjust where it locks to as needed"):
// the player's own two-hand grip spot, per weapon, as moved from its natural one in the weapon's own axes (model units;
// "right" the weapon's right as a right-handed player holds it, mirrored for a left-handed one).
constexpr float kSecondMostCm[3] = {10.0f, 10.0f, 30.0f};  // right, up, forward: each way
// 0.1.15 (owner 260, the 0.1.14 video: Two-hand grip spot on Adjust, the handgun's spot saved 4 to 9 cm off its natural
// grip where no part of the gun lies, her left hand drawn closed there on the air: "my grip isn't actually touching the
// gun ... It should only really grip when it is on the gun. And if anything, it'll just snap to a good grip point on
// the gun. It shouldn't just grip the air"): a moved spot with no part there to wrap (resolve_moved_hold) is not used,
// the natural grip is (its cm here: that spot's, NaN for none).
float moved_air_cm[kProfiles][3];
bool moved_in_air(int p) {
    static bool init = false;
    if (!init) {
        for (auto& a : moved_air_cm) a[0] = a[1] = a[2] = std::nanf("");
        init = true;
    }
    const float* cm = calib[p].second_cm;
    return cm[0] == moved_air_cm[p][0] && cm[1] == moved_air_cm[p][1] && cm[2] == moved_air_cm[p][2];
}
Vec3 second_offset_raw(const WeaponFrame& f) {
    if (f.profile < 0 || f.profile >= kProfiles) return Vec3{};
    const float* cm = calib[f.profile].second_cm;
    const float u = 0.01f * kUnitsPerMetre;
    return (f.right * (f.mirror ? -cm[0] : cm[0]) + f.up * cm[1] + f.fwd * cm[2]) * u;
}
Vec3 second_offset(const WeaponFrame& f) {
    if (f.profile < 0 || f.profile >= kProfiles || moved_in_air(f.profile)) return Vec3{};
    const float* cm = calib[f.profile].second_cm;
    const float u = 0.01f * kUnitsPerMetre;
    return (f.right * (f.mirror ? -cm[0] : cm[0]) + f.up * cm[1] + f.fwd * cm[2]) * u;
}

// 0.1.11 (owner 194: "lets add an option to adjust gun positions (left right up down, etc) keeping aiming and bullet
// direction proper an connected to the gun"): each weapon moved in her hand from its fitted place, per weapon (InHand*Cm
// in sh3quest_weapons.ini, the VR menu's "Weapon in hand" rows), her hand kept where the controller is. The fitted
// place's shift is the weapon's point at her fist's centre, which build_frame holds at the controller and main_hand_pose
// puts her hand round, so the weapon moves against her hand by the shift taken away (main_fit adds this to it). The
// weapon's frame is the one its draw, its shots and muzzle flash (gun_ray, combat_weapon_map), the guide dot and its
// melee hits all take, so they move with the weapon as drawn. Its right is the weapon's right as she holds it, a
// left-handed player's mirrored as mirrored_point mirrors the place (build_frame); real centimetres at the weapon's size
// (ScalePercent). None in the rig's search (SH3_GRIP_FIT=1), which works on the fitted places themselves.
constexpr float kInHandMostCm = 5.0f;
Vec3 in_hand_shift(int profile) {
    if (profile < 0 || profile >= kProfiles || grip_fit_mode() == 1) return Vec3{};
    const float* cm = calib[profile].hand_cm;
    if (cm[0] == 0.0f && cm[1] == 0.0f && cm[2] == 0.0f) return Vec3{};
    const Hold& hd = kHolds[profile];
    const Vec3 fwd = normalized(hd.fwd), up = normalized(hd.up - fwd * dot(hd.up, fwd)), right = cross(fwd, up);
    const float u = 0.01f * kUnitsPerMetre / std::max(calib[profile].scale, 0.1f);
    return (right * (opt.left_handed ? cm[0] : -cm[0]) - up * cm[1] - fwd * cm[2]) * u;
}

void default_calibration() {
    for (Calib& c : calib) c = Calib{};
    calib[3].guide_dot = false;  // the stun gun shocks what it touches: no dot far off
}

void write_default_calibration() {
    FILE* f = std::fopen("sh3quest_weapons.ini", "w");
    if (!f) return;
    std::fprintf(f, "; SH3 Quest VR: each weapon in your hand. Every weapon is held by its own grip with the hand round it;\n"
                    "; these move and turn it from there (the hand follows it). Read when the game starts.\n"
                    "; Move: cm along the weapon (right, up, forward). Turn: degrees (muzzle up, muzzle left, roll\n"
                    "; right). Aim: degrees the shot's line (and the guide dot) leaves the barrel's.\n"
                    "; SecondGrip: cm your other hand's grip lies from its natural spot (right, up, forward); the VR\n"
                    "; menu's \"Two-hand grip spot\" sets it where you take hold, or puts every weapon's back.\n"
                    "; InHand: cm the weapon lies in your hand from its fitted place (right, up, forward), your hand\n"
                    "; staying where it is; its shots go from the barrel as drawn. The VR menu's \"Weapon in hand\" rows\n"
                    "; set it, and the angle row sets TurnUpDegrees.\n"
                    "Version=%d\n", kCalibVersion);
    for (int s = 0; s < kProfiles; s++) {
        const Calib& c = calib[s];
        std::fprintf(f, "\n[%s]\nScalePercent=%.0f\nMoveRightCm=%g\nMoveUpCm=%g\nMoveForwardCm=%g\nTurnUpDegrees=%g\n"
                        "TurnLeftDegrees=%g\nTurnRollDegrees=%g\n",
                     kWeapons[s].section, c.scale * 100.0f, c.move_cm[0], c.move_cm[1], c.move_cm[2], c.turn_deg[0],
                     c.turn_deg[1], c.turn_deg[2]);
        std::fprintf(f, "InHandRightCm=%g\nInHandUpCm=%g\nInHandForwardCm=%g\n", c.hand_cm[0], c.hand_cm[1],
                     c.hand_cm[2]);
        if (kWeapons[s].kind == kGun || kWeapons[s].kind == kStun)
            std::fprintf(f, "ShowGuideDot=%d\nAimPitchDegrees=%g\nAimYawDegrees=%g\n", c.guide_dot ? 1 : 0, c.aim_pitch,
                         c.aim_yaw);
        if (kHolds[s].second)
            std::fprintf(f, "SecondGripRightCm=%g\nSecondGripUpCm=%g\nSecondGripForwardCm=%g\n", c.second_cm[0],
                         c.second_cm[1], c.second_cm[2]);
    }
    std::fclose(f);
}

void load_calibration() {
    calib_loaded = true;
    default_calibration();
    FILE* f = std::fopen("sh3quest_weapons.ini", "r");
    if (!f) {
        write_default_calibration();
        rt_log("VR: sh3quest_weapons.ini written with the weapons' natural places");
        return;
    }
    char line[256];
    int cur = -1, version = 0;
    while (std::fgets(line, sizeof line, f)) {
        char name[64];
        if (std::sscanf(line, " [%63[^]]]", name) == 1) {
            cur = -1;
            for (int s = 0; s < kProfiles; s++)
                if (!std::strcmp(name, kWeapons[s].section)) cur = s;
            continue;
        }
        char key[64];
        float v;
        if (std::sscanf(line, " %63[^= ] = %f", key, &v) != 2) continue;
        const std::string k = key;
        if (k == "Version") {
            version = (int)v;
            continue;
        }
        if (cur < 0) continue;
        Calib& c = calib[cur];
        if (k == "ScalePercent") c.scale = std::clamp(v, 10.0f, 300.0f) / 100.0f;
        else if (k == "MoveRightCm") c.move_cm[0] = std::clamp(v, -30.0f, 30.0f);
        else if (k == "MoveUpCm") c.move_cm[1] = std::clamp(v, -30.0f, 30.0f);
        else if (k == "MoveForwardCm") c.move_cm[2] = std::clamp(v, -30.0f, 30.0f);
        else if (k == "TurnUpDegrees") c.turn_deg[0] = std::clamp(v, -90.0f, 90.0f);
        else if (k == "TurnLeftDegrees") c.turn_deg[1] = std::clamp(v, -90.0f, 90.0f);
        else if (k == "TurnRollDegrees") c.turn_deg[2] = std::clamp(v, -180.0f, 180.0f);
        else if (k == "AimPitchDegrees") c.aim_pitch = std::clamp(v, -30.0f, 30.0f);
        else if (k == "AimYawDegrees") c.aim_yaw = std::clamp(v, -30.0f, 30.0f);
        else if (k == "ShowGuideDot") c.guide_dot = v != 0;
        else if (k == "SecondGripRightCm") c.second_cm[0] = std::clamp(v, -kSecondMostCm[0], kSecondMostCm[0]);
        else if (k == "SecondGripUpCm") c.second_cm[1] = std::clamp(v, -kSecondMostCm[1], kSecondMostCm[1]);
        else if (k == "SecondGripForwardCm") c.second_cm[2] = std::clamp(v, -kSecondMostCm[2], kSecondMostCm[2]);
        else if (k == "InHandRightCm") c.hand_cm[0] = std::clamp(v, -kInHandMostCm, kInHandMostCm);
        else if (k == "InHandUpCm") c.hand_cm[1] = std::clamp(v, -kInHandMostCm, kInHandMostCm);
        else if (k == "InHandForwardCm") c.hand_cm[2] = std::clamp(v, -kInHandMostCm, kInHandMostCm);
    }
    std::fclose(f);
    if (version == 2) {
        int moved = 0, spots = 0;
        for (int s = 0; s < kProfiles; s++) {
            Calib& c = calib[s];
            // The guns and the stun gun (0.1.7's finger hand, now at their fitted places); the knife, steel pipe,
            // katana, maul and beam saber keep 0.1.7's place along the handle (main_fit), so their moves stay.
            // (Session 33, vr408: this tested kFingerHandOn, which 0.1.8 turned on for every weapon, so the melee
            // weapons' moves were put back too, against the log line and the notes.)
            if (kWeapons[s].kind == kGun || kWeapons[s].kind == kStun) {
                for (int k = 0; k < 3; k++) {
                    moved += c.move_cm[k] != 0.0f || c.turn_deg[k] != 0.0f;
                    c.move_cm[k] = c.turn_deg[k] = 0.0f;
                }
            }
            for (int k = 0; k < 3; k++) {
                spots += c.second_cm[k] != 0.0f;
                c.second_cm[k] = 0.0f;
            }
        }
        write_default_calibration();
        rt_log("VR: sh3quest_weapons.ini was 0.1.7's: the guns' and stun gun's moves and turns (%d set) and the two-hand "
               "grip spots (%d set) put back for 0.1.8's fitted hands; sizes, aims, guide dots and the melee weapons' "
               "kept", moved, spots);
        return;
    }
    if (version != kCalibVersion) {
        // The old file (the PC mod's angles about the controller, which held every gun backwards): written again.
        default_calibration();
        write_default_calibration();
        rt_log("VR: sh3quest_weapons.ini was the old kind (the PC mod's angles): written again with the natural places");
        return;
    }
    rt_log("VR: weapon adjustments read from sh3quest_weapons.ini");
}

// ---------------------------------------------------------------- 3x3 and affine matrices (row-major, column vectors)

struct R3 {
    float m[3][3]{};
};
R3 mul(const R3& a, const R3& b) {
    R3 r;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
    return r;
}
Vec3 mul(const R3& a, Vec3 v) {
    return {a.m[0][0] * v.x + a.m[0][1] * v.y + a.m[0][2] * v.z, a.m[1][0] * v.x + a.m[1][1] * v.y + a.m[1][2] * v.z,
            a.m[2][0] * v.x + a.m[2][1] * v.y + a.m[2][2] * v.z};
}
R3 of_quat(Quat q) {
    const float x = q.x, y = q.y, z = q.z, w = q.w;
    R3 r;
    r.m[0][0] = 1 - 2 * (y * y + z * z); r.m[0][1] = 2 * (x * y - z * w);     r.m[0][2] = 2 * (x * z + y * w);
    r.m[1][0] = 2 * (x * y + z * w);     r.m[1][1] = 1 - 2 * (x * x + z * z); r.m[1][2] = 2 * (y * z - x * w);
    r.m[2][0] = 2 * (x * z - y * w);     r.m[2][1] = 2 * (y * z + x * w);     r.m[2][2] = 1 - 2 * (x * x + y * y);
    return r;
}
bool inv3(const R3& a, R3& out) {
    const float (*m)[3] = a.m;
    const float det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
                      m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    if (std::fabs(det) < 1e-12f || !std::isfinite(det)) return false;
    const float k = 1.0f / det;
    out.m[0][0] = (m[1][1] * m[2][2] - m[1][2] * m[2][1]) * k;
    out.m[0][1] = (m[0][2] * m[2][1] - m[0][1] * m[2][2]) * k;
    out.m[0][2] = (m[0][1] * m[1][2] - m[0][2] * m[1][1]) * k;
    out.m[1][0] = (m[1][2] * m[2][0] - m[1][0] * m[2][2]) * k;
    out.m[1][1] = (m[0][0] * m[2][2] - m[0][2] * m[2][0]) * k;
    out.m[1][2] = (m[0][2] * m[1][0] - m[0][0] * m[1][2]) * k;
    out.m[2][0] = (m[1][0] * m[2][1] - m[1][1] * m[2][0]) * k;
    out.m[2][1] = (m[0][1] * m[2][0] - m[0][0] * m[2][1]) * k;
    out.m[2][2] = (m[0][0] * m[1][1] - m[0][1] * m[1][0]) * k;
    return true;
}
// The rotation taking unit `from` to unit `to` the shortest way.
R3 arc(Vec3 from, Vec3 to) {
    const Vec3 c = cross(from, to);
    const float d = std::clamp(dot(from, to), -1.0f, 1.0f);
    const float s = length(c);
    if (s < 1e-5f) {
        R3 r;
        r.m[0][0] = r.m[1][1] = r.m[2][2] = 1;
        return r;
    }
    const Vec3 axis = c * (1.0f / s);
    const float ang = std::atan2(s, d);
    return of_quat({axis.x * std::sin(ang * 0.5f), axis.y * std::sin(ang * 0.5f), axis.z * std::sin(ang * 0.5f),
                    std::cos(ang * 0.5f)});
}

struct Aff {
    R3 r;
    Vec3 t;
};
Aff mul(const Aff& a, const Aff& b) { return {mul(a.r, b.r), mul(a.r, b.t) + a.t}; }
bool inverse(const Aff& a, Aff& out) {
    if (!inv3(a.r, out.r)) return false;
    out.t = mul(out.r, a.t) * -1.0f;
    return true;
}

// The weapon's last draw in the hand: the map from the game's weapon (where her animated hand holds it) to the weapon
// as drawn at the controller (B' = game_to_hand B for every bone), and the frame it was drawn.
Aff game_to_hand{};
int game_to_hand_frame = -1;
// The game's weapon against the one in the hand (session 6, the muzzle flash). The game attaches its weapon to her
// animated hand each update (sh3.c 0x495360) and draws it the frame after (run vr70: each draw shows the update before
// it); its recoil moves it up to 71 units a frame (vr74), so a map measured at one draw is a frame late for the next
// update's effects. Instead: the held bone's place in the weapon's own matrix (rigid: learnt at each draw from the
// update it shows) gives the weapon's matrix as the gun in the hand has it, `vr_weapon`, and anything the game places
// from its own weapon or hand at an update maps by vr_weapon x inverse(that update's matrix, `w_game`): its shots,
// light, the flash and smoke it projects (sh3vr.cpp sh3vr_effect_map). The game's matrix itself is left as it is: the
// knife's blade is drawn from it, and moved it was moved twice, stretched a metre from the hand (run vr78).
Aff w_game{};          // the game's own weapon matrix (world) at its last update, before it was moved
int w_game_frame = -100;
Aff held_in_weapon{};  // the drawn weapon's held bone in that matrix's own space
bool held_in_weapon_known = false;
Aff vr_weapon{};       // the weapon's matrix as the gun in the hand has it
int vr_weapon_frame = -100, weapon_applied_frame = -100;

// The game's weapon (its latest update) -> the gun in the hand; else the last draw's map; false: none.
bool live_weapon_map(Aff& m) {
    Aff iw;
    if (rt_frame - vr_weapon_frame <= 2 && rt_frame - w_game_frame <= 1 && inverse(w_game, iw)) {
        m = mul(vr_weapon, iw);
        return true;
    }
    if (game_to_hand_frame >= 0 && rt_frame - game_to_hand_frame <= 1) {
        m = game_to_hand;
        return true;
    }
    return false;
}
// The gun's own effects the game draws in screen space (the muzzle flash's quads, the ejected case, smoke): for a while
// after a shot, those near the gun are told apart (sh3vr.cpp sh3vr_effect_map: drawn whole at their place in the world,
// turned to face the head; combat_effect_rel). `game_gun`: the drawn weapon's held bone as the game placed it, last draw.
float effects_until = 0;
Vec3 game_gun{};
int game_gun_frame = -100;
int shots_fired = 0;
// The last shot's line in the game's world (the muzzle and the barrel's way, the recoil's kick not in it: gun_ray), as
// the game laid the flash's quads along it (vr276: from the shot's origin forward, within 2 units of the line).
Vec3 shot_from_w{}, shot_dir_w{};
bool shot_line_known = false;

// The bone palette: c48 on, three registers (rows of a 3x4) a bone, 16 bones.
constexpr int kPaletteStart = 48, kBones = 16;
bool bone_affine(const float vsc[96][4], int b) {
    for (int r = 0; r < 3; r++) {
        const float* row = vsc[kPaletteStart + b * 3 + r];
        const float l = row[0] * row[0] + row[1] * row[1] + row[2] * row[2];
        if (!std::isfinite(l) || std::fabs(l - 1.0f) > 0.08f || !std::isfinite(row[3])) return false;
    }
    return true;
}
// A palette slot that holds a bone at all, scaled or not (the beam saber's blade is stretched as it extends; a bone
// collapsed to a point has rows of 0): finite, no row longer than 64, not a register left from something else.
bool bone_finite(const float vsc[96][4], int b) {
    for (int r = 0; r < 3; r++) {
        const float* row = vsc[kPaletteStart + b * 3 + r];
        const float l = row[0] * row[0] + row[1] * row[1] + row[2] * row[2];
        if (!std::isfinite(l) || l > 64.0f * 64.0f || !std::isfinite(row[3])) return false;
    }
    return true;
}
Aff read_bone(const float vsc[96][4], int b) {
    Aff a;
    for (int r = 0; r < 3; r++) {
        const float* row = vsc[kPaletteStart + b * 3 + r];
        a.r.m[r][0] = row[0], a.r.m[r][1] = row[1], a.r.m[r][2] = row[2];
        (&a.t.x)[r] = row[3];
    }
    return a;
}
void write_bone(float vsc[96][4], int b, const Aff& a) {
    for (int r = 0; r < 3; r++) {
        float* row = vsc[kPaletteStart + b * 3 + r];
        row[0] = a.r.m[r][0], row[1] = a.r.m[r][1], row[2] = a.r.m[r][2];
        row[3] = (&a.t.x)[r];
    }
}

// ---------------------------------------------------------------- state

double now = 0;                 // seconds of VR frames
bool in_hand = false;           // the equipped weapon is drawn at the main hand (first person)
int last_weapon = -1;
uint32_t last_owned = 0;
int pending_equip = -1;         // asked of the game (sh3vr_actions)
bool pending_put_away = false;  // an extra weapon holstered: the game puts it away (sh3vr_actions)
int awaiting_draw = -1;         // ... until its weapon shows
double awaiting_until = 0;
bool weapon_draw_now = false;   // the draw being set up is the weapon's
// 0.1.8: the last weapon draw moved to the hand: its held palette slot (-1: not moved) and which of the weapon's draws
// it is (its signature, kWeapons' nv/np); the weapon placed for how many frames running (its own shape: once settled).
int mesh_slot = -1, mesh_sig = -1;
int placed_frames = 0, placed_weapon = -1;
double placed_at = 0;  // (session 56: when it was placed, weapon_shape_standin)
uint32_t skinned_strides[4]{};  // the vertex strides seen on the weapons' skinned draws
int n_strides = 0;
float kick = 0;                 // degrees, decaying
float flash_until = 0;          // the shot's flash and smoke in front of the muzzle until then: the guide dot looks past it

struct HolsterState {
    int content = -1;           // the weapon slot it holds
    bool hovered[2]{};
};
HolsterState holsters[kHolsterCount];
float body_yaw = 0;
bool body_yaw_set = false;

// Swings
struct Swing {
    Vec3 start;                 // tracking, where the path began
    Vec3 start_grip_w, start_tip_w;
    float travel = 0;
    bool active = false, armed = true;
    double last = -10;
    // Owner 65 (session 14): hits at contact. The hand's segment the frame before (world), for the frame's sweep; the
    // game's attack pressed for this swing; this swing has hit (one hit a swing, as the game's own attacks), and when.
    Vec3 seg_grip, seg_tip;
    bool seg_valid = false, fired = false, landed = false;
    double landed_at = -10;
    int sweeps = 0;             // the sweeps sent this swing (the log)
    float fast_for = 0;         // 0.1.3: real seconds the hand has kept the swing's speed (a short hold before it counts)
    // 0.1.7 (owner 140): the most this swing reached (the line telling why a fast swing gave no game attack)
    float most_speed = 0, most_fast = 0, most_net = 0;
    bool was_armed = false;
};
Swing swings[2];

// The sweeps sent to the game's battle step (queue_extra), to tell their hits from the game's own attack's: the way
// the game gives the hit (its tip's motion, 0x4B37AD) is each sweep's own, so a hit record with that way is its.
struct Sweep {
    int hand = -1, slot = -1, what = 0;
    int kind = 0, battle_id = -1;  // 0.1.18: the attack it was sent as (a heavy weapon's kind 3 told by its id too)
    float way[3]{};
    float speed = 0;
    double at = -10;
};
Sweep sweeps_sent[16];
int sweep_next = 0;
// A bare fist's hits (LIST 27: half the weakest melee weapon's damage): the characters a fist hit, until the game
// takes the damage (0x4B6A20 for them, sh3vr_hit_given).
struct FistHit {
    uint32_t character = 0;
    double at = -10;
};
FistHit fist_hits[4];

struct Pending {
    bool armed = false;
    bool landed = false;        // owner 65: the swing already hit at contact: the game's own volumes are dropped
    bool taken = false;         // the game's first volume took the swing; later ones follow the weapon frame by frame
    int slot = -1;
    double until = 0;           // the replacement holds while the game's attack lasts
    float prev_grip[3], prev_tip[3], cur_grip[3], cur_tip[3], radius = 0;
} pending;
double aim_pulse_until = 0, attack_from = 0, attack_until = 0, still_until = 0;

// The hit volumes VR adds (punches, clubs).
Sh3VrHit extra[4];
int n_extra = 0;
int punches_thrown = 0;

// The attack ids the game uses for each weapon's melee volume (learned from its queue).
struct Learned {
    int kind = 0, id = -1;
};
Learned learned[20];
bool learned_loaded = false;

int grab_frames = 0, light_frames = 0, pouch_frames = 0;
float play_time = 0.0f;  // seconds of play so far, 0 outside it (combat_frame)
double hand_used_at = -1.0;  // when a hand last used an event or took an item (hand_action_found), and where (world)
Vec3 hand_used_world;
// The flashlight (session 7, the owner's: "take it off their chest, and put it back on"): on her chest its beam goes
// where the head looks; a free hand closing on the chest pocket takes it and holds it (the beam from that hand, its
// trigger turns the light on and off); letting go puts it back on her chest.
int light_hand = -1;
bool light_trigger_down = false;
// LIST 45, "Take items with your hand": the spot a closing hand asked the game's action at (world), for the frames the
// action button is held for it (sh3.c's action check 0x4B9940 tests the event regions there, not in front of her).
struct {
    int hand = -1;
    Vec3 world;
    int frames = 0;
    bool found = false;
    int hover = -1;  // 0.1.7: what the hand could use as it closed (hand_hover's), for the log when nothing was used
    // 0.1.18 (issue 4: "Interaction with the world stops working often ... when i engage in combat of any kind"): a
    // hand that could use something and closed while the game was busy (a shot's or a swing's recovery: her action
    // step reads no button then) asks again until the game uses it, half a second at most
    double retry_until = 0;
    int tries = 0, press_in = 0;
} hand_action;
int hover_event[2] = {-1, -1};  // what each reaching hand can use now (hand_hover), -1 nothing
bool hover_door[2]{};            // 0.1.10: ... a door (sh3.c sh3_event_is_door)
// 0.1.10 (owner 170: "grabbing the knob/handle/whatever and then pulling it open, which would then start the load into
// the next section ... for all doors"; 171: on by default), "Open doors by hand": a hand closing on a door takes its
// handle and holds it; moved 10 cm level while held (pulled toward her, pushed away or slid aside), the door is used
// where the hand took it, as a closing hand used it before (the game's own door: its sound, its fade and the next
// room's load). Let go first, held 6 s, or the hand carried 50 cm from the handle (walked away): nothing opens.
struct DoorHold {
    int hand = -1, event = -1;
    Vec3 world;          // the palm where it took the handle (world): the game's check runs there
    Vec3 start, toward;  // the controller there, and level from it toward her head (tracking)
    float held = 0.0f, buzz_in = 0.0f;
} door_hold;
float prev_grip_value[2]{};
bool grip_held[2]{};
bool stowing[2]{};              // this grip closed at a holster of the held weapon's kind: letting go puts it away
Vec3 last_grip_w[2], last_tip_w[2];
bool last_seg_valid = false;

void load_learned() {
    learned_loaded = true;
    // 0.1.18 (issue 4): the game's own melee attacks, as its queue gave them on the rig (sh3quest_learned.ini): the
    // knife's slash (kind 2, attack 14), the steel pipe's (kind 3, 21), the katana's (2, 30), the maul's (3, 36) and the
    // extra melee weapon 9's (2, 47), so contact hits work from the first swing when the game's own attack is not
    // pressed (Heavy weapon swing animation off); what the game queues later replaces them (combat_melee_volume)
    static const int kKnown[5][3] = {{4, 2, 14}, {5, 3, 21}, {6, 2, 30}, {7, 3, 36}, {9, 2, 47}};
    for (const auto& k : kKnown)
        if (learned[k[0]].id < 0) learned[k[0]] = {k[1], k[2]};
    FILE* f = std::fopen("sh3quest_learned.ini", "r");
    if (!f) return;
    int s, k, id;
    while (std::fscanf(f, " %d %d %d", &s, &k, &id) == 3)
        // (0.1.18: attack 80, her stomp's, kept for a gun only: before 0.1.18 a stomp with a melee weapon drawn was
        // learned as that weapon's own attack, sh3.c sub_004ACE10)
        if (s >= 0 && s < 20 && !(id == 80 && s >= 4 && s <= 9)) learned[s] = {k, id};
    std::fclose(f);
}
void save_learned() {
    FILE* f = std::fopen("sh3quest_learned.ini", "w");
    if (!f) return;
    for (int s = 0; s < 20; s++)
        if (learned[s].id >= 0) std::fprintf(f, "%d %d %d\n", s, learned[s].kind, learned[s].id);
    std::fclose(f);
}

bool owned(int slot) { return slot >= 0 && slot < 32 && (game.weapons_owned >> slot & 1u); }

bool holster_on(int h) {
    switch (h) {
    case kGunHolster:
    case kMeleeHolster: return opt.holsters;
    case kPouch: return opt.holsters && opt.holster_pouch;
    case kLightPocket: return opt.chest_light_touch;  // the flashlight: its own switch, on with holsters off too
    case kAmmo: return reload_pouch_on();  // "Manual reload", a gun in the hand that reloads by hand
    // 0.1.18 (owner, after issue 4: "make it so you can grab from waist and shoulder for mags, left/right shoulder
    // accordingly. this will be the default"): "Magazines over your shoulder", on to start, beside the belt's pouch
    case kAmmoShoulder: return opt.mag_shoulder && reload_pouch_on();
    }
    return false;
}
// 0.1.6 (owner 122: "lets switch holsters ... so gun is on bottom right hip now and melee is on top right shoulder ...
// with toggles for perference"): "Gun on the hip, melee on the shoulder" (on to start) puts the gun's holster at the
// main-hand hip and the melee weapon's over the main-hand shoulder; off, as 0.1.0-0.1.5 had them (the gun over the
// shoulder, the melee weapon at the hip). Each holster still gives back the weapon of its kind last put there.
bool holster_at_shoulder(int h) {
    return (h == kGunHolster && !opt.gun_on_hip) || (h == kMeleeHolster && opt.gun_on_hip);
}
bool holster_at_hip(int h) {
    return (h == kGunHolster && opt.gun_on_hip) || (h == kMeleeHolster && !opt.gun_on_hip);
}
const char* holster_name(int h) {
    if (h == kGunHolster) return opt.gun_on_hip ? "hip (guns)" : "shoulder (guns)";
    if (h == kMeleeHolster) return opt.gun_on_hip ? "shoulder (melee)" : "hip (melee)";
    static const char* const kNames[] = {"", "", "belt pouch", "chest pocket", "ammo pouch", "shoulder ammo pocket"};
    return h >= 0 && h < kHolsterCount ? kNames[h] : "?";
}

// The holster's place (tracking: x right, y up, -z forward from the eyes): on the body, turned with it; left-handed
// mirrors left and right. The shoulder's is at the top of the main-hand shoulder, a little behind it (reached over the
// shoulder, the way a slung weapon is); the hip's at the main-hand hip; the supplies pouch at the other hip, a little
// behind it; the ammo pouch in front of that, at the front of the belt (where magazine pouches are worn); the shoulder
// ammo pocket over the off hand's own shoulder (0.1.18: the left one, the right when left-handed), a little behind it as
// the shoulder holster is.
Vec3 holster_place(int h) {
    const float H = player_height_m();
    const float mx = opt.left_handed ? -1.0f : 1.0f;
    Vec3 l;
    if (holster_at_shoulder(h)) l = {0.16f * mx, -0.10f * H, 0.08f};
    else if (holster_at_hip(h)) l = {0.20f * mx, -0.40f * H, -0.02f};
    else if (h == kPouch) l = {-0.20f * mx, -0.40f * H, 0.06f};
    else if (h == kAmmo) l = {-0.10f * mx, -0.38f * H, -0.06f};
    else if (h == kAmmoShoulder) l = {-0.16f * mx, -0.10f * H, 0.06f};
    else l = {0.0f, -0.22f * H, -0.12f};  // the chest pocket: the flashlight
    if (opt.seated && (holster_at_hip(h) || h == kPouch || h == kAmmo)) l.y = -0.33f * H;
    // From the eyes with the head level: looking down at the belt does not take the belt down with the eyes.
    return level_eyes(fi.head) + rotate(yaw_quat(body_yaw), l);
}
// How near the hand must come (m). 0.1.6 (owner 122: "add radius options for weapon holsters AND mag holsters ... the
// radius for mag grabbing is a bit too small, so make it a bit larger"): "Weapon holster radius" (18 cm to start: the
// shoulder's was 18, the hip's 16) for both weapon holsters, "Ammo pouch radius" (14 cm to start; it was 10). Where two
// places overlap the nearest is taken (update_holsters).
float holster_radius(int h) {
    switch (h) {
    case kGunHolster:
    case kMeleeHolster: return std::clamp(opt.holster_radius_cm, 5.0f, 40.0f) * 0.01f;
    case kAmmo:
    case kAmmoShoulder: return std::clamp(opt.ammo_pouch_radius_cm, 5.0f, 40.0f) * 0.01f;
    case kLightPocket: return std::clamp(opt.chest_light_radius_cm, 4.0f, 20.0f) * 0.01f;  // 0.1.17: 7 cm (was 13)
    default: return 0.13f;
    }
}

// Which weapons a holster takes.
bool fits(int h, int slot) { return slot > 0 && holster_of(slot) == h; }

// The weapon's line from the hand (tracking): melee along the fist (the grip's -Z, through the fist to the thumb),
// guns along the controller's pointing.
Vec3 weapon_axis(int slot, int hand) {
    const HandState& s = hands[hand];
    const WeaponInfo* w = info_of(slot);
    if (w && (w->kind == kGun || w->kind == kStun)) return rotate(s.aim.orientation, Vec3{0, 0, -1});
    return rotate(s.grip.orientation, Vec3{0, 0, -1});
}

// Two hands on a weapon whose hold is not measured: the line from the main hand through the other (when the other
// holds the foregrip).
bool two_hand_line(int slot, Vec3& line) {
    const int mh = main_hand(), oh = off_hand();
    const WeaponInfo* w = info_of(slot);
    if (!w || !w->aims_two_handed || !hands[oh].on_foregrip || !hands[mh].valid || !hands[oh].valid) return false;
    const Vec3 d = hands[oh].grip.position - hands[mh].grip.position;
    if (length(d) < 0.08f) return false;
    line = normalized(d);
    return true;
}

// ---------------------------------------------------------------- the weapon's frame each frame

float rad(float deg) { return deg * kPi / 180.0f; }
float ease_of(float rate) { return 1.0f - std::exp(-rate * frame_dt()); }

Pose body_shown[2];        // the hands as sh3vr_body.cpp left them this frame (the controllers, or held at a wall)
float wall_back = 0;       // metres the weapon in the hand (and the hand) is held back from a wall
bool wall_touching = false;
Vec3 reach_from, reach_to; // tracking: the weapon's line as the controller holds it (palm to tip), for its probes
bool reach_valid = false;
int hand_role[2]{};        // 1 the main hand round the weapon's grip, 2 the other hand on its second grip
// The other hand's share of the second grip (0 at its controller, 1 on the grip): eased on as it takes the grip (about
// 0.1 s) and off as it lets go (about 0.15 s), so neither the hand nor a two-handed weapon's line (and the main hand
// round it) jumps (owner, session 13: "be sure two hand grip works/looks smoothly on all guns/weapons").
float two_w = 0;
// Session 57: the take went onto the grip at once (took_at_once in the hand's placing), so the hand is on it whole while
// two_w still eases: its fingers wrap and its thumb's skin is read at once (combat_two_hand_ease). In build 387's vr1291
// the steel pipe's hand was on its grip from the take's first frame, but its fingers kept the free hand's curls until
// two_w reached 0.99, the skin round her knuckles 1.9 to 3.8 mm in the pipe for 15 frames.
bool two_at_once = false;
// A weapon in both hands held back toward her (tracking, metres) where its second grip lies past her other arm's reach
// (session 13, vr195: the submachine gun's left hand left at her arm's end beside the receiver, not on its front): eased.
Vec3 reach_pull;
bool reach_pulled = false;
constexpr float kReachPullMax = 0.20f;
constexpr float kMainEyesNear = 0.30f;  // (session 52: the hold back keeps her main hand this far from her eyes)
constexpr float kMainReachPullMax = 0.40f;  // (0.1.11, owner 193: the main hand's, combat_frame)
Quat q_mix(Quat a, Quat b, float t) {
    if (a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0) b = Quat{-b.x, -b.y, -b.z, -b.w};
    Quat q{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
    const float n = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return n > 1e-6f ? Quat{q.x / n, q.y / n, q.z / n, q.w / n} : a;
}

// 0.1.8: a fitted place's turn (model space): about the weapon's right, then about the grip's own line `rod`.
// Session 54: an other hand's turn across its palm (`palm`, model space) first.
Quat place_turn(const WeaponFrame& f, Vec3 rod, const GripPlace* g, const Vec3* palm = nullptr) {
    if (!g || (g->pitch == 0.0f && g->roll == 0.0f && (g->yaw == 0.0f || !palm))) return Quat{};
    const Quat q = quat_axis(f.right, rad(g->pitch)) * quat_axis(normalized(rod), rad(g->roll));
    return palm && g->yaw != 0.0f && length(*palm) > 1e-4f ? q * quat_axis(normalized(*palm), rad(g->yaw)) : q;
}
// 0.1.8: a right hand's pose (tracking) mirrored across the weapon's middle (the measured hold's plane, mirrored_point's)
// into the left hand's: OpenXR's two grip poses are mirror images of each other with their x the other way.
Pose mirrored_pose(const WeaponFrame& f, const Pose& r) {
    const Vec3 n = frame_dir(f, f.right), c = frame_point(f, f.hold->palm);
    auto M = [&](Vec3 v) { return v - n * (2.0f * dot(v, n)); };
    const Vec3 x = M(rotate(r.orientation, Vec3{1, 0, 0})) * -1.0f, y = M(rotate(r.orientation, Vec3{0, 1, 0})),
               z = M(rotate(r.orientation, Vec3{0, 0, 1}));
    return {r.position - n * (2.0f * dot(r.position - c, n)), quat_of_axes(x, y, z)};
}

// ---------------------------------------------------------------- anatomical grip anchors (session 57)
//
// Owners 240-243 (2026-12-04; "who one hands a pistol like that", "we have been working on weapon grips for way too
// long", the rebuild brief): why the grips kept breaking. A gun is placed from the controller's aim (build_frame) and
// her hand put on it at a fitted place: a shift and a turn from the game's own hand bone (made for the third-person
// view), each found by a search for where her drawn hand does not clip, then patched owner by owner (the handgun's hand
// 7 units across for its thumb, each main hand turned toward the aim for its wrist). Nothing in that data said where a
// hand holds a gun, so every fix moved the hand somewhere another rule broke: build 392's handgun fist sat 2.4 cm down
// its grip and 1.4 cm off its middle, the gun standing out of the top of her fist (vr1426, vr1486). The anchors here
// are the grip itself, from each gun's own measurements (kHolds: the grip's line `rod`, its barrel `fwd`): her fist
// round the grip's line, centred across it, at the height a shooter's hand takes (the web of the hand up under the
// tang, the middle finger under the trigger guard), the back of her hand along the barrel (seen from above, the barrel
// in line with the forearm); her fingers then close onto the grip and her index onto the trigger (body_fingers). The
// references: shooting guides (Outdoor Life's and Field & Stream's pistol grips: the web high against the tang, the
// barrel in line with the forearm, the wrist straight); FRIK's weapon offsets and our own Ratchet and Jak ports' mounts
// (hand.h: the hand is the grip pose, the weapon's handle point in the palm); godot-xr-tools' grab points (a hand pose
// is a frame on the object). Her hand is laid by her own landmarks (her_hands, her grip space): her knuckles' line
// (little finger to index) along the grip's line, her hand's along axis (the grip pose's -Y) turned to the barrel, her
// fist's centre (the grip pose's origin, OpenXR's) on the anchor. No search, no per-weapon turn: one rule for every
// gun held by a pistol grip (the handgun, the shotgun's stock, the submachine gun, the flamethrower). The fist holds
// (the stun gun and the melee weapons) keep their path: the weapon in the hand as the game holds it.
struct GripAnchor {
    bool on;
    Vec3 knuckle;  // model units (the held bone's): her index knuckle's joint, right-handed
    float turn;    // degrees about the grip's line: her hand's along axis turned out from the barrel (her wrist
                   // behind the grip, the forearm in line with the barrel seen from above)
    float tilt;    // degrees about her palm's normal: her knuckles' line tilted off the grip's, her little finger's
                   // knuckle forward (a grip runs slantwise across a palm, the oblique palmar crease: its top in the
                   // web by the index knuckle, its foot in the heel of the hand under the little finger)
};
// Session 57b (vr1488): the first anchors put her grip space's origin (OpenXR's grip point) on the grip's middle. On her
// model that point lies 4.5 cm behind her knuckles and 3 cm under them, behind the hole of her fist, so her fist closed
// on the air in front of the handgun's grip: her knuckles at the front strap, the fingers straight out past it (curls
// 0.08 to 0.48, stopped on the trigger guard), the heel of her thumb 1.3 cm in the grip. The anchor is now her own
// landmark: her index knuckle's joint, laid where the game's own gripping hand has it (SH3_REF_DUMP, ref193/ref0.txt:
// one hand that the handgun, the submachine gun and the flamethrower were each modelled round, its knuckles' skin x
// 38.6 to 49.4 along the grip's right side, the index's at 46.8 13.8 5.5; the joint 8 mm in from the skin), her fingers
// round the front strap from there and her index forward to the trigger as the game's own. The shotgun's (bone 1, y
// down): its own hand's index knuckle on the stock's wrist under the receiver's back (-248.5 22.0, its skin).
// Session 57b (fresh-draw runs vr1491-1501, one place a run: a hand's fingers wrap only as it takes the weapon): her
// fingers are longer than the game hand's, so at its knuckle place they reached straight past the front strap; her index
// knuckle 4 units forward and out (52 13 2.5) with the grip tilted 20 degrees across her palm put her index on the
// trigger (curl 0.17, its pad on the blade the whole pull) and her middle, ring and little fingers round the front strap
// (0.80 0.47 0.58; vr1497); higher (1498, 1500) her middle finger stopped on the trigger guard. The submachine gun and the
// flamethrower share the game's hand place (bone 0), so theirs start there too.
// Session 58 (fresh-draw fits, several places a run, rigtools/s58): the submachine gun's index knuckle 5 units back and
// 1.5 up from the handgun's (vr1507: the index on the trigger at 0.16, M R L 0.78 0.46 0.50, the knuckles 1.6 mm in).
// The shotgun: at the game's own knuckle place (vr1508-1509, the knuckle 3 to 11.5 units off the centre plane) her
// straight index lay 6 to 15 mm in the receiver and her other fingers closed on the air in front of the stock's wrist
// (all 0.80); as on the bone-0 guns (the knuckle 13.5 units off the centre plane, the trigger 18 to 20 ahead) the knuckle
// goes out to -13 and back to -258, her hand turned 35 about the wrist's line and tilted -20 (the little finger's knuckle
// back, along the stock's slant): the index on the trigger at 0.20, M R L 0.74 0.71 0.80 round the wrist, the thumb over
// her middle finger (vr1510 c7). The tilt the other way and turn 20 laid the pad on the blade nearly straight (curl 0.04
// to 0.15) with the finger 6 to 9 mm in the gun (sh3vr_body.cpp trigger_why's log).
// Its wrist (vr1518, build 405): at that place 158-303% of its range at every picture, 48 degrees toward the little
// finger (build 392's: 110-221%). Tilted the other way (vr1524-1526, eight places a run) the wrist came into range, but
// at turns 35-50 her middle finger's tip met the trigger guard at once and stayed straight beside the index (joints
// 0.05-0.26); lower down the stock's wrist (y 26-30) it closes under the guard with the ring and little fingers. Every
// place with all three wrapped read the wrist at 97-108%, its bend to the side at the range's end (arm IK); the lowest
// is baked: -258 30 -13, turned 40, tilted 15 (vr1526 c5: the index on the trigger at 0.21, M R L 0.80, the thumb 0.1
// mm off, the knuckles 14 mm clear, the palm 11.7 mm in, hidden; the wrist 98-102%).
// The flamethrower: no anchor at the handgun's place or turned +20 to +50 laid her fingers round its grip (vr1507-1512:
// closed on nothing or flat along it); build 392's fitted place read as an anchor (place_as_anchor_check, vr1514) wrapped
// them (56.8 7.0 -0.4, turned -22, tilted 17.6), and a unit lower, turned -26 and tilted 20 (vr1516 c7): M R L 0.53
// 0.50 0.55 round the front strap, the thumb round the back, the palm 0.4 mm and the knuckles clear. Its model has no
// trigger (no faces there), so her index lies along the frame under the receiver (curl 0.11), as a finger kept off a
// trigger; down the grip from there (vr1517) it closed round the strap too, but the palm went 8.5 to 9 mm in the grip
// and the knuckles 4 mm.
// Session 59 (build 415; build 414's hold193, vr1595, the handgun in the players' video poses): tilted 20, her hand lay
// 29 degrees off the controller's aim ray (build 392's fitted hand 8) and her wrist bent about 19 degrees further toward
// the thumb than build 392's in most poses: past its range turned left 45 (132%) and right 45 (103%), and tipped up close
// to the face, the players' own complaint, 250% (392: 137%). Tried at its knuckle point (SH3_ANCHOR; hold193 and
// pics383's handgun set each, vr1631-vr1637): tilted 10 or 0 the wrist bent past its range held close (115%, 143%) and
// tilted 0 in pics383's pulls from the left (to 209%); turned 10 her index left the trigger and her knuckles went 6.4 mm
// into the grip. Tilted 15: every pose but the tipped-up ones within range in both (turned left 45 100%, held close 95%,
// right 45 87%; pics383 to 74%), tipped up close 223%, the index on the trigger (0.18), knuckles 2.1 mm in, fingers 1.0
// and thumb 0.8 mm clear. (Tipped well up no tilt keeps it within range: no elbow can.)
GripAnchor anchors[kProfiles] = {
    {true, {52.0f, 13.0f, 2.5f}, 20.0f, 15.0f},  // handgun (vr1497; tilt 15: vr1636/vr1637)
    {true, {-258.0f, 30.0f, -13.0f}, 40.0f, 15.0f},  // shotgun (bone 1, y down; vr1526 c5)
    {true, {47.0f, 14.5f, 2.5f}, 20.0f, 20.0f},  // submachine gun (vr1507)
    {false, {}, 0.0f},                           // stun gun (a fist hold)
    {false, {}, 0.0f},                           // knife
    {false, {}, 0.0f},                           // steel pipe
    {false, {}, 0.0f},                           // katana
    {false, {}, 0.0f},                           // maul
    {false, {}, 0.0f},                           // beam saber
    {true, {56.8f, 6.0f, -0.4f}, -26.0f, 20.0f},  // flamethrower (its pistol grip behind the tank; vr1516 c7)
};
// Session 65 (owner 262, 2026-12-05, 0.1.15's headset video: the handgun's other hand beside its grip, palm up under it
// or in front of the trigger guard, its fingers curled into its own palm in the air, "every single finger curling around
// the gun properly", with pictures of two-hand pistol grips at its end): that hand kept build 392's fitted place, made
// round her main fist at 392's place and only carried with it to the anchor (anchor_second_follow). The two-hand pistol
// grip the references show (the thumbs-forward grip, as VR games pose a support hand): the other hand's palm on the
// grip's side her main hand's fingertips cover, facing the grip, its knuckles upright at the grip's front corner; its
// fingers wrapped over her main hand's fingers round the front strap; its thumb forward along the frame. So that hand has
// its own anchor, laid as the main hand's is: the anchor of a right hand on the weapon's right side, mirrored across the
// weapon's middle onto the left (second_anchor_pose; a left-handed player's right hand takes it as it is), with authored
// finger curls and an authored thumb (support_curls, sh3vr_body.cpp support_thumb). The rig's runs (vr1830-vr1841, her
// hand's points in the model logged): a turn above 0 swung her wrist in behind the grip and her palm 13-19 mm into it
// (vr1832-1834); below 0 her palm faced up and back, the hand reaching for the gun (vr1837); turned 0 and tilted 5 with
// the index knuckle at 64 -5 (9 out: 1.8 cm left of the grip's left panel), her palm on the grip (4 mm at the most in
// it), her fingertips round the front of her main hand's fingers, her thumb forward along the frame's side (vr1841 s1).
// Only the handgun: the other guns' other hands hold their own grips (the pump, the submachine gun's and flamethrower's
// fronts).
GripAnchor second_anchors[kProfiles] = {
    {true, {64.0f, -5.0f, 9.0f}, 0.0f, 5.0f},  // handgun (session 65: vr1841 s1)
    {false, {}, 0.0f}, {false, {}, 0.0f}, {false, {}, 0.0f}, {false, {}, 0.0f}, {false, {}, 0.0f},
    {false, {}, 0.0f}, {false, {}, 0.0f}, {false, {}, 0.0f}, {false, {}, 0.0f},
};
// Testing (the rig): SH3_ANCHOR_OFF=1 the fitted places (build 392's); SH3_ANCHOR="p:x,y,z,turn[,tilt][@frame];..." sets
// profile p's anchor from that frame on (logged), as SH3_PLACE sets a place; SH3_ANCHOR2 the same for the other hand's
// (session 65).
bool anchors_off() {
    static const bool v = std::getenv("SH3_ANCHOR_OFF") && std::atoi(std::getenv("SH3_ANCHOR_OFF")) == 1;
    return v;
}
int anchor_set_frame = -1;  // the frame an SH3_ANCHOR entry last took effect (anchor_check reads the hand again)
struct AnchorEnv {
    struct At {
        int p, frame;
        Vec3 c;
        float turn, tilt;
        bool done;
    };
    At list[24];
    int n = -1;
};
void anchor_env_read(AnchorEnv& env, const char* var, GripAnchor* table, int* set_frame);
void anchor_env_frame() {
    static AnchorEnv env;
    anchor_env_read(env, "SH3_ANCHOR", anchors, &anchor_set_frame);
}
void second_anchor_env_frame() {
    static AnchorEnv env;
    anchor_env_read(env, "SH3_ANCHOR2", second_anchors, nullptr);
}
void anchor_env_read(AnchorEnv& env, const char* var, GripAnchor* table, int* set_frame) {
    using At = AnchorEnv::At;
    At* const list = env.list;
    int& n = env.n;
    if (n < 0) {
        n = 0;
        const char* v = std::getenv(var);
        while (v && *v && n < 24) {
            At& e = list[n];
            e = At{-1, -1, {}, 0.0f, 0.0f, false};
            int used = 0;
            if (std::sscanf(v, "%d:%f,%f,%f,%f%n", &e.p, &e.c.x, &e.c.y, &e.c.z, &e.turn, &used) != 5 || used <= 0) {
                rt_log("VR: %s: \"%s\" not read (p:x,y,z,turn[,tilt][@frame])", var, v);
                break;
            }
            v += used;
            if (*v == ',') {
                int u3 = 0;
                if (std::sscanf(v, ",%f%n", &e.tilt, &u3) == 1 && u3 > 0) v += u3;
            }
            if (*v == '@') {
                int f = 0, u2 = 0;
                if (std::sscanf(v, "@%d%n", &f, &u2) == 1 && u2 > 0) e.frame = f, v += u2;
            }
            n++;
            while (*v == ';' || *v == ' ') v++;
        }
    }
    for (int i = 0; i < n; i++) {
        At& e = list[i];
        if (e.done || rt_frame < e.frame || e.p < 0 || e.p >= kProfiles) continue;
        e.done = true;
        table[e.p] = GripAnchor{true, e.c, e.turn, e.tilt};
        if (set_frame) *set_frame = rt_frame;
        rt_log("VR: frame %d: %s: %s's %s %.1f %.1f %.1f, turned %.0f, tilted %.0f", rt_frame, var,
               kWeapons[e.p].name, set_frame ? "anchor" : "other hand's anchor", e.c.x, e.c.y, e.c.z, e.turn, e.tilt);
    }
}
// Profile p's anchor, or null (a fist hold, or none, or the rig's SH3_ANCHOR_OFF).
const GripAnchor* anchor_of(int p) {
    anchor_env_frame();
    if (p < 0 || p >= kProfiles || anchors_off() || !anchors[p].on || !kHolds[p].known || kHolds[p].fist) return nullptr;
    return &anchors[p];
}
// Her hand's frame in its grip space: her knuckles' line (little finger to index, her right hand as built), then her
// hand's along axis (the grip pose's -Y) square to it, then the two's cross (out of her palm: the grip pose's -X).
void anchor_hand_axes(Vec3& a1, Vec3& a2, Vec3& a3) {
    const HerHand& hh = her_hands[kRight];
    a1 = Vec3{0, 0, -1};
    if (hh.valid) {
        const Vec3 k = hh.f[kIndex].knuckle - hh.f[kPinky].knuckle;
        if (length(k) > 0.02f) a1 = normalized(k);
    }
    const Vec3 al{0, -1, 0};
    a2 = normalized(al - a1 * dot(al, a1));
    a3 = cross(a1, a2);
}
// The weapon's frame for her hand (model, unit): the grip's line, the barrel square to it, the two's cross (into the
// grip from its right side).
void anchor_weapon_axes(const WeaponFrame& f, Vec3& b1, Vec3& b2, Vec3& b3) {
    b1 = normalized(f.hold->rod);
    b2 = normalized(f.fwd - b1 * dot(f.fwd, b1));
    b3 = cross(b1, b2);
}
// A vector of her right hand's grip space laid into the weapon's model space as anchor `a` lays her hand: her along
// axis on the barrel turned out by the anchor's turn (toward the weapon's right, away from b3), about the grip's line;
// then tilted about her palm's normal by its tilt (her knuckles' line off the grip's, the little finger's end forward).
Vec3 anchor_to_model(const WeaponFrame& f, const GripAnchor& a, Vec3 v) {
    Vec3 a1, a2, a3, b1, b2, b3;
    anchor_hand_axes(a1, a2, a3);
    anchor_weapon_axes(f, b1, b2, b3);
    const float t = rad(a.turn), s = rad(a.tilt);
    const Vec3 c2 = b2 * std::cos(t) - b3 * std::sin(t), c3 = cross(b1, c2);
    const Vec3 d1 = b1 * std::cos(s) - c2 * std::sin(s), d2 = c2 * std::cos(s) + b1 * std::sin(s);
    return d1 * dot(a1, v) + d2 * dot(a2, v) + c3 * dot(a3, v);
}
// Her right hand's index knuckle in her grip space (metres; vr1488's reading where her model is not read yet)
Vec3 anchor_knuckle_grip() {
    const HerHand& hh = her_hands[kRight];
    return hh.valid ? hh.f[kIndex].knuckle : Vec3{0.029f, -0.0375f, -0.040f};
}
// Her grip space's origin on the weapon (model units, right-handed: the controller's grip point there): her index
// knuckle on the anchor, moved by the player's own move of the weapon in her hand (0.1.11, owner 194: "Move in hand",
// in_hand_shift).
Vec3 anchor_centre(const WeaponFrame& f, const GripAnchor& a) {
    return a.knuckle + in_hand_shift(f.profile) - anchor_to_model(f, a, anchor_knuckle_grip()) * (1.0f / f.scale);
}
// The main hand's pose (tracking) on the weapon's anchor: her right hand's, mirrored for a left-handed player (the
// weapon's middle, mirrored_pose). False: no anchor for this weapon.
bool anchor_hand_pose(const WeaponFrame& f, Pose& out) {
    const GripAnchor* a = anchor_of(f.profile);
    if (!a || !f.hold) return false;
    const Vec3 X = frame_dir(f, anchor_to_model(f, *a, {1, 0, 0})), Y = frame_dir(f, anchor_to_model(f, *a, {0, 1, 0})),
               Z = frame_dir(f, anchor_to_model(f, *a, {0, 0, 1}));
    const Pose r{frame_point(f, anchor_centre(f, *a)), quat_of_axes(X, Y, Z)};
    out = f.mirror ? mirrored_pose(f, r) : r;
    return true;
}
// Profile p's other hand's anchor (session 65), or null: none, or her main hand not on its own anchor.
const GripAnchor* second_anchor_of(int p) {
    second_anchor_env_frame();
    if (!anchor_of(p) || !kHolds[p].second || !second_anchors[p].on) return nullptr;
    return &second_anchors[p];
}
// A point (model units) on the weapon's other side, across its middle as mirrored_pose mirrors.
Vec3 across_middle(const WeaponFrame& f, Vec3 p) { return p - f.right * (2.0f * dot(p - f.hold->palm, f.right)); }
// The other hand's grip point on its anchor (model units): the right hand's there mirrored onto the left, a left-handed
// player's right hand's as it is; with the player's move of the weapon in her hand, as her main fist's (anchor_centre).
Vec3 second_anchor_point(const WeaponFrame& f, const GripAnchor& a) {
    const Vec3 c = anchor_centre(f, a);
    return f.mirror ? c : across_middle(f, c);
}
// The other hand's pose (tracking) on its anchor. False: none for this weapon.
bool second_anchor_pose(const WeaponFrame& f, Pose& out) {
    const GripAnchor* a = second_anchor_of(f.profile);
    if (!a || !f.hold) return false;
    const Vec3 X = frame_dir(f, anchor_to_model(f, *a, {1, 0, 0})), Y = frame_dir(f, anchor_to_model(f, *a, {0, 1, 0})),
               Z = frame_dir(f, anchor_to_model(f, *a, {0, 0, 1}));
    const Pose r{frame_point(f, anchor_centre(f, *a)), quat_of_axes(X, Y, Z)};
    out = f.mirror ? r : mirrored_pose(f, r);
    return true;
}
// Session 65 (owners 262-264: "every single finger curling around the gun properly", "look like most, if not every
// other VR game where you're two-handing a gun"): the other hand on a weapon with an authored second anchor (above) is
// drawn with authored finger curls, index, middle, ring and little finger, a cup round her main hand's fingers with
// each lower finger a little more closed, as VR games pose a support hand. Nothing closes them by contact: that left
// them half open where they first met her main hand, or shut on air below it (vr1830, vr1831). Its thumb is authored
// too, forward along the frame (sh3vr_body.cpp support_thumb). Not where it took hold away from the second grip (Hold
// weapons anywhere: its fingers close on the part there). Testing: SH3_SUPPORT="p:i,m,r,l[@frame];..." (the rig).
GripAnchor support_curls[kProfiles] = {
    {true, {0.65f, 0.68f, 0.71f}, 0.74f, 0.0f},  // handgun (index, middle, ring; little in the turn's place: vr1841)
    {false, {}, 0.0f}, {false, {}, 0.0f}, {false, {}, 0.0f}, {false, {}, 0.0f}, {false, {}, 0.0f},
    {false, {}, 0.0f}, {false, {}, 0.0f}, {false, {}, 0.0f}, {false, {}, 0.0f},
};
bool native_main_pose(const WeaponFrame& f, int h, const GripPlace* g, Pose& out);  // (below)
Vec3 model_of(const WeaponFrame& f, Vec3 t);                                         // (below)
// The handgun's other hand wraps her main fist (kHolds' notes): its fitted place was fitted round her fist at build
// 392's place, so it goes with her fist from there to the anchor as one body, turned as her fist is turned and moved as
// it is moved: `from` her fist at 392's place, `to` on the anchor (tracking; each with the player's move in hand, and
// mirrored for a left-handed player, as her fist is drawn). Session 58 (vr1522): session 57 only moved its point by the
// fists' difference, and only where second_point read it, not the hand as drawn (second_hand_pose), so its palm sat
// 9 mm into the back of her fist where build 392's sat 0.4 mm. False: no anchor, or not the handgun (the other weapons'
// other hands keep to their own grips).
bool anchor_second_follow(const WeaponFrame& f, Pose& from, Pose& to) {
    if (f.profile != 0 || !f.hold || !anchor_of(f.profile)) return false;
    const int mh = main_hand();
    return anchor_hand_pose(f, to) && native_main_pose(f, mh, main_fit(f.profile, mh), from);
}
// A point of the handgun's other hand (model units) taken with her fist to the anchor (unchanged where there is none).
Vec3 anchor_second_point(const WeaponFrame& f, Vec3 model) {
    Pose a, b;
    if (!anchor_second_follow(f, a, b)) return model;
    return model_of(f, b.position + rotate(b.orientation * conjugate(a.orientation), frame_point(f, model) - a.position));
}
// The turn (tracking) her fist takes from 392's place to the anchor, for the handgun's other hand (none where none).
Quat anchor_second_turn(const WeaponFrame& f) {
    Pose a, b;
    return anchor_second_follow(f, a, b) ? b.orientation * conjugate(a.orientation) : Quat{};
}

// The main hand's pose (tracking) round the weapon's grip at place g (null: 0.1.7's): the game's own hand's bone moved
// and turned about its fist's centre (a left-handed player's: the right hand's there, mirrored), else the measured
// hold's fist.
bool main_hand_pose(const WeaponFrame& f, int h, const GripPlace* g, Pose& out) {
    if (anchor_hand_pose(f, out)) return true;  // (session 57: a gun's main hand on its anatomical anchor)
    return native_main_pose(f, h, g, out);
}
// The same at the fitted place (build 392's way): the weapons without an anchor, and the handgun's other hand's start
// (anchor_second_follow).
bool native_main_pose(const WeaponFrame& f, int h, const GripPlace* g, Pose& out) {
    const Hold& hd = *f.hold;
    const Quat R = place_turn(f, hd.rod, g);
    const Vec3 shift = g ? g->shift : Vec3{};
    if (const NativeGrip* ng = f.mirror ? main_native(f.profile) : native_of(f.profile, h)) {
        Vec3 axes[3];
        for (int i = 0; i < 3; i++) axes[i] = frame_dir(f, rotate(R, ng->ax[i]));
        const Vec3 o = frame_point(f, ng->palm + rotate(R, ng->o - ng->palm) + shift);
        if (!f.mirror) return ik_pose_for_hand_bone(h, axes, o, out);
        Pose r;
        if (!ik_pose_for_hand_bone(kRight, axes, o, r)) return false;
        out = mirrored_pose(f, r);
        return true;
    }
    const float mx = h == kLeft ? -1.0f : 1.0f;
    out = hand_round(h, frame_point(f, hd.palm + shift), frame_dir(f, rotate(R, hd.rod)),
                     frame_dir(f, rotate(R, f.right * -mx)));
    return true;
}
Vec3 model_dir(const WeaponFrame& f, Vec3 t);  // (below)
// The other hand's pose (tracking) on the second grip at its natural spot, at place g (the fitted one; the search's
// candidates), her finger hand: the hold's second rod and palm turned by the place, mirrored for a left-handed player.
Pose second_hand_pose(const WeaponFrame& f, int h, const GripPlace* g) {
    const Hold& hd = *f.hold;
    // 0.1.8 (owner 147: "every second hand wrapped properly"; vr395's pictures): the steel pipe's, katana's, maul's and
    // beam saber's other hands, fitted on their own, lay under the handle palm up with a third of the palm on it and
    // their fingers closing in the air below it, while each main hand's fist (fitted, its fingers closed round the
    // handle) was right. Two hands on one handle hold it alike, each the mirror image of the other across the plane of
    // the handle and the blade's back (the right hand's palm on the handle's right, the left's on its left, both thumbs
    // over the top): the other hand is the main hand's grip, as drawn, mirrored across that plane through the handle's
    // own line (its first capsule, kShapes) and slid along that line to where the other hand takes hold (the second
    // grip's spot, the player's Two-hand grip spot with it), so it closes round the handle as the main hand does.
    // vr400: slid along the weapon's forward instead (the katana's 6 degrees off its handle's line) and by the hold's
    // spacing from a main hand the fit had moved, the maul's other hand closed on air past its shaft's end: the slide is
    // now along the handle itself, the hand kept on it (its centre 3.5 cm in from either end, so its little finger stays
    // on the pommel) and a fist's width (8.5 cm) from the main hand, on the main hand's other side where that side has
    // no room. SH3_GRIP_FIT=0 (the rig): 0.1.7's.
    if (hd.fist && hd.second && f.shape && f.shape->n > 0 && grip_fit_mode_on()) {
        const int mh = main_hand();
        Pose m;
        if (h != mh && main_hand_pose(f, mh, main_fit(f.profile, mh), m)) {
            const Cap& c0 = f.shape->c[0];
            const float len = length(c0.b - c0.a);
            const Vec3 u = (c0.b - c0.a) * (1.0f / std::max(len, 1e-4f));
            const float per_m = 1.0f / std::max(f.scale, 1e-6f);  // model units a metre
            const float end = 0.035f * per_m, apart = 0.085f * per_m;
            const float dm = dot(f.palm - c0.a, u);  // the main fist's centre along the handle
            static const GripPlace kNoPlace{};  // (its slide along the handle: the hold's spot, not the fitted place's)
            float d2 = std::clamp(dot(second_natural(f, &kNoPlace) + second_offset(f) - c0.a, u), end,
                                  std::max(end, len - end));
            if (std::fabs(d2 - dm) < apart) {
                const float side = d2 < dm ? -1.0f : 1.0f;
                d2 = dm + side * apart;
                if (d2 < end || d2 > len - end) d2 = dm - side * apart;
                d2 = std::clamp(d2, end, std::max(end, len - end));
            }
            // the mirror's plane: through the handle's line, square to the weapon's right made square to that line
            const Vec3 r_model = normalized(f.right - u * dot(f.right, u));
            const Vec3 n = frame_dir(f, r_model), c = frame_point(f, c0.a + u * dm);
            auto M = [&](Vec3 v) { return v - n * (2.0f * dot(v, n)); };
            const Vec3 x = M(rotate(m.orientation, Vec3{1, 0, 0})) * -1.0f, y = M(rotate(m.orientation, Vec3{0, 1, 0})),
                       z = M(rotate(m.orientation, Vec3{0, 0, 1}));
            const Vec3 slide = frame_point(f, u * (d2 - dm)) - frame_point(f, Vec3{});
            Pose out{m.position - n * (2.0f * dot(m.position - c, n)) + slide, quat_of_axes(x, y, z)};
            // 0.1.10 (session 38; vr517: the beam saber's other hand 5.8 mm into its handle as drawn, the steel pipe's
            // 0.2: her left hand as drawn is not her right's mirrored, 476 vertices to 442): then turned about its
            // fist's centre and moved by its fitted place (fit_second, the search's candidates by g), as the main hand's
            // place turns and moves it: about the weapon's right, then the handle's line; a left-handed player's
            // mirrored (the turn about the line the other way, the move across the weapon's middle)
            if (g && (g->pitch != 0.0f || g->roll != 0.0f || g->yaw != 0.0f || g->shift.x != 0.0f ||
                      g->shift.y != 0.0f || g->shift.z != 0.0f)) {
                GripPlace gm = *g;
                if (f.mirror) gm.roll = -gm.roll;
                // (session 54: across her palm as mirrored here, the hand's own palm in the weapon's model)
                const float mx2 = h == kLeft ? -1.0f : 1.0f;
                const Vec3 palm_m = model_dir(f, rotate(out.orientation, Vec3{-mx2, 0, 0}));
                const Quat R = place_turn(f, u, &gm, &palm_m);
                auto turn = [&](Vec3 v) { return normalized(frame_dir(f, rotate(R, model_dir(f, v)))); };
                const Vec3 x2 = turn(rotate(out.orientation, Vec3{1, 0, 0})),
                           y2 = turn(rotate(out.orientation, Vec3{0, 1, 0})),
                           z2 = turn(rotate(out.orientation, Vec3{0, 0, 1}));
                out.orientation = quat_of_axes(x2, y2, z2);
                out.position = out.position + (frame_point(f, mirrored_dir(f, g->shift)) - frame_point(f, Vec3{}));
            }
            return out;
        }
    }
    // (session 65: the handgun's other hand on its own anchor, round her main hand; the player's two-hand grip spot
    // moves it as it moves the grip's point, second_offset)
    Pose sa;
    if (second_anchor_pose(f, sa)) {
        sa.position = sa.position + (frame_point(f, second_offset(f)) - frame_point(f, Vec3{}));
        return sa;
    }
    const Quat R = place_turn(f, hd.second_rod, g, &hd.second_palm);  // (session 54: across the hold's palm too)
    Vec3 at = second_natural(f, g) + second_offset(f);
    const float pump = reload_pump_back();
    if (pump > 0) at = at - f.fwd * (pump * kUnitsPerMetre);
    Pose out = hand_round(h, frame_point(f, at), frame_dir(f, mirrored_dir(f, rotate(R, hd.second_rod))),
                          frame_dir(f, mirrored_dir(f, rotate(R, hd.second_palm))));
    // (session 58: the handgun's other hand turned with her fist to its anchor; second_natural took its point there)
    out.orientation = anchor_second_turn(f) * out.orientation;
    return out;
}

// The weapon's frame from the main hand (and the other hand on its second grip, `two_hands`): the hold's axes on the
// controller's (the aim pose for guns, the grip pose along the fist for the rest), the player's adjustments, two hands
// turning a long weapon so its second grip lies towards the other controller, and the recoil's kick.
bool build_frame(WeaponFrame& f, bool two_hands) {
    f = WeaponFrame{};
    const int w = game.weapon, mh = main_hand(), oh = off_hand();
    const Hold* hd = hold_of(w);
    if (!hd || !in_hand || w < 0 || view_mode != ViewMode::kFirstPerson || !hands[mh].valid) return false;
    const int p = profile_of(w);
    f.hold = hd;
    f.shape = &kShapes[p];
    f.profile = p;
    f.fwd = normalized(hd->fwd);
    f.up = normalized(hd->up - f.fwd * dot(hd->up, f.fwd));
    f.right = cross(f.fwd, f.up);
    f.mirror = opt.left_handed;
    const Calib& c = calib[p];
    f.scale = c.scale / kUnitsPerMetre;
    const HandState& m = hands[mh];
    f.palm = hd->palm;
    Quat q0 = hd->fist ? m.grip.orientation : m.aim.orientation;
    // The game's own grip read: the controller's grip point is its fist's centre on the weapon; a melee weapon (and the
    // stun gun) is turned in her hand as the game holds it (her hand bone at the controller, hand_at's way).
    // 0.1.8: the main hand's fitted place (main_fit): the controller's grip point is its fist's centre there, so the
    // weapon moves against the hand by the place's shift. Its turn turns the hand on the weapon about that centre
    // (main_hand_pose), never the weapon against the controller (session 31: the fits turn a gun's main hand up to 32
    // degrees about its grip, which turning the gun instead would have swung its barrel, and so every shot, off where the
    // controller points): each weapon keeps 0.1.7's way on the controller, its aim and the melee weapons' feel.
    const GripPlace* g = main_fit(p, mh);
    if (g) f.palm = f.palm + g->shift;
    // (a left-handed player: main_native, the right hand's grip mirrored across the weapon's middle: its fist's centre
    // mirrored; a fist hold's weapon axes in the right grip's own space as the right hand holds it, mirrored into the
    // left grip's, x the other way and the weapon's right the other way again, then turned with the left controller)
    if (const NativeGrip* ng = f.mirror ? main_native(p) : native_of(p, mh)) {
        f.palm = mirrored_point(f, ng->palm + (g ? g->shift : Vec3{}));
        Vec3 axes[3], origin;
        const Pose at = f.mirror ? Pose{} : Pose{body_shown[mh].position, m.grip.orientation};
        if (hd->fist && ik_hand_bone_for_pose(f.mirror ? kRight : mh, at, axes, origin)) {
            Vec3 col[3];
            const Vec3 model_axes[3] = {f.right, f.up, f.fwd * -1.0f};
            for (int k = 0; k < 3; k++) {
                col[k] = {};
                for (int i = 0; i < 3; i++) col[k] = col[k] + axes[i] * dot(model_axes[k], ng->ax[i]);
                if (f.mirror) {
                    col[k].x = -col[k].x;
                    if (k == 0) col[k] = col[k] * -1.0f;
                    col[k] = rotate(m.grip.orientation, col[k]);
                }
            }
            col[0] = normalized(col[0]);
            col[1] = normalized(col[1] - col[0] * dot(col[1], col[0]));
            col[2] = cross(col[0], col[1]);
            q0 = quat_of_axes(col[0], col[1], col[2]);
        }
    }
    // (session 57: a gun's main hand on its anatomical anchor: the controller's grip point is her fist's centre there)
    if (const GripAnchor* a = anchor_of(p)) f.palm = mirrored_point(f, anchor_centre(f, *a));
    const Quat q = q0 * quat_axis(Vec3{1, 0, 0}, rad(c.turn_deg[0])) * quat_axis(Vec3{0, 1, 0}, rad(c.turn_deg[1])) *
                   quat_axis(Vec3{0, 0, -1}, rad(c.turn_deg[2]));
    f.turn = q;
    f.base = body_shown[mh].position + rotate(q, Vec3{c.move_cm[0], c.move_cm[1], -c.move_cm[2]} * 0.01f);
    const WeaponInfo* info = info_of(w);
    if (two_hands && hd->second && info && info->aims_two_handed && hands[oh].valid) {
        const Vec3 spot = frame_point(f, second_point(f));
        const Vec3 along = spot - f.base, line = body_shown[oh].position - body_shown[mh].position;
        // 0.1.12 (the brief's section 6, "no unstable orientation when controllers move close together"; the pipeline
        // audit's D5): the turn toward the other hand was dropped at once under 8 cm between the hands (or 3 cm along
        // the weapon), so the gun snapped as the hands crossed that line (arms crossed, a hand brought onto the other).
        // Now it eases out from 8 cm down to 6 (3 down to 2): unchanged above them.
        auto ease01 = [](float x) {
            x = std::clamp(x, 0.0f, 1.0f);
            return x * x * (3.0f - 2.0f * x);
        };
        const float near_w = ease01((length(along) - 0.02f) / 0.01f) * ease01((length(line) - 0.06f) / 0.02f);
        if (near_w > 0.0f)
            f.turn = q_mix(Quat{}, quat_arc(normalized(along), normalized(line)), two_w * near_w) * f.turn;
    }
    f.aim_turn = f.turn;
    if (kick > 0) f.turn = quat_axis(rotate(f.turn, Vec3{1, 0, 0}), rad(kick)) * f.turn;
    f.placed = true;
    return true;
}


// A tracking point in the weapon's model (the held bone's units).
Vec3 model_of(const WeaponFrame& f, Vec3 t) {
    const Vec3 l = rotate(conjugate(f.turn), t - f.base) * (1.0f / f.scale);
    return f.palm + f.right * l.x + f.up * l.y - f.fwd * l.z;
}

// The second grip's place for the other hand (tracking), the shotgun's pump drawn back with it.
Vec3 second_spot(const WeaponFrame& f) {
    Vec3 at = second_point(f);
    const float pump = reload_pump_back();
    if (pump > 0) at = at - f.fwd * (pump * kUnitsPerMetre);
    return frame_point(f, at);
}

// Closest distance between segments p1-q1 and p2-q2.
float seg_seg(Vec3 p1, Vec3 q1, Vec3 p2, Vec3 q2) {
    const Vec3 d1 = q1 - p1, d2 = q2 - p2, r = p1 - p2;
    const float a = dot(d1, d1), e = dot(d2, d2), f = dot(d2, r);
    float s = 0, t = 0;
    if (a <= 1e-9f && e <= 1e-9f) return length(r);
    if (a <= 1e-9f) t = std::clamp(f / e, 0.0f, 1.0f);
    else {
        const float c = dot(d1, r);
        if (e <= 1e-9f) s = std::clamp(-c / a, 0.0f, 1.0f);
        else {
            const float b = dot(d1, d2), den = a * e - b * b;
            s = den > 1e-9f ? std::clamp((b * f - c * e) / den, 0.0f, 1.0f) : 0.0f;
            t = (b * s + f) / e;
            if (t < 0) t = 0, s = std::clamp(-c / a, 0.0f, 1.0f);
            else if (t > 1) t = 1, s = std::clamp((b - c) / a, 0.0f, 1.0f);
        }
    }
    return length((p1 + d1 * s) - (p2 + d2 * t));
}

// The weapon's capsules (model units): its measured shape, else a rod from the palm to the tip.
int shape_caps(const WeaponFrame& f, Cap* out) {
    int n = 0;
    if (f.shape && f.shape->n > 0)
        for (int i = 0; i < f.shape->n; i++) out[n++] = f.shape->c[i];
    else out[n++] = {f.hold->palm - f.hold->rod * 10.0f, f.hold->tip, 9.0f};
    return n;
}

// ---------------------------------------------------------------- the other hand wrapped where it takes hold (0.1.8)
//
// Owner message 146 ("even when trying the mode where you can grip anywhere on the gun, it doesnt really look good since
// it isnt exactly wrapping the hand on the gun naturally. theres games in vr that have different gun grab points that
// keep it natural and dynamic ... the grip gun anywhere mode should be a seperate toggle"): 0.1.7's Adjust only moved
// the second hand's natural pose (its fist turned as on the natural grip) to the spot. Now a hand taking hold away from
// the natural grip (Hold weapons anywhere, or a Two-hand grip spot moved there) takes the part of the weapon there as
// Auto Hand's grab solver does: the nearest part thick enough to hold (a capsule of the weapon's shape, 1 cm round or
// more, not the main hand's grip), its fist along that part (the way nearest the hand's own), on the side the hand is,
// her palm laid on it (moved in until her palm's skin meets it, never a knuckle or the palm in it), and her fingers
// closing round it until they meet it (sh3vr_body.cpp, as on every grip).
struct SurfaceHold {
    bool on = false;
    int profile = -1;
    Vec3 at, rod, palm;  // model: her fist's centre, its rod (little finger to thumb), the way her palm faces
    float key[4]{};      // the spot it was made for (the moved spot's: its cm, left-handed)
};
SurfaceHold anywhere_hold;  // taken by Hold weapons anywhere, for the hold
SurfaceHold moved_hold;     // the Two-hand grip spot's, when moved off the natural grip
struct AnywhereAsk {
    bool on = false;
    Vec3 spot, rod, palm;   // model: the controller's grip point and its rod and palm, when it took hold
} anywhere_ask;

// A tracking direction in the weapon's model (unit).
Vec3 model_dir(const WeaponFrame& f, Vec3 t) {
    const Vec3 l = rotate(conjugate(f.turn), t);
    return normalized(f.right * l.x + f.up * l.y - f.fwd * l.z);
}

// The part of the weapon nearest `spot` (model units) that a hand can take: its capsule, the point on its line, how far
// the spot is from its surface (units). -1: none (only the main hand's grip, or none 1 cm round).
int part_near(const WeaponFrame& f, Vec3 spot, Vec3& on_line, float& surface) {
    Cap caps[kCapMax];
    const int nc = shape_caps(f, caps);
    int best = -1;
    surface = 1e9f;
    for (int i = 0; i < nc; i++) {
        const Cap& c = caps[i];
        if (c.r < 5.0f || seg_seg(f.palm, f.palm, c.a, c.b) < 20.0f) continue;  // too thin, or the main hand's grip
        const Vec3 ab = c.b - c.a;
        const float L2 = dot(ab, ab);
        const float t = L2 > 1e-6f ? std::clamp(dot(spot - c.a, ab) / L2, 0.0f, 1.0f) : 0.0f;
        const Vec3 p = c.a + ab * t;
        const float d = length(spot - p) - c.r;
        if (d < surface) surface = d, best = i, on_line = p;
    }
    return best;
}

// Hand h's hold on the part nearest `spot` (within `reach` units of its surface), the fist's rod the way nearest
// `ref_rod` (model, unit), on the spot's side of it (else the side `ref_palm` faces from). Needs this frame's weapon
// placed (wf) and the main hand posed: her palm is laid on the part against both.
bool surface_hold_at(const WeaponFrame& f, int h, Vec3 spot, Vec3 ref_rod, Vec3 ref_palm, float reach, SurfaceHold& out) {
    Vec3 p;
    float surface = 0;
    const int ci = part_near(f, spot, p, surface);
    if (ci < 0 || surface > reach) return false;
    Cap caps[kCapMax];
    shape_caps(f, caps);
    const Cap& c = caps[ci];
    const Vec3 ab = c.b - c.a;
    const float L = length(ab);
    const Vec3 axis = L > 1e-3f ? ab * (1.0f / L) : f.fwd;
    // (her hand kept on the part: its middle at least 3 cm from either end, or the part's middle)
    const float margin = std::min(15.0f, L * 0.5f);
    p = c.a + axis * std::clamp(dot(spot - c.a, axis), margin, std::max(margin, L - margin));
    Vec3 n = spot - p;
    n = n - axis * dot(n, axis);
    if (length(n) < 0.5f) n = ref_palm * -1.0f - axis * dot(ref_palm * -1.0f, axis);
    if (length(n) < 1e-3f) n = cross(axis, f.right);
    n = normalized(n);
    out.rod = dot(axis, ref_rod) < 0 ? axis * -1.0f : axis;
    out.palm = n * -1.0f;
    out.profile = f.profile;
    // Her palm laid on it: from 6 cm out, in 2 mm steps, until her palm's skin is within 3 mm of the weapon (or the
    // step before a knuckle or her palm would go in).
    const float step = 0.002f / f.scale;
    float last_ok = -1e9f, last_clear = 1e9f;
    for (float D = c.r + 0.06f / f.scale; D >= 0.0f; D -= step) {
        const Vec3 at = p + n * D;
        const Pose pose = hand_round(h, frame_point(f, at), frame_dir(f, out.rod), frame_dir(f, out.palm));
        float palm_clear = 0;
        bool inside = false;
        body_palm_touch(h, pose, palm_clear, inside);
        if (inside) break;
        last_ok = D, last_clear = palm_clear;
        if (palm_clear <= 0.003f) break;
    }
    // Session 65 (the owner's 0.1.15 log: two takes behind the handgun's slide laid her hand 6 cm out from the slide,
    // under it beside the trigger guard, once on the main hand's side, its palm stopped by the frame below before it
    // reached the slide; the rig's slide65.txt): a hold whose palm cannot come within 1.5 cm of its part holds the air
    // and is not taken (the hand stays free, as anywhere else nothing fits).
    if (last_ok < -1e8f || last_clear > 0.015f) return false;
    out.at = p + n * last_ok;
    out.on = true;
    return true;
}

// The other hand's hold where it took hold, for the weapon of frame f: taken anywhere, else at its moved Two-hand grip
// spot (resolve_moved_hold); null: the natural grip.
const SurfaceHold* other_surface(const WeaponFrame& f) {
    if (anywhere_hold.on && anywhere_hold.profile == f.profile) return &anywhere_hold;
    if (moved_hold.on && moved_hold.profile == f.profile) return &moved_hold;
    return nullptr;
}
Vec3 second_point(const WeaponFrame& f) {
    if (const SurfaceHold* s = other_surface(f)) return s->at;
    return second_natural(f) + second_offset(f);
}

// 0.1.8: the Two-hand grip spot moved 2 cm or more off the natural grip: the other hand wraps the part there (once a
// spot, a weapon, a hand: kept until any of them changes). Nearer, the natural grip's pose moved there (0.1.7's way).
// The game's own left hand (the steel pipe's, the maul's) keeps 0.1.7's way.
void resolve_moved_hold(const WeaponFrame& f, int h) {
    if (!f.placed || !f.hold->second || f.profile < 0) return;
    const float* cm = calib[f.profile].second_cm;
    const float key[4] = {cm[0], cm[1], cm[2], (f.mirror ? 1.0f : 0.0f) + (her_hands[h].valid ? 2.0f : 0.0f) +
                                                   (shape_ready(f.profile) ? 4.0f : 0.0f)};  // (again on its own shape)
    if (moved_hold.profile == f.profile && std::memcmp(moved_hold.key, key, sizeof key) == 0) return;
    moved_hold = SurfaceHold{};
    moved_hold.profile = f.profile;
    std::memcpy(moved_hold.key, key, sizeof key);
    moved_in_air(f.profile);  // (its NaNs set once)
    moved_air_cm[f.profile][0] = moved_air_cm[f.profile][1] = moved_air_cm[f.profile][2] = std::nanf("");
    if (std::sqrt(cm[0] * cm[0] + cm[1] * cm[1] + cm[2] * cm[2]) < 2.0f || grip_fit_mode() == 0) return;
    if (native_of(f.profile, kLeft) && !f.mirror && main_hand() == kRight && !finger_drawn(f.profile)) return;
    const Hold& hd = *f.hold;
    SurfaceHold s;
    if (surface_hold_at(f, h, second_natural(f) + second_offset_raw(f), mirrored_dir(f, hd.second_rod),
                        mirrored_dir(f, hd.second_palm), 0.08f / f.scale, s)) {
        std::memcpy(s.key, key, sizeof key);
        moved_hold = s;
        rt_log("VR: frame %d: %s's moved two-hand grip spot (%.1f %.1f %.1f cm): the %s hand wraps its part there, its "
               "fist at %.1f %.1f %.1f along %.2f %.2f %.2f, its palm toward %.2f %.2f %.2f (model)", rt_frame,
               weapon_name(game.weapon), cm[0], cm[1], cm[2], h == kLeft ? "left" : "right", s.at.x, s.at.y, s.at.z,
               s.rod.x, s.rod.y, s.rod.z, s.palm.x, s.palm.y, s.palm.z);
    } else {
        // 0.1.15 (owner 260: "it'll just snap to a good grip point on the gun. It shouldn't just grip the air"; was the
        // natural grip's pose moved there, on the air): the natural grip (second_offset leaves this spot out)
        for (int k = 0; k < 3; k++) moved_air_cm[f.profile][k] = cm[k];
        rt_log("VR: frame %d: %s's moved two-hand grip spot (%.1f %.1f %.1f cm): no part of it within 8 cm to wrap; the "
               "hand takes the natural two-hand grip instead", rt_frame, weapon_name(game.weapon), cm[0], cm[1], cm[2]);
    }
}

// 0.1.15 (owner 260): for Two-hand grip spot's Adjust, whether her other hand, where it is, can be laid on a part of the
// weapon of frame f, by Hold weapons anywhere's rules (a part a fist closes round, 3.5 cm round at most, its surface
// within 5 cm, none within 8 cm of the main hand's grip, surface_hold_at with the controller's own turn); tried again only
// once the hand moves a centimetre or half a second has passed.
bool adjust_fits(const WeaponFrame& f, int oh) {
    static Vec3 tried_spot{};
    static int tried_profile = -1, tried_frame = -1000;
    static bool tried_fits = false;
    const Vec3 spot = model_of(f, body_shown[oh].position);
    if (tried_profile == f.profile && length(spot - tried_spot) * f.scale <= 0.01f && rt_frame - tried_frame <= 36 &&
        rt_frame >= tried_frame)
        return tried_fits;
    tried_spot = spot, tried_profile = f.profile, tried_frame = rt_frame, tried_fits = false;
    Vec3 on_line;
    float surface = 0;
    const int part = part_near(f, spot, on_line, surface);
    if (part < 0 || length(on_line - f.palm) * f.scale < 0.08f || surface * f.scale >= 0.05f) return false;
    Cap caps[kCapMax];
    shape_caps(f, caps);
    if (caps[part].r * f.scale > 0.035f) return false;
    const float px = oh == kLeft ? 1.0f : -1.0f;
    SurfaceHold s;
    tried_fits = surface_hold_at(f, oh, spot, model_dir(f, rotate(hands[oh].grip.orientation, Vec3{0, 0, -1})),
                                 model_dir(f, rotate(hands[oh].grip.orientation, Vec3{px, 0, 0})), 0.07f / f.scale, s);
    return tried_fits;
}

// The other hand on the weapon's second grip, or reaching for it (LIST 26). Weapons with a measured hold: the second
// grip's own place on the weapon (taken within 12 cm; a long weapon held while the hands keep about their distance on
// it, a short one while the hand stays within 30 cm). Else the foregrip along the weapon's line as before.
void update_two_hand() {
    const int mh = main_hand(), oh = off_hand();
    HandState& o = hands[oh];
    const float g = oh == kLeft ? fi.controls.left_grip : fi.controls.right_grip;
    const WeaponInfo* w = info_of(game.weapon);
    // The rig's record (session 13): where each weapon's second grip lies from the main controller, half a second
    // after it is drawn (the native grips read by then), so a check can put the other hand there.
    {
        static int seen_w = -1;
        static double seen_t = 0;
        static bool told = false;
        if (game.weapon != seen_w) seen_w = game.weapon, seen_t = now, told = false;
        if (!told && now - seen_t > 0.5 && wf_one_hand.placed && wf_one_hand.hold->second && hands[mh].valid) {
            told = true;
            const Vec3 d = second_spot(wf_one_hand) - body_shown[mh].position;
            rt_log("VR: frame %d: %s's second grip %.3f %.3f %.3f m from the %s controller (tracking: right, up, back; "
                   "%.1f cm)", rt_frame, weapon_name(game.weapon), d.x, d.y, d.z, mh == kRight ? "right" : "left",
                   length(d) * 100.0f);
        }
    }
    // 0.1.7 (owner messages 124, 130: "make two hand grip calibration PER GUN/weapon"): "Two-hand grip spot" on "Reset
    // the weapon in your hand": that weapon's own spot again (with none in the hand, nothing changes); on "Reset every
    // weapon": every weapon's. Either way the row goes back to "As saved", with a buzz and the use sound when done.
    if (opt.grip_spot == 2 || opt.grip_spot == 3) {
        const int p = in_hand && game.weapon > 0 ? profile_of(game.weapon) : -1;
        int reset = 0;
        if (opt.grip_spot == 3) {
            for (Calib& c : calib) c.second_cm[0] = c.second_cm[1] = c.second_cm[2] = 0.0f;
            reset = kProfiles;
        } else if (p >= 0) {
            calib[p].second_cm[0] = calib[p].second_cm[1] = calib[p].second_cm[2] = 0.0f;
            reset = 1;
        }
        if (reset) write_default_calibration();
        const bool all = opt.grip_spot == 3;
        opt.grip_spot = 0;
        const bool saved = save_options();
        if (reset && hands[mh].valid) {
            buzz(mh, 0.4f, 0.05f);
            hand_sound(kSoundUse, world_point(hands[mh].grip.position), 0);
        }
        rt_log("VR: frame %d: %s (sh3quest_weapons.ini %s%s)", rt_frame,
               all ? "every weapon's two-hand grip is back at its natural spot"
                   : reset ? "the weapon in the hand has its two-hand grip back at its natural spot"
                           : "no weapon in the hand: no two-hand grip reset",
               reset ? "written" : "unchanged", saved ? "" : "; sh3vr.ini could not be saved");
        if (!all && reset) rt_log("VR: the reset weapon: %s", weapon_name(game.weapon));
    }
    // A magazine or shell in the off hand, or the slide in it (LIST 46): not on the foregrip.
    if (!opt.two_hand || !w || !in_hand || !o.valid || !hands[mh].valid || view_mode != ViewMode::kFirstPerson ||
        g < 0.5f || reload_owns_hand(oh) || (wf_one_hand.placed && !wf_one_hand.hold->second)) {
        if (o.on_foregrip) {
            buzz(oh, 0.15f, 0.02f);
            // session 13 (vr190: the submachine gun's left hand open beside it at the picture): why the hold ended
            rt_log("VR: frame %d: the %s hand let go of %s's second grip (grip %.2f, in the hand %d, reload %d, valid "
                   "%d %d, view %d)", rt_frame, oh == kLeft ? "left" : "right", weapon_name(game.weapon), g, in_hand ? 1 : 0,
                   reload_owns_hand(oh) ? 1 : 0, o.valid ? 1 : 0, hands[mh].valid ? 1 : 0, (int)view_mode);
        }
        o.on_foregrip = false;
        return;
    }
    bool on;
    float away = 0, limit = 0;
    // 0.1.7 (owner message 124): "Two-hand grip spot" on "Adjust": the other hand takes hold anywhere along the weapon
    // (within 10 cm of its line from the main hand to its far end), and where it took hold is that weapon's two-hand
    // grip from then on (sh3quest_weapons.ini).
    const bool adjusting = opt.grip_spot == 1 && wf_one_hand.placed && !o.on_foregrip;
    if (adjusting) {
        // The weapon's whole length: from its tip back past the main hand, or past its natural second grip where that
        // lies behind the main hand (the pipe, the katana, the maul: down the handle below it; vr302 never took hold
        // there), 10 cm more.
        const Vec3 tip = frame_point(wf_one_hand, wf_one_hand.hold->tip);
        const Vec3 nat = frame_point(wf_one_hand, second_natural(wf_one_hand));
        Vec3 back = wf_one_hand.base;
        if (length(nat - tip) > length(back - tip)) back = nat;
        back = back + normalized(back - tip) * 0.10f;
        away = seg_seg(body_shown[oh].position, body_shown[oh].position, back, tip), limit = 0.10f;
        // 0.1.15 (owner 260: "It should only really grip when it is on the gun ... It shouldn't just grip the air"):
        // near its line but farther than 12 cm from its two-hand grip, taken only where her hand can be laid on a part
        // of it (as Hold weapons anywhere takes one), else nothing is taken
        if (away < limit && length(body_shown[oh].position - frame_point(wf_one_hand, second_natural(wf_one_hand))) >= 0.12f &&
            !adjust_fits(wf_one_hand, oh))
            away = 1.0f, limit = 0.0f;
    } else if (wf_one_hand.placed && opt.grip_anywhere && !o.on_foregrip) {
        // 0.1.8 (owner message 146): Hold weapons anywhere. Within 6 cm of the natural grip (its fitted place): that grip;
        // else the part of the weapon nearest the hand, within 5 cm of its surface, wrapped where the hand is
        // (surface_hold_at, done in place_weapon this frame with the hand's own turn as it took hold).
        // 0.1.13 (the owner: "make it so take hold where you want it is the new default ... try to make it more natural
        // and accurate for each gun ... regress nothing"; on by default now): within 12 cm of the two-hand grip, as with
        // it off, that grip (build 419's vr1764: 9 cm ahead or 8 cm behind it, the handgun, submachine gun, stun gun,
        // katana and beam saber took nothing, and the flamethrower's hand lay open by its grip or on her main hand); a
        // part next to her main hand's grip (within 8 cm of it) is never taken, so her hand is not laid on her own.
        const WeaponFrame& f = wf_one_hand;
        const Vec3 nat = frame_point(f, second_natural(f) + second_offset(f));
        Vec3 on_line;
        float surface = 0;
        const Vec3 spot = model_of(f, body_shown[oh].position);
        int part = part_near(f, spot, on_line, surface);
        if (part >= 0 && length(on_line - f.palm) * f.scale < 0.08f) part = -1;
        // Session 62 (build 420's vr1767: the flamethrower's hand 14 cm behind its grip laid flat under its box of a
        // body, its fingers straight): only a part a fist closes round, 3.5 cm round at most (a barrel, a pump, a shaft)
        if (part >= 0) {
            Cap caps[kCapMax];
            shape_caps(f, caps);
            if (caps[part].r * f.scale > 0.035f) part = -1;
        }
        anywhere_hold.on = false;
        const float px = oh == kLeft ? 1.0f : -1.0f;
        const Vec3 ask_rod = model_dir(f, rotate(o.grip.orientation, Vec3{0, 0, -1}));
        const Vec3 ask_palm = model_dir(f, rotate(o.grip.orientation, Vec3{px, 0, 0}));
        // Session 62 (vr1767: the submachine gun's hand 16 cm ahead of its grip took hold "where it is", her hand closed
        // on the air before the muzzle): a hold is taken only where her hand can be laid on the part (surface_hold_at
        // tried here first; again only once the hand moves a centimetre or half a second has passed)
        bool fits = false;
        const float nat_m = length(body_shown[oh].position - nat);
        if (nat_m >= 0.12f && part >= 0 && surface * f.scale < 0.05f) {
            static Vec3 tried_spot{};
            static int tried_profile = -1, tried_frame = -1000;
            static bool tried_fits = false;
            if (tried_profile != f.profile || length(spot - tried_spot) * f.scale > 0.01f || rt_frame - tried_frame > 36 ||
                rt_frame < tried_frame) {
                SurfaceHold s;
                tried_fits = surface_hold_at(f, oh, spot, ask_rod, ask_palm, 0.07f / f.scale, s);
                tried_spot = spot, tried_profile = f.profile, tried_frame = rt_frame;
            }
            fits = tried_fits;
        }
        if (nat_m < 0.12f) away = nat_m, limit = 0.12f;
        else if (fits) {
            away = 0, limit = 1.0f;
            anywhere_ask.on = true;
            anywhere_ask.spot = spot;
            anywhere_ask.rod = ask_rod;
            anywhere_ask.palm = ask_palm;
        } else away = 1.0f, limit = 0.0f;
    } else if (wf_one_hand.placed) {
        const Vec3 spot = second_spot(wf_one_hand);
        if (o.on_foregrip && w->aims_two_handed) {
            const float L = length(spot - wf_one_hand.base);
            const float d = length(body_shown[oh].position - body_shown[mh].position);
            away = std::fabs(d - L), limit = 0.25f;
        } else away = length(body_shown[oh].position - spot), limit = o.on_foregrip ? 0.30f : 0.12f;
    } else {
        const Vec3 axis = weapon_axis(game.weapon, mh);
        const Vec3 spot = hands[mh].grip.position + axis * (w->foregrip > 0 ? w->foregrip : -0.03f);
        limit = o.on_foregrip ? 0.30f : (w->foregrip > 0 ? 0.14f : 0.10f);  // let go only well away
        away = length(o.grip.position - spot);
    }
    on = away < limit;
    // Session 57 (build 388's vr1295 frame 8478 and build 389's vr1301 frame 8481: the submachine gun drawn while the
    // other hand held the shotgun's pump, and its second grip taken in the gun's first frame or two in her main hand,
    // her main hand's fingers still closing round its grip from the shotgun's: her other hand on the new grip read 15.3
    // mm into the gun and her main hand there, her palm drawn 8.3 mm in; the same grip taken later read 0.5 mm off): a
    // weapon's second grip is taken only once that weapon has been in her main hand 8 frames (placed_frames, as the
    // weapon's other first-frame waits), a tenth of a second at most.
    if (on && !o.on_foregrip && (placed_weapon != game.weapon || placed_frames < 8)) {
        on = false;
        static int told = 0;
        if (told < 20) {
            told++;
            rt_log("VR: frame %d: %s's second grip not taken in its first 8 frames in her main hand (%d)", rt_frame,
                   weapon_name(game.weapon), placed_weapon == game.weapon ? placed_frames : -1);
        }
    }
    if (on && !o.on_foregrip) {
        buzz(oh, 0.3f, 0.03f);
        hand_sound(kSoundGrabWeapon, world_point(o.grip.position), game.weapon);
        rt_log("VR: frame %d: the %s hand took %s's second grip (%.2f m from it)", rt_frame,
               oh == kLeft ? "left" : "right", weapon_name(game.weapon), away);
        if (adjusting) {
            const WeaponFrame& f = wf_one_hand;
            const Vec3 d = model_of(f, body_shown[oh].position) - second_natural(f);
            const float u = 0.01f * kUnitsPerMetre;
            const float cm[3] = {dot(d, f.right) / u * (f.mirror ? -1.0f : 1.0f), dot(d, f.up) / u, dot(d, f.fwd) / u};
            Calib& c = calib[f.profile];
            // 0.1.15 (owner 260: "it'll just snap to a good grip point on the gun"): where no part of the weapon lies
            // under her hand, its natural two-hand grip, not the air there
            const bool on_part = adjust_fits(f, oh);
            for (int k = 0; k < 3; k++)
                c.second_cm[k] = on_part ? std::clamp(cm[k], -kSecondMostCm[k], kSecondMostCm[k]) : 0.0f;
            write_default_calibration();
            buzz(oh, 0.5f, 0.06f);
            hand_sound(kSoundUse, world_point(o.grip.position), 0);
            // 0.1.15 (owner 261: "I don't want it to be on some adjust shit where it's saving positions and adjusting
            // ... not any other extra toggle is on unnecessarily"): Adjust is done once it has set the spot; the row
            // goes back to As saved
            opt.grip_spot = 0;
            const bool saved = save_options();
            rt_log("VR: frame %d: %s's two-hand grip set where the %s hand took hold: %.1f cm right, %.1f up, %.1f "
                   "forward of its natural spot (%s; saved in sh3quest_weapons.ini); Two-hand grip spot back to As "
                   "saved%s", rt_frame, weapon_name(game.weapon), oh == kLeft ? "left" : "right", c.second_cm[0],
                   c.second_cm[1], c.second_cm[2], on_part ? "on a part of it" : "no part there: its natural grip",
                   saved ? "" : " (sh3vr.ini could not be saved)");
        }
    } else if (!on && o.on_foregrip)
        rt_log("VR: frame %d: the %s hand left %s's second grip: %.2f m out (over %.2f)", rt_frame,
               oh == kLeft ? "left" : "right", weapon_name(game.weapon), away, limit);
    o.on_foregrip = on;
}

// ---------------------------------------------------------------- the grips' fit (0.1.8: SH3_GRIP_FIT=1, the PC rig)
//
// Each weapon drawn: its main hand's place searched once the game's own place is read, then, with the other hand held on
// the second grip (and the main hand's fingers closed round its grip at its new place), the other hand's. Each place
// tried: her hand posed there (main_hand_pose, second_hand_pose) and scored by body_grip_fit. Three rounds a hand:
// turned and moved together (session 31: turned 8 degrees at a time, up to 32 each way about the grip's own line and 16
// about the weapon's right, and moved 5 units at a time, 25 each way along the weapon and up, 12.5 to its sides in
// 2.5s: session 30's vr380 showed her straight index running 27 degrees across a pistol grip, so with turns only round a
// place first found unturned, the guns' main hands found none), then round the best turned 4 degrees at a time (8 each
// way) and moved 2.5 units at a time (5 each way), again round the new best while it lies on that round's edge (up to 3
// times more), then moved 0.5 units at a time round that. The best is taken at once and logged as its table's line
// (fit_main, fit_second).
struct FitRun {
    int weapon = -1, stage = 0, round = 0, next = 0, wait = 0, tried = 0, climbs = 0;
    GripPlace from, best, ref;  // ref: the round's middle (the best when it began; vr371: not the best as it moves)
    float best_score = -1, start_score = -1;
    GripFit best_fit, start_fit;
    int why[10]{};  // (8, session 38: the other hand's wrist bent too far; 9, her forearm in the weapon)
    int in_by[5]{}, curl_by[5]{};  // why 3 and why 4, by finger (thumb, index, middle, ring, little)
    int curl_sub[4]{}, trig_sub[6]{}, off_sub[3]{};  // 0.1.10: why 4, 6 and 7 by GripFit::sub
    int thumb_out = 0;  // session 53 (SH3_FIT_THUMB): why 3 sub 5, the thumb not round the grip
    // 0.1.10 (owner 172, session 38): a main hand not round a handle (the guns') searched at every turn about the grip's
    // line (kWideRolls of 8 degrees, the whole circle) and wide_pitches() about the weapon's right, each turn's places
    // round the place where her palm as drawn just meets the weapon at that turn (fit_palm_meet)
    bool wide = false;
    Vec3 meet[45 * 11]{};       // each turn's meeting place's shift
    int meet_steps[45 * 11]{};  // units moved to it (+ out of the weapon, - in), 99 none found
    float turn_best[45 * 11]{};
    int roll_why[45][10]{};  // each turn about the grip's line: its places turned away, by why
} fit_run;
constexpr int kWideRolls = 45, kWidePitchesMost = 11;
// The wide search's turns about the weapon's right, 8 degrees apart round its place's: 5 (16 degrees each way); the
// rig's SH3_FIT_PITCHES asks up to 11 (40 each way; session 38, vr521: the handgun's hand, at the foot of its grip, could
// not move up it, the skin between her knuckles in the frame 2 mm up and her middle finger in the trigger guard 6 mm up,
// so it turns to rise there: its web up onto the back strap, its knuckles kept at the guard)
int wide_pitches() {
    static const int n = [] {
        const char* v = std::getenv("SH3_FIT_PITCHES");
        return std::clamp(v && *v ? std::atoi(v) : 5, 1, kWidePitchesMost) | 1;
    }();
    return n;
}
// Session 54 (the rig, SH3_FIT_YAWS=N, odd, up to 9): the other hand's turns across its palm (GripPlace::yaw) in a
// search round its place: round 0 N of them 10 degrees apart, round 1 3 of them 5 apart (1: none, as before)
int fit_yaws(const FitRun& r, int round) {
    static const int n = [] {
        const char* v = std::getenv("SH3_FIT_YAWS");
        return std::clamp(v && *v ? std::atoi(v) : 1, 1, 9) | 1;
    }();
    if (r.stage != 1 || r.wide || n <= 1) return 1;
    return round == 0 ? n : round == 1 ? 3 : 1;
}
int fit_round_size(const FitRun& r) {
    return r.round == 0 ? (r.wide ? kWideRolls * wide_pitches() : 9 * 5 * fit_yaws(r, 0)) * 11 * 11 * 11
           : r.round == 1 ? 25 * fit_yaws(r, 1) * 125
                          : 9 * 9 * 9;
}
// Turn t of a wide search (session 38): about the grip's line from -176 to +176 degrees round ref's, 8 at a time, and
// about the weapon's right from -16 to +16 round ref's (wide_pitches); the turn about the line kept within -180 to 180.
GripPlace fit_wide_turn(const GripPlace& ref, int t) {
    GripPlace g = ref;
    float roll = ref.roll + (float)(t % kWideRolls - kWideRolls / 2) * 8.0f;
    while (roll >= 180.0f) roll -= 360.0f;
    while (roll < -180.0f) roll += 360.0f;
    g.roll = roll;
    g.pitch = ref.pitch + (float)(t / kWideRolls - wide_pitches() / 2) * 8.0f;
    return g;
}
// Session 37 (vr507's slices, vr514): at 0.1.8's places a gun's grip ran through the middle of her palm as drawn. Hand h
// (stage 0 the main hand, 1 the other) at place `from` moved the way her palm's back faces, 1 unit at a time (up to 60),
// out of the weapon until her palm as drawn is clear of it (0.5 mm), or, already clear by more than 2 mm, in toward it
// until it is within 2 mm (never into it): the place where her palm meets the weapon at from's turn. `steps`: units moved
// (+ out, - in), 99 when none was found (the place kept); `first`, `least`: her palm's nearest before and after (m).
void fit_pose_at(int stage, const GripPlace& g, Pose& pose) {
    if (stage == 0) main_hand_pose(wf, main_hand(), &g, pose);
    else pose = second_hand_pose(wf, off_hand(), &g);
}
GripPlace fit_palm_meet(int stage, int h, const GripPlace& from, int* steps, float* first_out, float* least_out) {
    Pose pose;
    Vec3 back_t;
    fit_pose_at(stage, from, pose);
    const float first = body_palm_skin_clear(h, pose, &back_t);
    const Vec3 hand0 = model_of(wf, pose.position);
    Vec3 back = normalized(model_dir(wf, back_t));
    // (the way the hand itself moves in the weapon's model for a shift along `back`: a shift moves the weapon against a
    // main hand held at the controller)
    GripPlace t = from;
    t.shift = from.shift + back;
    fit_pose_at(stage, t, pose);
    if (dot(model_of(wf, pose.position) - hand0, back) < 0) back = back * -1.0f;
    float least = first;
    int s = 0;
    bool found = first >= 0.0005f && first <= 0.002f;
    if (first < 0.0005f) {
        for (; least < 0.0005f && s < 60; s++) {
            t.shift = from.shift + back * (float)(s + 1);
            fit_pose_at(stage, t, pose);
            least = body_palm_skin_clear(h, pose);
        }
        found = least >= 0.0005f;
    } else if (first > 0.002f) {
        float prev = first;
        for (int k = 1; k <= 60; k++) {
            t.shift = from.shift - back * (float)k;
            fit_pose_at(stage, t, pose);
            const float c = body_palm_skin_clear(h, pose);
            if (c <= 0.002f) {
                if (c >= 0.0005f) s = -k, least = c;
                else s = -(k - 1), least = prev;  // (one unit too far: the step before, still clear)
                found = true;
                break;
            }
            prev = c;
        }
    }
    if (steps) *steps = found ? s : 99;
    if (first_out) *first_out = first;
    if (least_out) *least_out = found ? least : first;
    GripPlace out = from;
    if (found) out.shift = from.shift + back * (float)s;
    return out;
}
GripPlace fit_candidate(const WeaponFrame& f, const FitRun& r, int i) {
    const GripPlace ref = r.ref;
    GripPlace g = ref;
    auto move = [&](float x, float y, float z) { g.shift = ref.shift + f.fwd * x + f.up * y + f.right * z; };
    if (r.round == 0 && r.wide) {
        // (session 38: every turn about the grip's line, round the place where her palm meets the weapon at that turn)
        const int t = i / 1331, j = i % 1331;
        g = fit_wide_turn(ref, t);
        const Vec3 at = r.meet[t];
        g.shift = at + f.fwd * ((j / 121 - 5) * 5.0f) + f.up * ((j / 11 % 11 - 5) * 5.0f) + f.right * ((j % 11 - 5) * 2.5f);
    } else if (r.round == 0) {
        const int t = i / 1331 % 45, j = i % 1331, yi = i / (1331 * 45);  // (session 54: yi, the turn across the palm)
        g.roll = ref.roll + (t % 9 - 4) * 8.0f;
        g.pitch = ref.pitch + (t / 9 - 2) * 8.0f;
        g.yaw = ref.yaw + (float)(yi - fit_yaws(r, 0) / 2) * 10.0f;
        move((j / 121 - 5) * 5.0f, (j / 11 % 11 - 5) * 5.0f, (j % 11 - 5) * 2.5f);
    } else if (r.round == 1) {
        const int t = i / 125 % 25, j = i % 125, yi = i / (125 * 25);
        g.pitch = ref.pitch + (t / 5 - 2) * 4.0f;
        g.roll = ref.roll + (t % 5 - 2) * 4.0f;
        g.yaw = ref.yaw + (float)(yi - fit_yaws(r, 1) / 2) * 5.0f;
        move((j / 25 - 2) * 2.5f, (j / 5 % 5 - 2) * 2.5f, (j % 5 - 2) * 2.5f);
    } else move((i / 81 - 4) * 0.5f, (i / 9 % 9 - 4) * 0.5f, (i % 9 - 4) * 0.5f);
    // 0.1.8 (owner 147: "every second hand wrapped properly"; vr388's pictures): the second hands and the melee
    // weapons' main hands kept on their grip's line. The search scores the fingers' and the palm's touch, and a fist
    // moved off the line with the grip at its finger tips scored about as well as one round it: the katana's other hand
    // 5.8 cm across its handle (its index straight along it), the submachine gun's up its receiver's side (its thumb
    // standing over the top, vr388 g2-smg). Each place keeps its fist's centre within 1.2 cm (0.1.10: 2.4, below) of
    // the grip's line through its first place (the hold's own, on that line), moving freely along it. The hands that cup
    // a gun's body from below, palm up (the shotgun's pump, the submachine gun's and the flamethrower's front: their
    // holds' second palm up), may rise 2 cm to it (0.1.7's palms lay up to 1.2 cm under it) and sink 0.8 cm (0.1.10:
    // 2.5, below), and turn 12 degrees about the line, so the palm stays under the gun. The guns' main hands stay free:
    // their place is the game's own hand's, moved for the trigger finger.
    // vr395: the stun gun's fist (its body a 6 cm box, the fist round it with its centre off the box's line) found no
    // place within 1.2 cm of that line: its main hand is left free, as vr388's was. The guns' other hands slid along
    // their grips' lines freely and the submachine gun's left its front block 4.7 cm back, beside the trigger guard, its
    // fingers standing up the receiver's side with nothing to close round: a gun's other hand moves at most 2 cm along
    // its grip from the hold's place (the pump, the front block, the grip's front).
    if (f.hold && (r.stage == 1 || (f.hold->fist && f.profile != 3)) && !(r.stage == 1 && r.wide)) {
        const Hold& h = *f.hold;
        const Vec3 rod_m = r.stage == 1 ? h.second_rod : h.rod;
        // (the rod in the weapon's frame as placed, from its parts along the hold's barrel or blade and its top; its
        // part across them is 0.11 at most, on the beam saber, and left out)
        Vec3 rod = f.fwd * dot(rod_m, h.fwd) + f.up * dot(rod_m, h.up);
        const float rl = length(rod);
        if (rl > 1e-4f) {
            rod = rod * (1.0f / rl);
            const GripPlace& o = r.from;
            const Vec3 d = g.shift - o.shift;
            const float run = dot(d, rod);
            const Vec3 along = rod * (r.stage == 1 && !h.fist ? std::clamp(run, -10.0f, 10.0f) : run);
            Vec3 across = d - rod * run;
            const bool cup = r.stage == 1 && dot(h.second_palm, h.up) > 0.9f;
            if (cup) {
                // (0.1.10, vr512: her palm as drawn is 1.8 cm thicker than the hand model's on its face, so a palm
                // under the gun sinks 2.5 cm at most, 12.5 units: the shotgun's pump and the submachine gun's front
                // found no place sinking 0.8)
                const float up = std::clamp(dot(across, f.up), -12.5f, 10.0f);
                const float side = std::clamp(dot(across, f.right), -6.0f, 6.0f);
                across = f.up * up + f.right * side;
                g.roll = std::clamp(g.roll, o.roll - 12.0f, o.roll + 12.0f);
            } else {
                // (0.1.10, vr512: with her palm as drawn 1.8 cm thicker on its face than the hand model's, a handle
                // against it lies further toward her fingers from the model's fist's centre: 2.4 cm off the line at
                // most, 12 units; her drawn palm against the handle, body_grip_fit, keeps the hand round it)
                const float al = length(across);
                if (al > 12.0f) across = across * (12.0f / al);
            }
            g.shift = o.shift + along + across;
        }
    }
    // 0.1.10: a main hand on a weapon held in the fist keeps 0.1.7's place along its handle as played (main_fit), so the
    // search tries only the places played: none along it
    if (r.stage == 0 && f.hold && f.hold->fist && f.profile >= 0 && kShapes[f.profile].n > 0) {
        const Cap& c0 = kShapes[f.profile].c[0];
        const Vec3 u = normalized(c0.b - c0.a);
        g.shift = g.shift - u * dot(g.shift, u);
    }
    return g;
}
const char* mesh_part_name(int part) {
    static const char* const kNames[9] = {"her palm", "the skin blended between bones", "her thumb", "her index finger",
                                          "her middle finger", "her ring finger", "her little finger",
                                          "her main hand as drawn", "not measured"};
    return kNames[part >= 0 && part < 8 ? part : 8];
}
void fit_log(const FitRun& r, const char* which, int h) {
    const GripPlace& b = r.best_score > 0 ? r.best : r.from;
    const GripFit& t = r.best_score > 0 ? r.best_fit : r.start_fit;
    rt_log("VR: grip fit: %s, the %s hand (%s): {{%.1ff, %.1ff, %.1ff}, %.0ff, %.0ff, %.0ff}, score %.2f (its place before: "
           "%.2f, why %d finger %d): palm %.2f, wrap %.2f, curls %.2f %.2f %.2f %.2f %.2f (opened %.2f, pads off %.1f "
           "mm, thumb swung %.1f, in %.1f mm), trigger %.2f (its pad %.1f mm off, spread %.0f, rising %.0f degrees, "
           "pushing it %.2f along its pull, %s); %d tried (round 1 %d times more); turned away: knuckles in %d, palm in "
           "%d, a finger in %d (by finger %d %d %d %d %d), a curl off %d (%d %d %d %d %d), the trigger %d, the palm off "
           "%d, her hand as drawn in it %d; her palm as drawn %.1f mm off it at its nearest (before: %.1f); her whole "
           "hand as drawn %.1f mm off it at its nearest (%s), her palm's and the blended skin's %.1f (before: %.1f, %s)",
           weapon_name(game.weapon), h == kLeft ? "left" : "right", which, b.shift.x, b.shift.y, b.shift.z, b.pitch,
           b.roll, b.yaw, r.best_score, r.start_score, r.start_fit.why, r.start_fit.finger, t.palm, t.wrap, t.curl[0],
           t.curl[1], t.curl[2], t.curl[3], t.curl[4], t.opened, t.pads * 1000.0f, t.thumb_swing, t.thumb_in * 1000.0f,
           t.trig_curl, t.trig_err * 1000.0f, t.trig_spread, t.trig_rise, t.trig_push,
           t.trig_whole ? "on it the whole pull" : "off it part of the pull", r.tried, r.climbs, r.why[1], r.why[2],
           r.why[3], r.in_by[0], r.in_by[1], r.in_by[2], r.in_by[3], r.in_by[4], r.why[4], r.curl_by[0], r.curl_by[1],
           r.curl_by[2], r.curl_by[3], r.curl_by[4], r.why[6], r.why[7], r.why[5], t.skin * 1000.0f,
           r.start_fit.skin * 1000.0f, t.mesh * 1000.0f, mesh_part_name(t.mesh_part), t.mesh_palm * 1000.0f,
           r.start_fit.mesh * 1000.0f, mesh_part_name(r.start_fit.mesh_part));
    rt_log("VR: grip fit: %s, the %s hand: curls off: never meeting it %d, under the least %d, over the most %d; the "
           "trigger: its pad off it %d, no rest off it %d, too steep %d, its skin in the gun %d, not pulling its way %d; "
           "the palm off: not touching %d, too little of it on it %d; her wrist bent %.0f degrees there from her real "
           "hand's, the controller's (at its place before: %.0f), her hand %.0f degrees off the controller's aim ray (at "
           "its place before: %.0f), places turned away for her wrist %d; her forearm as "
           "drawn %.1f mm off it there (at its place before: %.1f; 1000000000 not read), places turned away for it %d",
           weapon_name(game.weapon), h == kLeft ? "left" : "right", r.curl_sub[1], r.curl_sub[2], r.curl_sub[3],
           r.trig_sub[1], r.trig_sub[2], r.trig_sub[3], r.trig_sub[4], r.trig_sub[5], r.off_sub[1], r.off_sub[2],
           (r.best_score > 0 ? r.best_fit : r.start_fit).wrist, r.start_fit.wrist,
           (r.best_score > 0 ? r.best_fit : r.start_fit).aim, r.start_fit.aim, r.why[8],
           std::min((r.best_score > 0 ? r.best_fit : r.start_fit).arm * 1000.0f, 1e9f),
           std::min(r.start_fit.arm * 1000.0f, 1e9f), r.why[9]);
    if (std::getenv("SH3_FIT_STRAIN"))  // (session 54: her wrist as her arm will draw it, body_grip_fit)
        rt_log("VR: grip fit: %s, the %s hand: her wrist with her arm solved to it %.0f%% of its range, toward the palm "
               "%.0f, to the side %.0f (at its place before: %.0f%%, %.0f, %.0f; below 0 not read)",
               weapon_name(game.weapon), h == kLeft ? "left" : "right", t.strain * 100.0f, t.strain_fl, t.strain_dv,
               r.start_fit.strain * 100.0f, r.start_fit.strain_fl, r.start_fit.strain_dv);
    if (std::getenv("SH3_FIT_THUMB"))  // (session 53: the thumb round the grip, body_grip_fit)
        rt_log("VR: grip fit: %s, the %s hand: its thumb round the grip %s: root %.2f, middle and last joints %.2f, across "
               "her palm %.2f, swung %.1f; its pad %.1f mm off her middle finger's middle segment, %.1f off her middle or "
               "ring finger's skin; places turned away for the thumb not round the grip %d (at its place before: %s)",
               weapon_name(game.weapon), h == kLeft ? "left" : "right", t.thumb_wrapped ? "resting" : "not found",
               t.thumb_c0, t.thumb_c1, t.thumb_lane, t.thumb_swing, t.thumb_mid * 1000.0f, t.thumb_fing * 1000.0f,
               r.thumb_out, r.start_fit.thumb_wrapped ? "round it" : "not round it");
    if (t.ref >= 0.0f || r.start_fit.ref >= 0.0f)  // (session 39, SH3_FIT_REF)
        rt_log("VR: grip fit: %s, the %s hand: her hand as drawn there %.1f mm from the game's own at the mean (hers to "
               "the game's %.1f, the game's to hers %.1f; at its place before %.1f: %.1f, %.1f)", weapon_name(game.weapon),
               h == kLeft ? "left" : "right", t.ref, t.ref_ours, t.ref_theirs, r.start_fit.ref, r.start_fit.ref_ours,
               r.start_fit.ref_theirs);
}
// Testing: SH3_WEAPON_MESH=0 her fingers on the capsules alone (0.1.7's), for the rig's comparisons.
bool weapon_mesh_on() {
    static int m = -2;
    if (m == -2) m = std::getenv("SH3_WEAPON_MESH") ? std::atoi(std::getenv("SH3_WEAPON_MESH")) : 1;
    return m != 0;
}
void fit_step() {
    if (grip_fit_mode() != 1 || !wf.placed || wf.profile < 0) return;
    FitRun& r = fit_run;
    const int p = wf.profile, mh = main_hand(), oh = off_hand();
    if (game.weapon != r.weapon) {
        r = FitRun{};
        r.weapon = game.weapon;
    }
    if (r.stage >= 2) return;
    // (session 38, the rig: SH3_FIT_SECOND set fits the other hand alone, the main hand kept at its place)
    static const bool second_only = std::getenv("SH3_FIT_SECOND") != nullptr;
    if (second_only && r.stage == 0) r.stage = 1;
    const int h = r.stage == 0 ? mh : oh;
    GripPlace* slot = r.stage == 0 ? const_cast<GripPlace*>(main_fit(p, mh)) : const_cast<GripPlace*>(second_fit(p));
    const bool ready = r.stage == 0 ? slot != nullptr
                                    : slot && wf.hold->second && hands[oh].on_foregrip && two_w >= 0.999f &&
                                          hand_role[oh] == 2 && !other_surface(wf) && native_shown[oh] < 0;
    // (0.1.8: fitted against the weapon's own shape; 0.1.10: with her palm as drawn, body_palm_skin, and her whole hand
    // as drawn, body_hand_skin)
    const bool shaped = (!weapon_mesh_on() || shape_ready(p)) && body_palm_skin_ready(h) && body_hand_skin_ready(h);
    if (!ready || !shaped) {
        // (the main hand: waits for the game's place to be read, however long; none for a melee weapon in the game's
        // own hands: vr370's handgun was drawn long before its place was read. The other hand: waits for it on the
        // grip, the whole time the weapon is drawn)
        if (r.stage == 0 && !finger_drawn(p)) r.stage = 1;
        r.wait = 0;
        return;
    }
    if (r.round == 0 && r.next == 0 && r.tried == 0) {
        if (++r.wait < (r.stage == 0 ? 10 : 30)) return;  // (the other hand: its fingers and the main hand's settled)
        r.from = *slot;
        Pose pose;
        // 0.1.10 (owner 172; vr507's slices, vr514): at 0.1.8's places a gun's grip ran through the middle of her palm,
        // between the hand model's palm points at her knuckles and at its heel (all it checked), so no place within the
        // search's reach round them had her palm as drawn out of it. A hand not round a handle in its fist (the guns'
        // main hands and every second hand) first moves out of the weapon the way her palm's back faces, 1 unit at a
        // time (up to 12 cm), until her palm as drawn is clear of it; the search then works round that place.
        // (session 38, owner 178: "who ... holds a smg like that": vr528's search at every turn put the submachine gun's
        // front hand on the receiver's left side, its fingers over the top. A hand that cups the weapon, the hold's palm
        // up under it (the submachine gun's front, the flamethrower's, the shotgun's pump: palm up, thumb forward, the
        // fingers up its far side), keeps that cup: from a place where her palm as drawn does not face up (within 37
        // degrees), the search starts again from the hold's own cup, unturned; and it is never searched at every turn)
        const bool cup = r.stage == 1 && wf.hold && dot(wf.hold->second_palm, wf.hold->up) > 0.9f;
        if (cup && body_palm_skin_ready(h)) {
            const Pose cp = second_hand_pose(wf, oh, &r.from);
            Vec3 back_t{};
            body_palm_skin_clear(h, cp, &back_t);
            const float up = -dot(normalized(model_dir(wf, back_t)), wf.up);
            if (up < 0.8f) {
                rt_log("VR: grip fit: %s, the %s hand cups the weapon, but at its place her palm faces %.0f degrees off up: "
                       "the search from the hold's own cup", weapon_name(game.weapon), h == kLeft ? "left" : "right",
                       std::acos(std::clamp(up, -1.0f, 1.0f)) * 57.29578f);
                r.from = GripPlace{};
            }
        }
        if (!(r.stage == 0 && wf.hold && wf.hold->fist) && body_palm_skin_ready(h)) {
            int s = 0;
            float first = 0, least = 0;
            const GripPlace t = fit_palm_meet(r.stage, h, r.from, &s, &first, &least);
            if (s != 0 && s != 99) {
                rt_log("VR: grip fit: %s, the %s hand: her palm as drawn %.1f mm off the weapon at its place (in it below "
                       "0): moved %d units (%.1f mm; + out the way her palm's back faces, - in), her palm then %.1f mm off "
                       "it; the search round there", weapon_name(game.weapon), h == kLeft ? "left" : "right",
                       first * 1000.0f, s, s * wf.scale * 1000.0f, least * 1000.0f);
                r.from = t;
            } else if (s == 99)
                rt_log("VR: grip fit: %s, the %s hand: her palm as drawn %.1f mm off the weapon at its place, not meeting "
                       "it within 60 units along her palm's back: the search round its place", weapon_name(game.weapon),
                       h == kLeft ? "left" : "right", first * 1000.0f);
            // (session 38: a main hand not round a handle, the guns', is searched at every turn about the grip's line:
            // 0.1.8's turns, 32 degrees each way round its fitted place's, held the grip across her palm, vr507's slices)
            r.wide = r.stage == 0 || (s == 99 && !cup);
            // (session 38: and an other hand whose palm meets the weapon nowhere along its back from its place, not one
            // that cups the weapon (above): searched at every turn too, free of its grip's line, fit_candidate)
        }
        // Testing (session 38, the left-handed places): SH3_FIT_LOCAL=1 searches only round the place before (after her
        // palm is brought to meet the weapon, above): round 1 (8 degrees and 5 units each way) and round 2 (2 units),
        // never at every turn, never round 0, never climbing off round 1's edge. vr540's search from the right-handed
        // place found clear places for three left-handed other hands that were not natural (the submachine gun's
        // front's fingers in the air, the katana's under its handle's end, the handgun's wrist bent 117 degrees); the
        // right-handed holds are natural, so their places kept and moved only as far as her left hand needs.
        // Testing (session 38, owner 183): SH3_FIT_NARROW=1 searches round the place before as round 0 does for an
        // other hand (32 degrees each way about the grip's line, 16 about the weapon's right, 25 units along and up, 12.5
        // across), never at every turn: the flamethrower's main hand round 0.1.8's natural turn (vr568: nothing within
        // round 1's 8 degrees kept her index out of the weapon; vr560's every turn took the fuel canister).
        static const bool fit_narrow = std::getenv("SH3_FIT_NARROW") != nullptr;
        if (fit_narrow && !std::getenv("SH3_FIT_LOCAL")) {
            r.wide = false;
            rt_log("VR: grip fit: %s, the %s hand: searched round its place, 32 degrees each way (SH3_FIT_NARROW)",
                   weapon_name(game.weapon), h == kLeft ? "left" : "right");
        }
        if (std::getenv("SH3_FIT_TURN") && r.stage == 0)
            rt_log("VR: grip fit: %s, the %s hand: turned at most %s degrees from the game's own hand (SH3_FIT_TURN)",
                   weapon_name(game.weapon), h == kLeft ? "left" : "right", std::getenv("SH3_FIT_TURN"));
        static const bool fit_local = std::getenv("SH3_FIT_LOCAL") != nullptr;
        if (fit_local) {
            r.wide = false, r.round = 1, r.climbs = 3;
            rt_log("VR: grip fit: %s, the %s hand: searched only round its place (SH3_FIT_LOCAL)",
                   weapon_name(game.weapon), h == kLeft ? "left" : "right");
        }
        if (r.stage == 0) main_hand_pose(wf, mh, &r.from, pose);
        else pose = second_hand_pose(wf, oh, &r.from);
        body_grip_fit(h, pose, r.stage == 0, r.stage == 0 ? weapon_trigger() : GripTrigger{}, r.start_fit);
        body_grip_mesh(h, pose, r.stage == 0, r.start_fit);  // (0.1.10: her whole hand as drawn there)
        r.start_score = r.start_fit.score;
        // (the rig's record: how her hand meets the weapon along it and up it from there, each finger's knuckle
        // clearance, the curl it meets it at and the curl it comes out of it from)
        static char line[1800];
        // (0.1.10: and across it, the weapon's right, from -9 to +15 units)
        for (int iy = -2; iy <= 2; iy++)
            for (int ix = -2; ix <= 6; ix++) {
                GripPlace g = r.from;
                const bool across = iy == 2;
                g.shift = across ? r.from.shift + wf.right * ((ix - 1) * 3.0f)
                                 : r.from.shift + wf.fwd * (ix * 5.0f) + wf.up * (iy * 10.0f);
                if (r.stage == 0) main_hand_pose(wf, mh, &g, pose);
                else pose = second_hand_pose(wf, oh, &g);
                body_grip_report(h, pose, line, sizeof line);
                // (vr380: the trigger finger's pad's nearest pass by the trigger's blade, its curl and where the pad is
                // from the blade then, and the finger's root and straight tip: model units)
                if (r.stage == 0 && kTriggers[p].on) {
                    const TriggerBlade& k = kTriggers[p];
                    float best = 1e9f, best_c = -1;
                    Vec3 off{};
                    for (int i = 0; i <= 40; i++) {
                        const float c = i * 0.025f;
                        const Vec3 j2 = body_finger_joint(h, pose, kIndex, c, 2), j3 = body_finger_joint(h, pose, kIndex, c, 3);
                        const Vec3 pm = model_of(wf, j2 + (j3 - j2) * 0.55f);
                        const Vec3 ab = k.b - k.a;
                        const float t = std::clamp(dot(pm - k.a, ab) / std::max(dot(ab, ab), 1e-6f), 0.0f, 1.0f);
                        const Vec3 near = k.a + ab * t;
                        const float d = length(pm - near) - k.r;
                        if (d < best) best = d, best_c = c, off = pm - near;
                    }
                    const Vec3 root = model_of(wf, body_finger_joint(h, pose, kIndex, 0, 0));
                    const Vec3 tip = model_of(wf, body_finger_joint(h, pose, kIndex, 0, 3));
                    const size_t used = std::strlen(line);
                    std::snprintf(line + used, sizeof line - used,
                                  "; trigger pad nearest %.1f mm (skin) at curl %.3f, pad-blade %.1f %.1f %.1f; index root "
                                  "%.1f %.1f %.1f, straight tip %.1f %.1f %.1f",
                                  (best * wf.scale - 0.0085f) * 1000.0f, best_c, off.x, off.y, off.z, root.x, root.y,
                                  root.z, tip.x, tip.y, tip.z);
                }
                GripFit gf;
                body_grip_fit(h, pose, r.stage == 0, r.stage == 0 ? weapon_trigger() : GripTrigger{}, gf);
                body_grip_mesh(h, pose, r.stage == 0, gf, true);
                rt_log("VR: grip fit record: %s, the %s hand %+d forward %+d up %+.1f across: %s; fit %.2f why %d "
                       "finger %d sub %d trigger %.2f (%.1f mm off, spread %.0f); her palm as drawn %.1f mm off it, her "
                       "whole hand %.1f (%s)", weapon_name(game.weapon), r.stage == 0 ? "main" : "other",
                       across ? 0 : ix * 5, across ? 0 : iy * 10, across ? (ix - 1) * 3.0f : 0.0f, line, gf.score,
                       gf.why, gf.finger, gf.sub, gf.trig_curl, gf.trig_err * 1000.0f, gf.trig_spread,
                       gf.skin * 1000.0f, gf.mesh * 1000.0f, mesh_part_name(gf.mesh_part));
            }
    }
    const GripTrigger trig = r.stage == 0 ? weapon_trigger() : GripTrigger{};
    for (int k = 0; k < 1200 && r.round < 3; k++) {  // (session 31: round 0 is 59,895 places, about 50 frames)
        if (r.next == 0) r.ref = r.round == 0 || r.best_score < 0 ? r.from : r.best;
        // (session 38, a wide round 0: each turn's places round where her palm meets the weapon at that turn, found as
        // the turn's first place comes up; 299,475 places, about 250 frames)
        if (r.wide && r.round == 0 && r.next % 1331 == 0) {
            const int t = r.next / 1331;
            int s = 0;
            const GripPlace m = fit_palm_meet(r.stage, h, fit_wide_turn(r.ref, t), &s, nullptr, nullptr);
            r.meet[t] = m.shift, r.meet_steps[t] = s, r.turn_best[t] = -1;
        }
        const GripPlace g = fit_candidate(wf, r, r.next);
        Pose pose;
        // Testing (session 38, owner 184: "doesnt the ... game already have models of her holding every weapon??? just
        // match those as much as possible"): SH3_FIT_TURN=N turns away every place turned more than N degrees from the
        // game's own hand (place 0, 0.1.7's: the game's rigid hand's bone at the weapon's bone 0) about the weapon's right
        // or about the grip's line; its places are moved as before (her fingers close round the grip, the game's rigid
        // hands are authored loose). The main hand's alone: an other hand's place 0 is the hold's own, not the game's.
        static const float turn_most = std::getenv("SH3_FIT_TURN") ? (float)std::atof(std::getenv("SH3_FIT_TURN")) : -1.0f;
        bool ok = turn_most < 0 || r.stage != 0 ||
                  (std::fabs(g.roll) <= turn_most + 0.01f && std::fabs(g.pitch) <= turn_most + 0.01f);
        if (ok && r.stage == 0) ok = main_hand_pose(wf, mh, &g, pose);
        else if (ok) pose = second_hand_pose(wf, oh, &g);
        GripFit fit;
        if (ok) body_grip_fit(h, pose, r.stage == 0, trig, fit);
        // 0.1.10 (owner 172): her whole hand as drawn, for a place that would be the best (it only turns a place away
        // or lowers its score)
        if (ok && fit.score > r.best_score) body_grip_mesh(h, pose, r.stage == 0, fit);
        r.tried++;
        if (r.wide && r.round == 0) r.turn_best[r.next / 1331] = std::max(r.turn_best[r.next / 1331], fit.score);
        if (fit.score > r.best_score) r.best_score = fit.score, r.best = g, r.best_fit = fit;
        else if (fit.score < 0 && fit.why > 0 && fit.why < 10) {
            r.why[fit.why]++;
            if (r.wide && r.round == 0) r.roll_why[(r.next / 1331) % kWideRolls][fit.why]++;
            if (fit.finger >= 0 && fit.finger < 5) (fit.why == 3 ? r.in_by : r.curl_by)[fit.finger]++;
            if (fit.why == 4 && fit.sub > 0 && fit.sub < 4) r.curl_sub[fit.sub]++;
            if (fit.why == 6 && fit.sub > 0 && fit.sub < 6) r.trig_sub[fit.sub]++;
            if (fit.why == 7 && fit.sub > 0 && fit.sub < 3) r.off_sub[fit.sub]++;
            if (fit.why == 3 && fit.sub == 5) r.thumb_out++;
        }
        if (++r.next >= fit_round_size(r)) {
            if (r.wide && r.round == 0) {
                // (the rig's record: each turn about the grip's line, its best over the turns about the weapon's right,
                // and the units its palm moved to meet the weapon at the middle one)
                static char tl[4096];
                int at = 0;
                for (int ri = 0; ri < kWideRolls && at < (int)sizeof tl - 80; ri++) {
                    float b = -1;
                    int bp = wide_pitches() / 2;  // (session 38: and the turn about the weapon's right it was best at)
                    for (int pi = 0; pi < wide_pitches(); pi++)
                        if (r.turn_best[pi * kWideRolls + ri] > b) b = r.turn_best[pi * kWideRolls + ri], bp = pi;
                    int top = 1;
                    for (int w = 2; w < 10; w++)
                        if (r.roll_why[ri][w] > r.roll_why[ri][top]) top = w;
                    at += std::snprintf(tl + at, sizeof tl - (size_t)at, "%s%.0f: %.2f at %.0f (%d; why %d %d)",
                                        ri ? ", " : "", fit_wide_turn(r.ref, ri + kWideRolls * (wide_pitches() / 2)).roll,
                                        b, fit_wide_turn(r.ref, ri + kWideRolls * bp).pitch,
                                        r.meet_steps[ri + kWideRolls * (wide_pitches() / 2)], top, r.roll_why[ri][top]);
                }
                rt_log("VR: grip fit: %s, the %s hand, every turn about the grip's line (its best score; units moved to "
                       "meet her palm, the most common reason its places were turned away and how often): %s",
                       weapon_name(game.weapon), h == kLeft ? "left" : "right", tl);
            }
            // (session 31, vr384 and vr386: the handgun's hands were best at the turns' very edge, 40 degrees: round 1
            // again round its best while that lies on its edge, a turn of 8 or a move of 5, up to 3 times more)
            const Vec3 d = r.best.shift - r.ref.shift;
            const bool edge = r.round == 1 && r.best_score > 0 && r.climbs < 3 &&
                              (std::fabs(r.best.roll - r.ref.roll) > 7.9f || std::fabs(r.best.pitch - r.ref.pitch) > 7.9f ||
                               std::fabs(r.best.yaw - r.ref.yaw) > 4.9f ||  // (session 54: a turn across the palm of 5)
                               std::fabs(dot(d, wf.fwd)) > 4.9f || std::fabs(dot(d, wf.up)) > 4.9f ||
                               std::fabs(dot(d, wf.right)) > 4.9f);
            if (edge) r.climbs++;
            else r.round++;
            r.next = 0;
        }
    }
    if (r.round < 3) return;
    if (r.best_score > 0) *slot = r.best;
    fit_log(r, r.stage == 0 ? "main, on its grip" : "other, on the second grip", h);
    // Session 38 (owner 172; vr517: the handgun's hand fitted at the foot of its grip, the gun sat on her fist): the rig's
    // record of what holds a gun's main hand down: from the best place, the hand moved up the weapon 1 unit at a time
    // (up to 16), at each height her palm brought back to meet the weapon (fit_palm_meet), and what the fit says there.
    if (r.stage == 0 && r.wide && r.best_score > 0) {
        Pose pose;
        fit_pose_at(0, r.best, pose);
        const Vec3 at0 = model_of(wf, pose.position);
        GripPlace t = r.best;
        t.shift = r.best.shift + wf.up;
        fit_pose_at(0, t, pose);
        const float sign = dot(model_of(wf, pose.position) - at0, wf.up) > 0 ? 1.0f : -1.0f;  // (the hand up the weapon)
        for (int k = 1; k <= 16; k++) {
            GripPlace u = r.best;
            u.shift = r.best.shift + wf.up * (sign * (float)k);
            int s = 0;
            float first = 0, least = 0;
            const GripPlace m = fit_palm_meet(0, h, u, &s, &first, &least);
            fit_pose_at(0, m, pose);
            GripFit gf;
            body_grip_fit(h, pose, true, trig, gf);
            body_grip_mesh(h, pose, true, gf, true);
            rt_log("VR: grip fit, up the weapon: %s, %d units (%.1f mm) up from the best, her palm moved %d units to meet "
                   "it (%.1f mm off it before): fit %.2f why %d sub %d finger %d, trigger curl %.2f (%.1f mm off) rising "
                   "%.0f degrees, pushing %.2f; palm share %.2f, wrap %.2f; her palm as drawn %.1f mm off it, her whole "
                   "hand %.1f (%s)", weapon_name(game.weapon), k, k * wf.scale * 1000.0f, s, first * 1000.0f, gf.score,
                   gf.why, gf.sub, gf.finger, gf.trig_curl, gf.trig_err * 1000.0f, gf.trig_rise, gf.trig_push, gf.palm,
                   gf.wrap, gf.skin * 1000.0f, gf.mesh * 1000.0f, mesh_part_name(gf.mesh_part));
        }
        // Session 38 (vr521's record above: the hand moved straight up meets the frame with the skin between her
        // knuckles and the trigger guard with her middle finger; vr523: the wide search's 5 mm grid at 11 turns about
        // the weapon's right found nothing at any turn, its places too far apart for the few millimetres a hand has
        // round a grip): testing, SH3_FIT_CLIMB=1: the hand moved up the grip's own line 1 unit (2 mm) at a time up to
        // 12, and at each height searched finely round there (turned 6 degrees at a time to 24 each way about the
        // weapon's right and 4 to 16 about the grip's line, her palm brought to meet the weapon at each turn, then moved
        // 2 units along the weapon and 1.5 across it, 4 and 3 each way), each height's best logged; the highest height
        // with a place taken (the pictures after show it).
        static const bool climb = std::getenv("SH3_FIT_CLIMB") != nullptr;
        if (climb) {
            const Vec3 rod = normalized(wf.hold->rod);
            fit_pose_at(0, r.best, pose);
            const Vec3 h0 = model_of(wf, pose.position);
            GripPlace t1 = r.best;
            t1.shift = r.best.shift + rod;
            fit_pose_at(0, t1, pose);
            const float rs = dot(model_of(wf, pose.position) - h0, wf.up) > 0 ? 1.0f : -1.0f;  // (the hand up the grip)
            GripPlace top{};
            int top_k = -1;
            for (int k = 0; k <= 12; k++) {
                GripPlace hb{};
                GripFit hf;
                float hs = -1;
                int why_n[8]{};
                for (int ti = 0; ti < 81; ti++) {
                    GripPlace g = r.best;
                    g.shift = r.best.shift + rod * (rs * (float)k);
                    g.pitch = r.best.pitch + (float)(ti / 9 - 4) * 6.0f;
                    g.roll = r.best.roll + (float)(ti % 9 - 4) * 4.0f;
                    int s = 0;
                    const GripPlace m = fit_palm_meet(0, h, g, &s, nullptr, nullptr);
                    for (int j = 0; j < 25; j++) {
                        GripPlace c = m;
                        c.shift = m.shift + wf.fwd * ((float)(j / 5 - 2) * 2.0f) + wf.right * ((float)(j % 5 - 2) * 1.5f);
                        fit_pose_at(0, c, pose);
                        GripFit gf;
                        body_grip_fit(h, pose, true, trig, gf);
                        if (gf.score > hs) body_grip_mesh(h, pose, true, gf);
                        if (gf.score > hs) hs = gf.score, hb = c, hf = gf;
                        else if (gf.score < 0 && gf.why > 0 && gf.why < 8) why_n[gf.why]++;
                    }
                }
                int top_why = 1;
                for (int w = 2; w < 8; w++)
                    if (why_n[w] > why_n[top_why]) top_why = w;
                rt_log("VR: grip fit, up the grip: %s, %d units (%.1f mm) up its line: best %.2f at {{%.1ff, %.1ff, %.1ff}, "
                       "%.0ff, %.0ff}: palm %.2f, wrap %.2f, curls %.2f %.2f %.2f %.2f %.2f, trigger %.2f rising %.0f "
                       "degrees, pushing %.2f; her palm as drawn %.1f mm off it, her whole hand %.1f (%s); turned away "
                       "most for why %d (%d of 2025)", weapon_name(game.weapon), k, k * wf.scale * 1000.0f, hs,
                       hb.shift.x, hb.shift.y, hb.shift.z, hb.pitch, hb.roll, hf.palm, hf.wrap, hf.curl[0], hf.curl[1],
                       hf.curl[2], hf.curl[3], hf.curl[4], hf.trig_curl, hf.trig_rise, hf.trig_push, hf.skin * 1000.0f,
                       hf.mesh * 1000.0f, mesh_part_name(hf.mesh_part), top_why, why_n[top_why]);
                if (hs > 0) top = hb, top_k = k;
            }
            if (top_k > 0) {
                *slot = top;
                rt_log("VR: grip fit, up the grip: %s, the place %d units up taken for the pictures: {{%.1ff, %.1ff, "
                       "%.1ff}, %.0ff, %.0ff}", weapon_name(game.weapon), top_k, top.shift.x, top.shift.y, top.shift.z,
                       top.pitch, top.roll);
            }
        }
    }
    // (session 38, owner 183, the rig: SH3_FIT_MAIN set fits the main hand alone, the other hand kept at its place)
    static const bool main_only = std::getenv("SH3_FIT_MAIN") != nullptr;
    const int stage = main_only ? 2 : r.stage + 1;
    const int weapon = r.weapon;
    r = FitRun{};
    r.weapon = weapon;
    r.stage = stage;
}

// 0.1.12 (session 49; owners 216-217: "Natural wrist rotation", "dynamic", "No ... broken wrists"; build 345's rig
// pictures, vr928 and vr929: the other hand's wrist bent 52 to 86 degrees on every weapon held in both hands, past a
// wrist's range of 60 back, 70 toward the palm and 30 to the side: back 48 to 70 on the pipe's and katana's handles, 66
// to 88 to the side on the shotgun's pump, the submachine gun's and flamethrower's fronts and round the handgun's grip,
// the arm often all but straight, so that no elbow could help). Its turn on the weapon was fixed, fitted to the game's
// own stances, where her arm comes to the grip as the game poses it, not as the player reaches. A hand on a grip has two
// turns free that keep it on the grip (Napier, "The prehensile movements of the human hand", 1956: a power grip holds
// a handle square or slanted across the palm, as the task needs): round the handle itself (the fist turning about its
// rod) and across the palm (the handle slanted in it, about the palm's own normal through the fist's centre). Each frame
// the other hand is turned on its grip by these two, within what that grip allows: a round handle and the pump turn in
// the fist; a palm laid on a face (the handgun's grip, the fronts the palm cups under) only across the palm, as far as
// fingers still close round it, a cupping palm furthest. Of the turns 5 degrees apart where every finger that closes
// round the grip at the fitted hold still closes round it (build 348, body_grip_fingers_meeting; build 350: meeting it
// at least half as closed as there, build 351: on a handle held in the fist) and (build 352) her palm stays out of
// the weapon as the fit keeps it (session 52: her whole hand as it will be drawn there, out of the weapon and her main
// hand, body_grip_hand_clear; 4 turns not yet tried are tried a frame, one hand read a frame), the one taken is
// where its wrist is least strained (build 349: the wrist's limit's joint-limit cost against its range, sh3vr_ik.cpp wrist_strain; builds
// 347-348: (toward the palm or back / 50)^2 + (to the side / 15 toward the thumb, 22 toward the little finger)^2)
// with her elbow at its least straining place round its circle (ik_wrist_for_pose; build 349: her arm as last
// solved), weighed against how far it turns from the fitted hold (45 degrees
// weighing 0.25). It moves to a new turn only when that one weighs clearly less, at 120 degrees a second, and her
// fingers on the grip keep their contact curls while it moves (their wraps are solved again where it stops, as while
// the hand eases on). SH3_GRIP_TURN=0 (the rig's before and after): the fitted hold alone, as 0.1.11.
struct GripTurnRange {
    float rod, palm;  // degrees each way: round the handle, across the palm
};
// by profile (kWeapons' order): handgun, shotgun, submachine gun, stun gun, knife, steel pipe, katana, maul, beam saber,
// flamethrower (the stun gun and the knife have no second grip)
const GripTurnRange kGripTurn[kProfiles] = {{0, 45}, {20, 60}, {0, 75}, {0, 0}, {0, 0},
                                            {45, 20}, {45, 20}, {45, 20}, {45, 20}, {0, 75}};
struct SecondTurn {
    int weapon = -1;
    float rod = 0, palm = 0;        // as drawn (degrees)
    float rod_to = 0, palm_to = 0;  // where it is going
    bool set = false, moving = false;
    // (build 348) each turn 5 degrees apart (round the handle -45..45, across the palm -75..75): -1 not tried yet, 0 a
    // finger that closes round the grip at the fitted hold would not there, 1 they all still do; `held`, the fingers
    // that close round it at the fitted hold (bit f for finger f; -1 not tried yet). Tried once a weapon, as needed.
    int8_t holds[19][31];
    int held = -1;
    float held_curl[5]{};  // (session 50) each finger's curl where it meets the grip at the fitted hold
    float palm0 = 1e9f;    // (session 52) her hand as drawn at the fitted hold: its nearest (body_grip_hand_clear, metres)
    bool swept = false;    // (session 52) the rig's SH3_TURN_TABLE=1: every turn tried and logged for this weapon
    bool untold = true;    // (session 52) the weapon's turns without a table: told once
    // (session 55, second_turned below) each turn's weight as her arm drew it there, settled, while the hand on its grip
    // and her head stay where they were (`seen_*`, cleared when either moves); the time at the turn in use since it was
    // reached, a new turn gone to and not yet settled (`committed`), and how long a clearly lighter turn has stood
    struct Seen {
        float r = 0, p = 0, w = 0;
    };
    Seen seen[8];
    int n_seen = 0;
    // (session 57, build 392) the turns left while the hand on its grip and her head stay put, and whether a turn
    // settled there has been left yet (both cleared with `seen_*`)
    Seen left[8];
    int n_left = 0;
    bool put_moved = false;
    bool seen_ref = false, committed = false;
    Vec3 seen_at{}, seen_rod{}, seen_palm{}, seen_fwd{};
    float settled_s = 0, better_s = 0;
    SecondTurn() {
        for (auto& row : holds)
            for (auto& v : row) v = -1;
    }
};
SecondTurn second_turn;
// Session 52 (build 354's runs, vr1082 and vr1083: the reading of her hand as drawn at a turn, body_grip_hand_clear,
// took 39 to 109 ms a turn on the PC, a frame each, the turn in use read again every 36 frames: a hitch twice a second
// on the headset while a weapon was held in both hands): each turn's verdict (her fingers still closing round the grip,
// her hand as drawn there out of the weapon and her main hand) depends only on the weapon, the hand and the turn, all in
// the weapon's own frame, never on where the arms are. So the rig tries every turn of every weapon once
// (SH3_TURN_TABLE=1, below, the pictures' runs pics383 and lefty384), logs them, and tools/turntable.py writes
// them here: kTurnTable[hand][profile][turn round the handle / 5 + 9] is a row of the turns across the palm (/ 5 + 15),
// '1' held, '0' not; none for a row outside the grip's range. A weapon or hand with no row is held at its fitted hold.
#include "sh3vr_turns.inc"
Pose turned_on_grip(const Pose& p, int h, float rod_deg, float palm_deg) {
    const float mx = h == kLeft ? -1.0f : 1.0f;
    const Vec3 rod = rotate(p.orientation, Vec3{0, 0, -1}), palm = rotate(p.orientation, Vec3{-mx, 0, 0});
    const Quat q = quat_axis(palm, palm_deg * kPi / 180.0f) * quat_axis(rod, rod_deg * kPi / 180.0f);
    return Pose{p.position, q * p.orientation};
}
Pose second_turned(const WeaponFrame& f, int h, const Pose& on) {
    static const bool off = std::getenv("SH3_GRIP_TURN") && std::atoi(std::getenv("SH3_GRIP_TURN")) == 0;
    SecondTurn& t = second_turn;
    if (t.weapon != game.weapon) t = SecondTurn{}, t.weapon = game.weapon;
    t.moving = false;
    const GripTurnRange g = f.profile >= 0 && f.profile < kProfiles ? kGripTurn[f.profile] : GripTurnRange{0, 0};
    // (session 65: an other hand on its own anchor, laid round her main hand, is not turned on a grip of its own)
    if (off || (g.rod <= 0.0f && g.palm <= 0.0f) || second_anchor_of(f.profile)) return on;
    // Session 49 (build 346's runs: turned 50 to 60 degrees across the palm, the fingers no longer closed round the
    // pump or the front: the index met the pump at once, the little finger met nothing; build 347 held the turn across
    // the palm to 30 degrees, a bound from her hand's bones taken alike both ways, and on the shotgun's pump her little
    // finger still met nothing, vr942): a turn is taken only where every finger that closes round the grip at the fitted
    // hold still closes round it, as her fingers are drawn closing (body_grip_fingers_meeting), tried at each turn the
    // first time it would be taken. Not while the pump moves (her hand's query moves with the pump only once this
    // frame's hands are set, below): a turn not yet tried is not taken then.
    // Session 51 (build 352's runs, vr1004: the beam saber's other hand drawn turned -45 degrees round the hilt and 10
    // across the palm, its index and middle fingers meeting nothing there and its palm 16.9 mm in the hilt, where build
    // 349 left it 10 mm off): that turn was tried at frame 12083, while the hand was still easing onto the hilt and her
    // main hand's fingers, which the other hand's close round as drawn (weapon_clearance), were not yet round it; a turn
    // tried once stood for the weapon. Now turns are tried only with the grip held whole (two_w at 1) for 12 frames, and
    // the turn in use is tried again every 36 frames that it is held so, so a turn that no longer holds is left (session
    // 52: every turn tried once on the rig instead, kTurnTable).
    // Session 52: in play each turn's verdict is the rig's, from kTurnTable (above); only the rig's SH3_TURN_TABLE=1
    // tries them here, every turn of the weapon at once with the grip held whole for 12 frames, and logs them.
    static const bool sweep = std::getenv("SH3_TURN_TABLE") && std::atoi(std::getenv("SH3_TURN_TABLE")) != 0;
    static int held_frames = 0;
    held_frames = two_w >= 1.0f && hands[h].on_foregrip ? held_frames + 1 : 0;
    const bool can_try = sweep && f.placed && reload_pump_back() <= 0.0f && held_frames >= 12;
    const char* const* table = f.profile >= 0 && f.profile < kProfiles ? kTurnTable[h][f.profile] : nullptr;
    bool tabled = false;
    for (int i = 0; table && i < 19 && !tabled; i++) tabled = table[i] != nullptr;
    if (!sweep && !tabled) {
        if (t.untold) {
            t.untold = false;
            rt_log("VR: frame %d: %s: the %s hand held at its fitted hold (no turns on its grip read for this weapon "
                   "and hand: sh3vr_turns.inc)", rt_frame, weapon_name(game.weapon), h == kLeft ? "left" : "right");
        }
        return on;
    }
    static int let_go_told = 0, let_go_weapon = -1;  // (60 lines a weapon, session 50)
    if (let_go_weapon != game.weapon) let_go_told = 0, let_go_weapon = game.weapon;
    // (Build 352 tried at most 4 turns a frame as they came to be weighed, and session 52's build 354 read one hand a
    // frame; session 52 tries them all once, on the rig: SH3_TURN_TABLE, above.)
    // Build 352 (build 351's runs, vr994: the other hand's palm as drawn 3.9 to 16.9 mm into the steel pipe, the katana,
    // the maul, the beam saber and the shotgun's pump, sh3vr_body.cpp body_grip_palm_clear): a turn is taken only where
    // her palm and blended skin stay out of the weapon as the fit keeps them (0.2 mm off it), or no deeper than at the
    // fitted hold where that reads less, half a millimetre allowed for the two readings' fingers.
    // Session 52 (build 353's runs, vr1013 and vr1014: that reading posed every hand alike, the thumb straight along
    // her palm, and read the fitted holds themselves 5.4 to 16.4 mm in the weapon, so the katana's other hand was let
    // turn 45 degrees round its handle and was drawn 9.8 mm into it, its thumb 11.0 mm, the maul's 3.7, the steel pipe's
    // 1.5): her whole hand is now read as it will be drawn there (body_grip_hand_clear: each finger wrapped, the thumb
    // at its rest, against the weapon and her main hand), the same reading at the fitted hold, 0.2 mm allowed. That
    // reading is the thumb's search and the fingers' wraps over again (after the fingers' test, which turns most down);
    // its cost is logged with the rig's table.
    constexpr float kPalmKeep = 0.0002f, kPalmSlack = 0.0002f;
    static int reads = 0, reads_weapon = -1;
    static double read_most = 0.0;
    if (reads_weapon != game.weapon) reads = 0, read_most = 0.0, reads_weapon = game.weapon;
    auto hand_read = [&](const Pose& p) {
        const auto t0 = std::chrono::steady_clock::now();
        const float v = body_grip_hand_clear(h, p);
        reads++;
        read_most = std::max(read_most, std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count());
        return v;
    };
    // (the rig's try of one turn: 1 held, 0 not; t.held and t.palm0 read first, at the fitted hold)
    auto try_turn = [&](float r, float p) -> int {
        int8_t v = 0;
        float c[5];
        const Pose turned = turned_on_grip(on, h, r, p);
        const int m = body_grip_fingers_meeting(h, turned, c);
        // Session 50 (build 349's runs, vr956: the beam saber's other hand turned 20 degrees across its palm, where its
        // index and middle fingers still met the hilt, but at once, nearly straight, 0.11 and 0.10 closed where the
        // fitted hold closed them 0.80, the hand laid flat on the hilt from the eyes): a finger holds the grip in a power
        // grip only closed round it (Napier 1956), so each finger that closes round it at the fitted hold must meet it
        // there at least half as closed as there (a slanted grip closes the index less and the little finger more, not
        // to straight).
        // Build 351 (build 350's runs, vr991: the handgun's other hand, a palm cupping her main hand under the grip, held
        // by this to 25 degrees across its palm where its index finger, resting forward under the trigger guard, closed
        // 0.21 at 45 against 0.45 at the fitted hold, and its wrist bent 60 to 84 degrees to the side, 216-299% of its
        // range, where at 45 it bent 29 to 35): only a hand closed round a handle as a fist, a grip that turns round its
        // rod (kGripTurn: the pump and the melee weapons' handles), holds it by its fingers' closing; a palm laid on a
        // face or cupping under it (the handgun's grip, the submachine gun's and flamethrower's fronts, turned only across
        // the palm) holds by its palm, its fingers resting where they meet (build 348's test alone).
        int opened = -1;
        for (int f = kIndex; f <= kPinky && opened < 0 && g.rod > 0.0f; f++)
            if ((t.held & (1 << f)) && (m & (1 << f)) && c[f] < 0.5f * t.held_curl[f]) opened = f;
        const bool fingers = (m & t.held) == t.held && opened < 0;
        const float palm = fingers ? hand_read(turned) : 1e9f;
        const float palm_least = std::min(t.palm0, kPalmKeep) - kPalmSlack;
        v = fingers && palm >= palm_least ? 1 : 0;
        if (!v && let_go_told < 60) {
            let_go_told++;
            static const char* const kName[5] = {"thumb", "index finger", "middle finger", "ring finger", "little finger"};
            int lost = kIndex;
            while (lost < kPinky && !((t.held & ~m) & (1 << lost))) lost++;
            if (fingers)
                rt_log("VR: frame %d: %s: the %s hand not turned %.0f degrees round the handle, %.0f across the palm: the "
                       "hand as drawn there would come %.1f mm off the grip and her other hand (below 0: in one; at the "
                       "fitted hold %.1f)", rt_frame,
                       weapon_name(game.weapon), h == kLeft ? "left" : "right", r, p, palm * 1000.0f,
                       t.palm0 * 1000.0f);
            else if (opened >= 0 && (m & t.held) == t.held)
                rt_log("VR: frame %d: %s: the %s hand not turned %.0f degrees round the handle, %.0f across the palm: its "
                       "%s would meet the grip there closed %.2f, under half its %.2f at the fitted hold", rt_frame,
                       weapon_name(game.weapon), h == kLeft ? "left" : "right", r, p, kName[opened], c[opened],
                       t.held_curl[opened]);
            else
                rt_log("VR: frame %d: %s: the %s hand not turned %.0f degrees round the handle, %.0f across the palm: its "
                       "%s would not close round the grip there", rt_frame, weapon_name(game.weapon),
                       h == kLeft ? "left" : "right", r, p, kName[lost]);
        }
        return (int)v;
    };
    const int r_lo = 9 - (int)std::lround(g.rod / 5.0f), r_hi = 9 + (int)std::lround(g.rod / 5.0f);
    const int p_lo = 15 - (int)std::lround(g.palm / 5.0f), p_hi = 15 + (int)std::lround(g.palm / 5.0f);
    // The rig's sweep (SH3_TURN_TABLE=1): every turn in the grip's range tried once the grip is held whole, each row
    // logged for tools/turntable.py ('1' held, '0' not, '-' outside the range)
    if (can_try && !t.swept) {
        t.swept = true;
        const auto t0 = std::chrono::steady_clock::now();
        t.held = body_grip_fingers_meeting(h, on, t.held_curl);
        t.palm0 = hand_read(on);
        for (int ri = r_lo; ri <= r_hi; ri++)
            for (int pi = p_lo; pi <= p_hi; pi++)
                t.holds[ri][pi] = ri == 9 && pi == 15 ? 1 : (int8_t)try_turn((ri - 9) * 5.0f, (pi - 15) * 5.0f);
        const double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        for (int ri = r_lo; ri <= r_hi; ri++) {
            char row[32];
            for (int pi = 0; pi < 31; pi++) row[pi] = pi < p_lo || pi > p_hi ? '-' : t.holds[ri][pi] == 1 ? '1' : '0';
            row[31] = 0;
            rt_log("VR turn table: hand %d profile %d (%s, %s-handed) row %d: %s (frame %d, the fitted hold %.1f mm off, "
                   "all tried in %.0f ms)", h, f.profile, weapon_name(game.weapon), h == kLeft ? "right" : "left", ri, row,
                   rt_frame, t.palm0 * 1000.0f, took);
        }
    }
    // A turn's verdict: the rig's table in play; on the rig, its sweep (-1 before it)
    auto holds_at = [&](float r, float p) -> int {
        const int ri = std::clamp((int)std::lround(r / 5.0f) + 9, 0, 18), pi = std::clamp((int)std::lround(p / 5.0f) + 15, 0, 30);
        if (ri == 9 && pi == 15) return 1;
        if (sweep) return t.swept ? (t.holds[ri][pi] == 1 ? 1 : 0) : -1;
        const char* row = table ? table[ri] : nullptr;
        return row && row[pi] == '1' ? 1 : 0;
    };
    // Session 52 (build 354's left-handed run, vr1083 frames 10813-10826: the steel pipe's other hand, its turn going from
    // -45 degrees round the handle to 5 as the arms were put in the next pose, was drawn at -12 with its thumb 16.0 mm
    // and its palm 6.2 mm in the pipe: only the turns it went to had been tried, never those it passed on the way, where
    // its fingers keep their curls): a turn is gone to only along a way (a degree a step) every turn of which holds.
    auto way_holds = [&](float r, float p) {
        const float dr = r - t.rod, dp = p - t.palm;
        const int steps = (int)std::ceil(std::max(std::fabs(dr), std::fabs(dp)));
        for (int k = 1; k < steps; k++)
            if (holds_at(t.rod + dr * (float)k / (float)steps, t.palm + dp * (float)k / (float)steps) != 1) return false;
        return true;
    };
    auto weigh = [&](float r, float p, float* fl_out = nullptr, float* dv_out = nullptr) {
        float fl = 0, dv = 0;
        if (!ik_wrist_for_pose(h, turned_on_grip(on, h, r, p), fl, dv)) return -1.0f;
        if (fl_out) *fl_out = fl, *dv_out = dv;
        // (build 349) the wrist's strain against its range, as the elbow's limit weighs it; a turn past the range
        // weighs 1000 more, by how far past (its share squared), so one within it is always taken first
        float share = 0.0f;
        const float s = ik_wrist_strain(h, fl, dv, &share);
        return (s >= 0.0f ? s : 1000.0f + share * share) +
               0.25f * ((r / 45.0f) * (r / 45.0f) + (p / 45.0f) * (p / 45.0f));
    };
    struct Cell {
        float w, r, p;
    };
    Cell cells[19 * 31];
    int n = 0;
    for (float r = -g.rod; r <= g.rod + 0.01f; r += 5.0f)
        for (float p = -g.palm; p <= g.palm + 0.01f; p += 5.0f) {
            const float w = weigh(r, p);
            if (w < 0.0f) return turned_on_grip(on, h, t.rod, t.palm);  // (no arm solved yet: as it is)
            if (n < 19 * 31) cells[n++] = Cell{w, r, p};
        }
    // Session 55 (build 376's runs, vr1177 and vr1178; vr1144 on build 371): (1) a turn past the wrist's range weighs
    // 1000 more, so 0.9 of the weight in use was out of reach for any other turn past it: once every turn read past the
    // range, the turn taken first stayed through every pose (the katana's other hand at -5 degrees round the handle,
    // taken where it read 61 back and 10 to the side, drawn 71 and 36, 156% of its range, once her collar had turned
    // toward the grip, where -10 drew 110%; the steel pipe's, the handgun's, the shotgun's and the submachine gun's
    // taken once each, in the first pose). Past the range, the overshoot alone is weighed as within it. (2) Each turn is
    // weighed with her arm as drawn at the turn in use, so two turns can each read lighter from the other: vr1144's
    // katana went between -5 and -10 every frame for 40 frames, vr1178's left-handed steel pipe started 50 degrees
    // round the handle and came back 1 to 4 frames later at each new pose. So a turn's weight as drawn there, settled
    // (a quarter of a second at it), stands for it while the hand on its grip and her head stay put (within 2 cm and 5
    // degrees); a turn gone to is held until it has settled there, with them put; and a lighter turn is gone to only once
    // it has stood a tenth of a second.
    {
        const Vec3 at = on.position - fi.head.position, rod = rotate(on.orientation, Vec3{0, 0, -1}),
                   palm = rotate(on.orientation, Vec3{1, 0, 0}), fwd = rotate(fi.head.orientation, Vec3{0, 0, -1});
        const float cos5 = std::cos(5.0f * kPi / 180.0f);
        if (!t.seen_ref || length(at - t.seen_at) > 0.02f || dot(rod, t.seen_rod) < cos5 ||
            dot(palm, t.seen_palm) < cos5 || dot(fwd, t.seen_fwd) < cos5)
            t.seen_ref = true, t.seen_at = at, t.seen_rod = rod, t.seen_palm = palm, t.seen_fwd = fwd, t.n_seen = 0,
            t.committed = false, t.settled_s = 0, t.n_left = 0, t.put_moved = false;
    }
    const bool at_turn = t.set && std::fabs(t.rod - t.rod_to) < 1e-3f && std::fabs(t.palm - t.palm_to) < 1e-3f;
    t.settled_s = at_turn ? t.settled_s + frame_dt() : 0.0f;
    auto seen_i = [&](float r, float p) {
        for (int i = 0; i < t.n_seen; i++)
            if (std::fabs(t.seen[i].r - r) < 2.5f && std::fabs(t.seen[i].p - p) < 2.5f) return i;
        return -1;
    };
    if (at_turn && t.settled_s >= 0.25f) {
        t.committed = false;
        const float w = weigh(t.rod_to, t.palm_to);
        if (w >= 0.0f) {
            int i = seen_i(t.rod_to, t.palm_to);
            if (i < 0 && t.n_seen < 8) i = t.n_seen++;
            if (i < 0) {
                for (int j = 1; j < 8; j++) t.seen[j - 1] = t.seen[j];
                i = 7;
            }
            t.seen[i] = SecondTurn::Seen{t.rod_to, t.palm_to, w};
        }
    }
    for (int i = 0; i < n; i++) {
        const int s = seen_i(cells[i].r, cells[i].p);
        if (s >= 0) cells[i].w = t.seen[s].w;
    }
    // the least weighing turn where her fingers still close round the grip (the fitted hold always: they close there);
    // (session 57, below) not one left with the hand put
    auto left_i = [&](float r, float p) {
        for (int i = 0; i < t.n_left; i++)
            if (std::fabs(t.left[i].r - r) < 2.5f && std::fabs(t.left[i].p - p) < 2.5f) return i;
        return -1;
    };
    float best = 1e9f, br = 0, bp = 0;
    for (;;) {
        int bi = -1;
        for (int i = 0; i < n; i++)
            if (cells[i].w < 1e8f && (bi < 0 || cells[i].w < cells[bi].w)) bi = i;
        if (bi < 0) break;
        if (holds_at(cells[bi].r, cells[bi].p) == 1 && way_holds(cells[bi].r, cells[bi].p) &&
            left_i(cells[bi].r, cells[bi].p) < 0) {
            best = cells[bi].w, br = cells[bi].r, bp = cells[bi].p;
            break;
        }
        cells[bi].w = 1e9f;
    }
    float now_w = weigh(t.rod_to, t.palm_to);
    const int now_s = seen_i(t.rod_to, t.palm_to);
    if (now_s >= 0) now_w = t.seen[now_s].w;
    // (session 55, above: past the range, the overshoot weighed alone; a lighter turn stood a tenth of a second; none
    // while a turn gone to settles with the hand put)
    // Session 55 (build 377's runs, vr1223 frame 10812: the left-handed steel pipe's other hand, settled at -45 round
    // the handle where it was drawn within its range, 51%, went to -15 where it read lighter from there, 0.06, and was
    // drawn past its range, 1001.6, before it went back): a turn settled within the wrist's range, with the hand put,
    // moves only to a turn drawn lighter, never on a reading from elsewhere.
    // Session 57 (build 390's release runs, her hands still from the take on: vr1310's katana went from -10 round the
    // handle, settled past the range (1001.73), to -5, read 1001.12 from there and drawn 1002.38 (156% of the range),
    // and back 27 frames later; vr1311's left-handed handgun from 0 to -10 across the palm, read 1002.31 against 1003.68
    // drawn, then back and over again; build 389's vr1301 katana and vr1302 handgun the same): a turn settled past the
    // wrist's range, with the hand put, moves on only to a turn drawn lighter or to one that reads within the range from
    // there, never to another past it on a reading from elsewhere.
    // Session 57 (build 391's release runs: vr1387's left-handed handgun stayed at its fitted hold, taken where it read
    // lightest with her free arm, through every picture, 217 to 238% of the wrist's range, where -10 degrees across the
    // palm read 1002.31 once her arm was on the grip and was drawn 1004.12, 180 to 203%, as build 386 left it, vr1238;
    // build 390 went there, then back on the fitted hold's weight taken 23 frames after the take, 1003.68, her arm not
    // yet settled there, 1005.09 once it was, and over again, vr1311): with the hand put, a turn settled past the wrist's
    // range is left once, for the turn that reads lightest from there (or within the range), and a turn left is never
    // gone back to, so the hand never turns to and fro (build 390's vr1310 katana: -10, then -5 on a reading, drawn 156%
    // of the range, then back). A turn settled within the range stays (session 55, above). As the hand or her head
    // moves, every turn is read afresh, as before.
    float a = best, b = now_w;
    if (a >= 1000.0f && b >= 1000.0f) a -= 1000.0f, b -= 1000.0f;
    const bool settled_past = now_s >= 0 && now_w >= 1000.0f;
    const bool lighter = b >= 0.0f && a < b * 0.9f - 0.02f && (now_s < 0 || (settled_past && !t.put_moved));
    t.better_s = lighter && !t.committed ? t.better_s + frame_dt() : 0.0f;
    if (!t.set || t.better_s >= 0.1f) {
        // (logged 40 times a weapon: session 50, vr949's every-weapon run had used up 80 for the run by the shotgun)
        static int told = 0, told_weapon = -1;
        if (told_weapon != game.weapon) told = 0, told_weapon = game.weapon;
        if (told < 40 && (std::fabs(br - t.rod_to) >= 4.9f || std::fabs(bp - t.palm_to) >= 4.9f || !t.set)) {
            told++;
            float fl0 = 0, dv0 = 0, fl1 = 0, dv1 = 0;
            weigh(0.0f, 0.0f, &fl0, &dv0);
            weigh(br, bp, &fl1, &dv1);
            rt_log("VR: frame %d: %s: the %s hand turned on its grip %.0f degrees round the handle, %.0f across the "
                   "palm: its wrist toward the palm %.0f, to the side %.0f (at the fitted hold %.0f, %.0f); weighing "
                   "%.2f (%s) against %.2f at %.0f, %.0f%s", rt_frame,
                   weapon_name(game.weapon), h == kLeft ? "left" : "right", br, bp, fl1, dv1, fl0, dv0, best,
                   seen_i(br, bp) >= 0 ? "as drawn there" : "read from here", now_w, t.rod_to, t.palm_to,
                   sweep ? " (the rig's sweep)" : "");
        }
        if (t.set && (std::fabs(br - t.rod_to) >= 2.5f || std::fabs(bp - t.palm_to) >= 2.5f)) {
            if (now_s >= 0) t.put_moved = true;
            if (t.n_left < 8) t.left[t.n_left++] = SecondTurn::Seen{t.rod_to, t.palm_to, now_w};
        }
        t.rod_to = br, t.palm_to = bp, t.set = true, t.committed = true, t.better_s = 0.0f, t.settled_s = 0.0f;
    }
    // Session 56 (the rig only): SH3_TURN_FLIP="N:r1,p1:r2,p2" sends the other hand to turn 1, then every N frames to
    // turn 2 and back, while it holds the grip whole, whatever they weigh (the thumb through a long turn, as in vr1223;
    // checks1226.sh). Turns the table holds only: it does not test them.
    static const char* const flip_env = std::getenv("SH3_TURN_FLIP");
    if (flip_env) {
        static int fn = -1;
        static float f1r = 0, f1p = 0, f2r = 0, f2p = 0;
        if (fn < 0 && std::sscanf(flip_env, "%d:%f,%f:%f,%f", &fn, &f1r, &f1p, &f2r, &f2p) != 5) fn = 0;
        if (fn > 0 && held_frames >= 12) {
            const bool second = ((held_frames - 12) / fn) % 2 == 1;
            t.rod_to = second ? f2r : f1r, t.palm_to = second ? f2p : f1p, t.set = true;
        }
    }
    // (session 52: along the straight way to it, which way_holds tried, 120 degrees a second)
    const float step = 120.0f * frame_dt();
    const float dr = t.rod_to - t.rod, dp = t.palm_to - t.palm, len = std::sqrt(dr * dr + dp * dp);
    const float k = len > step ? step / len : 1.0f;
    t.rod += dr * k, t.palm += dp * k;
    t.moving = len * k > 1e-3f;
    return turned_on_grip(on, h, t.rod, t.palm);
}

// The weapon placed for this frame: its frame, held back from walls (its probes, sh3vr_body.cpp), and the hands posed
// round it (the owner: "the hand positions and grip points on weapons should feel natural and native").
void place_weapon() {
    const int mh = main_hand(), oh = off_hand();
    hand_role[0] = hand_role[1] = 0;
    native_shown[0] = native_shown[1] = -1;
    seed_natives();  // (session 56: the grips known before they are read)
    shape_hand_frames(game.weapon == placed_weapon ? placed_frames + 1 : 0);  // (session 56, the rig's withheld shape)
    build_frame(wf, two_w > 0.001f);
    // (0.1.8: how long it has been in the hand, for its own shape: combat_weapon_mesh)
    if (wf.placed && game.weapon == placed_weapon) placed_frames++;
    else placed_frames = 0, placed_weapon = wf.placed ? game.weapon : -1, placed_at = now;
    shape_hand_frames(placed_frames);
    // The weapon's line as the controller holds it: the probes look along it for the world.
    reach_valid = false;
    if (wf.placed) {
        reach_from = wf.base;
        reach_to = frame_point(wf, wf.hold->tip);
        reach_valid = true;
    } else if (in_hand && game.weapon > 0 && view_mode == ViewMode::kFirstPerson && hands[mh].valid) {
        const WeaponInfo* w = info_of(game.weapon);
        Vec3 axis = weapon_axis(game.weapon, mh), line;
        if (two_hand_line(game.weapon, line)) axis = line;
        reach_from = body_shown[mh].position;
        reach_to = reach_from + axis * (w ? w->reach : 0.25f);
        reach_valid = true;
    }
    // Held back from a wall: the free part of the line the probes found (a frame late), at once when it goes in and
    // eased when it comes out.
    float want = 0;
    const float free_t = weapon_wall_free();
    if (reach_valid && free_t < 1.0f) want = (1.0f - free_t) * length(reach_to - reach_from);
    want = std::min(want, 0.6f);
    if (!reach_valid) want = 0;
    if (want > wall_back) wall_back = want;
    else wall_back += (want - wall_back) * ease_of(10.0f);
    const Vec3 back_dir = reach_valid ? normalized(reach_to - reach_from) : Vec3{};
    if (wall_back > 0.002f) {
        if (!wall_touching) {
            wall_touching = true;
            rt_log("VR: frame %d: %s held at a surface (%s)", rt_frame, weapon_name(game.weapon), weapon_wall_line());
            // Its knock on the surface where its line met it (louder the faster it came: detail, cm a second); 0.1.7:
            // not again within 0.4 s (a weapon resting at a wall's edge, its line on and off it).
            static double knocked_at = -10.0;
            if (now - knocked_at > 0.4) {
                knocked_at = now;
                hand_sound(kSoundWeaponWall, world_point(reach_valid ? lerp(reach_from, reach_to, free_t)
                                                                     : hands[mh].grip.position),
                           (int)(hands[mh].speed * 100.0f));
            }
            // A swing into the wall: a thump.
            if (opt.haptic_surfaces && hands[mh].speed > 1.0f) {
                buzz(mh, std::min(0.9f, 0.45f + hands[mh].speed * 0.12f), 0.06f, 80.0f);
                if (hands[oh].on_foregrip) buzz(oh, 0.5f, 0.05f, 80.0f);
            }
        }
        if (opt.haptic_surfaces) {
            buzz(mh, std::clamp(0.08f + wall_back * 3.0f, 0.08f, 0.6f), frame_dt() * 1.5f, 140.0f);
            if (hands[oh].on_foregrip) buzz(oh, std::clamp(0.05f + wall_back * 2.0f, 0.05f, 0.4f), frame_dt() * 1.5f, 140.0f);
        }
    } else if (wall_touching && wall_back < 0.001f) {
        wall_touching = false;
    }
    const Vec3 held = back_dir * -wall_back;
    if (!wf.placed) {
        // A weapon whose hold is not measured stays in her animated hand: the hand itself is held back.
        if (reach_valid) hands[mh].shown.position = hands[mh].shown.position + held;
        reach_pull = Vec3{}, reach_pulled = false;
        return;
    }
    wf.base = wf.base + held;
    const Hold& hd = *wf.hold;
    const float mxm = mh == kLeft ? -1.0f : 1.0f;
    // The main hand round the grip: its fist's centre on the palm point, its rod along the grip, its palm on the
    // grip's side (the right hand's on the right, the left hand's on the left).
    const Vec3 right_t = rotate(wf.turn, Vec3{1, 0, 0});
    // The game's own gripping hand: her hand bone where the game holds the weapon against it (the bone's place in the
    // weapon moved with the weapon: the recoil, a wall, the player's adjustments).
    auto native_pose = [&](int h, const NativeGrip& ng, Vec3 shift, Pose& out) {
        Vec3 axes[3];
        for (int i = 0; i < 3; i++) axes[i] = frame_dir(wf, ng.ax[i]);
        return ik_pose_for_hand_bone(h, axes, frame_point(wf, ng.o + shift), out);
    };
    Pose np;
    const NativeGrip* nm = native_of(wf.profile, mh);
    // (0.1.8: at its fitted place, main_fit; the game's own rigid hand on a melee weapon as before)
    if (main_hand_pose(wf, mh, main_fit(wf.profile, mh), np)) {
        hands[mh].shown = np;
        if (nm && !finger_drawn(wf.profile)) native_shown[mh] = native_group_of(wf.profile, mh);
    } else hands[mh].shown = hand_round(mh, wf.base, frame_dir(wf, hd.rod), right_t * -mxm);
    hand_role[mh] = 1;
    // 0.1.8 (owner message 146): Hold weapons anywhere: the other hand took hold away from the natural grip this frame
    // (update_two_hand): its hold on the part there, laid on it against the main hand as just posed. Should none fit
    // (a knuckle in the weapon even 6 cm out), the hand stays as it took hold, its fingers closing on what they meet.
    if (anywhere_ask.on) {
        anywhere_ask.on = false;
        SurfaceHold s;
        if (surface_hold_at(wf, oh, anywhere_ask.spot, anywhere_ask.rod, anywhere_ask.palm, 0.07f / wf.scale, s)) {
            anywhere_hold = s;
            rt_log("VR: frame %d: the %s hand took hold of %s away from its second grip: its fist at %.1f %.1f %.1f "
                   "along %.2f %.2f %.2f, its palm toward %.2f %.2f %.2f (model; it took hold at %.1f %.1f %.1f)",
                   rt_frame, oh == kLeft ? "left" : "right", weapon_name(game.weapon), s.at.x, s.at.y, s.at.z, s.rod.x,
                   s.rod.y, s.rod.z, s.palm.x, s.palm.y, s.palm.z, anywhere_ask.spot.x, anywhere_ask.spot.y,
                   anywhere_ask.spot.z);
        } else {
            anywhere_hold = SurfaceHold{};
            anywhere_hold.on = true;
            anywhere_hold.profile = wf.profile;
            anywhere_hold.at = anywhere_ask.spot;
            anywhere_hold.rod = anywhere_ask.rod;
            anywhere_hold.palm = anywhere_ask.palm;
            rt_log("VR: frame %d: the %s hand took hold of %s away from its second grip, where it is (no part there to "
                   "lay its palm on)", rt_frame, oh == kLeft ? "left" : "right", weapon_name(game.weapon));
        }
    }
    if (!hands[oh].on_foregrip && two_w <= 0.001f) anywhere_hold.on = false;
    resolve_moved_hold(wf, oh);
    // The other hand on the second grip: there, posed as that grip is held (the game's own left hand on it, else her
    // finger hand round it, mirrored for the left hand's).
    // Taking and letting go eased (two_w): the hand from its controller's place onto the grip and back.
    const bool two = two_w > 0.001f && hd.second && hands[oh].valid;
    Pose on;
    bool native_on = false, fit_known = false;
    Pose on_fit;  // (session 58: the other hand at its fitted hold before its turn on the grip, second_turned)
    Vec3 pull_want{};
    float past = 0;
    // (a take that goes onto the grip at once for the rest of that take: below, by its grip past her arm's reach, and
    // where the hand's pose is eased, by her palm in the weapon)
    static bool took_at_once = false;
    if (!two || !hands[oh].on_foregrip) took_at_once = false;
    // 0.1.11 (owner 193, a player's headset video: her hand beside the gun; that player's log: the right controller past
    // her arm's reach over 200 times, the rig's never): with her main hand's bone on its grip past her arm's reach from her
    // shoulder (the arm as last solved), her hand stayed at the arm's end and the weapon at the controller, apart. The
    // weapon is held back toward her shoulder by what the arm lacks (at once, at most 40 cm), as the other hand's second
    // grip is below, so her hand never leaves its grip; the aim stays the controller's.
    Vec3 main_pull{};
    float main_past = 0;
    {
        Vec3 axes[3], bone, shoulder;
        float reach = 0;
        if (ik_hand_bone_for_pose(mh, hands[mh].shown, axes, bone) && ik_arm_reach(mh, shoulder, reach)) {
            const Vec3 to = bone - shoulder;
            const float d = length(to), fit = reach - 0.01f;
            if (d > fit && d > 0.05f) {
                main_past = d - fit;
                Vec3 back = to * ((fit - d) / d);
                const float n = length(back);
                if (n > kMainReachPullMax) back = back * (kMainReachPullMax / n);
                main_pull = back;
            }
        }
        static bool main_pulled = false;
        static int main_told = 0;
        const bool now_pulled = main_past > 0.005f;
        if (now_pulled != main_pulled && main_told < 40) {
            main_told++;
            if (now_pulled)
                rt_log("VR: frame %d: %s held back toward her: the %s hand on its grip %.1f cm past her arm's reach "
                       "(held %.1f cm back; her hand stays on it)", rt_frame, weapon_name(game.weapon),
                       mh == kLeft ? "left" : "right", main_past * 100.0f, length(main_pull) * 100.0f);
            else
                rt_log("VR: frame %d: %s back at the controller (its grip within her reach)", rt_frame,
                       weapon_name(game.weapon));
        }
        main_pulled = now_pulled;
    }
    if (two) {
        const NativeGrip* no = mh == kRight && !finger_drawn(wf.profile) ? native_of(wf.profile, oh) : nullptr;
        const float pump = reload_pump_back();
        // (0.1.7, owner message 124: the game's own other hand follows the player's two-hand grip spot too)
        // 0.1.8: where it took hold (Hold weapons anywhere) or at its moved spot: her finger hand wrapping the part there;
        // else at the natural grip, at its fitted place (second_fit).
        if (const SurfaceHold* sh = other_surface(wf)) {
            Vec3 at = sh->at;
            if (pump > 0) at = at - wf.fwd * (pump * kUnitsPerMetre);
            on = hand_round(oh, frame_point(wf, at), frame_dir(wf, sh->rod), frame_dir(wf, sh->palm));
        } else if (no && native_pose(oh, *no, wf.fwd * -(pump * kUnitsPerMetre) + second_offset(wf) + second_nudge(wf.profile), np))
            on = np, native_on = true;
        else {  // (0.1.12, session 49: turned on its grip as far as its wrist needs, second_turned)
            on_fit = second_hand_pose(wf, oh, second_fit(wf.profile));
            on = second_turned(wf, oh, on_fit);
            fit_known = true;
        }
        // Her other hand's bone on the grip past her arm's reach from her shoulder (the arm as last solved): the weapon
        // and both hands held back toward that shoulder by what the arm lacks (at most 20 cm), in with the take, so the
        // hand closes on the grip instead of staying at the arm's end beside it.
        Vec3 axes[3], bone, shoulder;
        float reach = 0;
        // (session 52: where the hand would hold the grip before the weapon is held back, for her collar to reach
        // toward when it is past her reach: sh3vr_ik.cpp arm_to)
        if (hands[oh].on_foregrip) ik_reach_want(oh, Pose{on.position + main_pull, on.orientation});
        // Session 52 (owners 222-224, the brief's section 6: "Sliding secondary grips where mechanically appropriate",
        // "Correct handling of moving weapon components, including the shotgun pump"): her other hand on a pump past her
        // arm's reach (after her collar's own reach, above) slides back along the pump toward her, as far as the pump
        // has room: the part the second grip is on (its capsule nearest the grip's point, kShapes), her fist's centre
        // kept 1.5 cm in from the pump's rear end (the game's own fist rides it 1.7 cm in) and a fist's width (8.5 cm)
        // from her main fist. In vr1086 (build 356) the shotgun's pump stayed 9.6 to 15.0 cm past her reach with her
        // collar turned; a hand slid further, onto the receiver, would leave the pump as the player works it. Along the
        // pump's own line her palm keeps its distance from it. The slide is eased; letting go it eases back.
        {
            static float slide_drawn = 0;
            static Vec3 slide_u{};  // (model units: along the part toward the muzzle)
            static int slide_profile = -1, slide_told = 0, slide_last = -100;
            if (slide_profile != wf.profile) slide_drawn = 0, slide_u = Vec3{}, slide_profile = wf.profile;
            float slide_want = 0, slide_room = 0, slide_need = 0;
            Vec3 axes_s[3], bone_s, shoulder_s;
            float reach_s = 0;
            if (hands[oh].on_foregrip && !native_on && !other_surface(wf) && reload_second_is_pump() && wf.shape &&
                wf.shape->n > 0 && ik_hand_bone_for_pose(oh, on, axes_s, bone_s) &&
                ik_arm_reach(oh, shoulder_s, reach_s)) {
                const Vec3 sp = second_point(wf);
                int part = -1;
                float part_d = 1e9f;
                for (int i = 0; i < wf.shape->n; i++) {
                    const Cap& c = wf.shape->c[i];
                    const float d = seg_seg(sp, sp, c.a, c.b) - c.r;
                    if (d < part_d) part_d = d, part = i;
                }
                if (part >= 0 && part_d * wf.scale < 0.03f) {
                    const Cap& c = wf.shape->c[part];
                    const float len = length(c.b - c.a);
                    if (len > 1e-3f) {
                        Vec3 u = (c.b - c.a) * (1.0f / len);
                        if (dot(u, wf.fwd) < 0) u = u * -1.0f;
                        const float rear = std::min(dot(c.a, u), dot(c.b, u));
                        const float per_m = 1.0f / std::max(wf.scale, 1e-6f);
                        // Session 58 (vr1522, build 405: the shotgun's pump hand turned on its grip -20 degrees round
                        // it and 25 across its palm, slid back its whole 4.5 cm, its palm 5.3 mm into the receiver,
                        // where build 392's, slid as far at its fitted hold, stayed 0.4 mm off): the room kept behind
                        // her fist is the fitted hold's; a turn on the grip swings her hand further back along the pump
                        // (its knuckles and heel, body_palm_points), and the slide keeps that much more
                        float swung = 0.0f;
                        if (fit_known) {
                            Vec3 pa[18], pb[18];
                            const int na = body_palm_points(oh, on_fit, pa), nb = body_palm_points(oh, on, pb);
                            float ba = 1e9f, bb = 1e9f;
                            for (int k = 0; k < na; k++) ba = std::min(ba, dot(model_of(wf, pa[k]), u));
                            for (int k = 0; k < nb; k++) bb = std::min(bb, dot(model_of(wf, pb[k]), u));
                            if (na > 0 && nb > 0) swung = std::max(0.0f, ba - bb);
                        }
                        const float to_rear = dot(sp, u) - rear - 0.015f * per_m - swung,
                                    to_main = dot(sp - wf.palm, u) - 0.085f * per_m;
                        slide_room = std::max(0.0f, std::min(to_rear, to_main)) * wf.scale;
                        slide_u = u;
                        const Vec3 ut = frame_dir(wf, u), d = bone_s + main_pull - shoulder_s;
                        const float fit = reach_s - 0.01f, dl = length(d);
                        if (dl > fit) {
                            const float du = dot(d, ut), disc = du * du - dl * dl + fit * fit;
                            slide_need = disc >= 0 ? du - std::sqrt(disc) : du;
                            slide_want = std::clamp(slide_need, 0.0f, slide_room);
                        }
                    }
                }
            }
            slide_drawn += (slide_want - slide_drawn) * ease_of(12.0f);
            if (slide_drawn < 0.0005f && slide_want <= 0) slide_drawn = 0;
            if (slide_drawn > 0 && length(slide_u) > 0.5f) {
                on.position = on.position - frame_dir(wf, slide_u) * slide_drawn;
                if (slide_want > 0.005f && slide_told < 30 && rt_frame - slide_last > 60) {
                    slide_told++, slide_last = rt_frame;
                    rt_log("VR: frame %d: the %s hand slid back along %s's pump %.1f cm (eased, at %.1f) toward her: its "
                           "grip %.1f cm past her arm's reach, the pump's room %.1f cm", rt_frame,
                           oh == kLeft ? "left" : "right", weapon_name(game.weapon), slide_want * 100.0f,
                           slide_drawn * 100.0f, slide_need * 100.0f, slide_room * 100.0f);
                }
            }
        }
        // (only while the grip is held: letting go, the weapon turns back to the main hand's aim, its grip away from
        // the other hand: vr196's short pulls on the let-go)
        if (hands[oh].on_foregrip && ik_hand_bone_for_pose(oh, on, axes, bone) && ik_arm_reach(oh, shoulder, reach)) {
            const Vec3 to = bone + main_pull - shoulder;  // (0.1.11: after the main hand's own hold back, above)
            const float d = length(to), fit = reach - 0.01f;
            if (d > fit && d > 0.05f) {
                past = d - fit;
                // Session 52: the least the weapon is moved for her hand to reach its grip (both hands move with it):
                // straight back toward her shoulder by what her arm lacks, as 0.1.11 held it, unless that brings her
                // main hand's grip nearer her eyes than at the controller, or 30 cm, the nearer of the two. Held straight
                // back up to 20 cm (vr1086, build 356) her main hand came so near her eyes that her main elbow found
                // almost no place clear of them, bent 127 degrees, and her main wrist folded 88 to 118 degrees, 314 to
                // 440% of its range (0.1.11's bent 70 to 91); held back no nearer them (vr1088 and vr1089, build 357)
                // her main wrist bent 39 to 63 degrees, but her pump hand stayed 3 to 17 cm short of the pump. So the
                // weapon goes round her eyes instead: to the place nearest the controllers where her arm reaches the
                // grip and her main hand is no nearer her eyes, on the circle where her reach round her shoulder meets
                // that distance round her eyes (or the eyes' sphere's own nearest point, if her arm reaches it).
                Vec3 back = to * ((fit - d) / d);
                {
                    const Vec3 eye = fi.head.position, mo = hands[mh].shown.position + main_pull;
                    const float d0 = length(hands[mh].shown.position - eye), lim = std::min(d0, kMainEyesNear);
                    // the weapon's move P: her reach |P - A| <= fit (A = -to), her eyes |P - B| >= lim (B = eye - mo)
                    const Vec3 A = to * -1.0f, B = eye - mo;
                    if (length(back - B) < lim) {
                        Vec3 best{};
                        float best_n = 1e9f;
                        const Vec3 ab = B - A;
                        const float dd = length(ab);
                        if (dd > 1e-5f && dd < fit + lim && dd > std::fabs(fit - lim)) {
                            const Vec3 nrm = ab * (1.0f / dd);
                            const float x = (dd * dd + fit * fit - lim * lim) / (2.0f * dd);
                            const Vec3 c = A + nrm * x;
                            const float rho = std::sqrt(std::max(0.0f, fit * fit - x * x));
                            Vec3 w = c * -1.0f;
                            w = w - nrm * dot(w, nrm);
                            const float wl = length(w);
                            // (the controllers' place on the circle's axis, every point of it as near: one taken)
                            Vec3 wd = wl > 1e-6f ? w * (1.0f / wl) : cross(nrm, Vec3{0, 1, 0});
                            if (length(wd) < 1e-3f) wd = cross(nrm, Vec3{1, 0, 0});
                            const Vec3 p = c + normalized(wd) * rho;
                            if (length(p) < best_n) best = p, best_n = length(p);
                        }
                        const float bl = length(B);
                        if (bl > 1e-5f) {
                            const Vec3 q = B * ((bl - lim) / bl);  // (the eyes' sphere's point nearest the controllers)
                            if (length(q - A) <= fit && length(q) < best_n) best = q, best_n = length(q);
                        }
                        static int eyes_told = 0, eyes_last = -100;
                        const bool tell = eyes_told < 30 && rt_frame - eyes_last > 60;
                        if (tell) eyes_told++, eyes_last = rt_frame;
                        if (best_n < 1e8f) {
                            if (tell)
                                rt_log("VR: frame %d: %s held %.1f cm round her eyes: straight back %.1f cm would bring her "
                                       "main hand's grip nearer them than %.0f cm (%.0f at the controller)", rt_frame,
                                       weapon_name(game.weapon), best_n * 100.0f, length(back) * 100.0f, lim * 100.0f,
                                       d0 * 100.0f);
                            back = best;
                        } else if (tell)
                            rt_log("VR: frame %d: %s held straight back %.1f cm: no place within her reach keeps her main "
                                   "hand's grip %.0f cm from her eyes", rt_frame, weapon_name(game.weapon),
                                   length(back) * 100.0f, lim * 100.0f);
                    }
                }
                const float n = length(back);
                if (n > kReachPullMax) {
                    back = back * (kReachPullMax / n);
                    // (session 52: a hold back at its most leaves her hand short of the grip by the rest; logged)
                    static int capped_told = 0, capped_last = -10;
                    if (capped_told < 20 && rt_frame - capped_last > 30) {
                        capped_told++, capped_last = rt_frame;
                        rt_log("VR: frame %d: %s held back toward her at its most (%.0f cm): the %s hand's second grip "
                               "%.1f cm past her arm's reach, so her hand stays %.1f cm short of it", rt_frame,
                               weapon_name(game.weapon), kReachPullMax * 100.0f, oh == kLeft ? "left" : "right",
                               past * 100.0f, (n - kReachPullMax) * 100.0f);
                    }
                }
                // Session 52: build 355 held the weapon back only as far as her main wrist then bent no further past its
                // range than at the controller (ik_wrist_for_pose); in its runs (vr1084) the shotgun drifted 1.6 to 9.8
                // cm back and forth with both controllers still (that wrist read from her arm as last solved, which the
                // hold back itself moves) and her other hand stayed 3.5 to 15.9 cm short of the pump: taken out. Her
                // collar reaches toward the grip first now (ik_reach_want, above), and on a pump her hand slides back
                // along it (above), so less is held back.
                // Session 57 (build 386's vr1286: the shotgun's pump taken at frame 8274 12.4 cm past her arm's reach,
                // the flamethrower's grip at 12673 8.2 cm past it): held back only by the take's share (two_w), her arm
                // fell short of the eased hand and her hand was drawn 7.5 to 9.5 cm short of it, her palm 15.6 mm in the
                // shotgun, out only 15 frames later. A take whose grip is past her reach goes onto the grip at once
                // (below), the weapon held back by all her arm lacks at once with it.
                if (two_w < 0.999f && !took_at_once) {
                    took_at_once = true;
                    static int reach_told = 0;
                    if (reach_told < 40) {
                        reach_told++;
                        rt_log("VR: frame %d: %s's second grip taken at once (eased %.2f): its grip %.1f cm past her arm's "
                               "reach, the weapon held back %.1f cm with it", rt_frame, weapon_name(game.weapon), two_w,
                               past * 100.0f, length(back) * 100.0f);
                    }
                }
                pull_want = back * (took_at_once ? 1.0f : two_w);
            }
        }
    }
    {
        const float a = length(pull_want), b = length(reach_pull);
        // 0.1.12 (owners 216-217: "Both hands must remain naturally attached to the weapon during movement and
        // rotation"; ROCK and godot-xr-tools hold the second hand on the weapon each frame): while the other hand holds
        // its grip the weapon is held back at once by what that arm lacks (pull_want comes in with the take's share,
        // two_w, so the take is still eased); eased over about 55 ms (18 a second) its hand stayed up to 5 cm off
        // its grip at the arm's end while the arms reached out at a metre a second. Letting go it still eases back.
        if (two && hands[oh].on_foregrip) reach_pull = pull_want;
        else reach_pull = lerp(reach_pull, pull_want, ease_of(a > b ? 18.0f : 10.0f));
        if (a < 1e-4f && length(reach_pull) < 0.001f) reach_pull = Vec3{};
        const bool pulling = length(reach_pull) > 0.005f;
        if (pulling && !reach_pulled)
            rt_log("VR: frame %d: %s held back toward her: the %s hand's second grip %.1f cm past her arm's reach "
                   "(held %.1f cm back)", rt_frame, weapon_name(game.weapon), oh == kLeft ? "left" : "right",
                   past * 100.0f, a * 100.0f);
        else if (!pulling && reach_pulled)
            rt_log("VR: frame %d: %s back at the controllers (its second grip within her reach)", rt_frame,
                   weapon_name(game.weapon));
        reach_pulled = pulling;
        const Vec3 all = reach_pull + main_pull;  // (0.1.11: the main hand's hold back too, at once)
        if (length(all) > 0) {
            wf.base = wf.base + all;
            hands[mh].shown.position = hands[mh].shown.position + all;
            on.position = on.position + all;
        }
    }
    // Session 56 (build 386's vr1286, the submachine gun's second grip taken at frame 8874 with the controller on the
    // grip, 0.0 cm from it, but turned as the player's hand was: the hand eased round onto its turn on the grip, her palm
    // 14.3 mm in the gun at first, out only 10 frames later): a hand taking hold goes onto the grip at once where its
    // eased pose would put her palm or the skin round her knuckles in the weapon (body_grip_palm_clear, her fingers as
    // drawn) and her whole hand on the grip would lie clearer (body_grip_hand_clear, as the grip is drawn), and stays
    // on it for the rest of that take; elsewhere it eases on as before. Letting go eases off as before. (Session 57: a
    // take with its grip past her arm's reach goes on at once too, above.)
    // Session 59 (build 412's vr1548, the left-handed beam saber's other hand taking the hilt: eased round onto its turn
    // there, her thumb as its grasp laid it and the skin round its root 12 to 18 mm in the hilt for 6 frames, her palm
    // with them up to 11.6; the test above poses her thumb straight along her palm and read none of it, and her whole
    // hand on the grip, read against her main hand too, may lie no clearer by that reading than her palm eased): her hand
    // is read as it will be drawn there as well (body_drawn_hand_clear: its fingers and thumb as drawn last frame), each
    // reading against the same reading of it on the grip, and a hand found in the weapon as drawn while it eased (the
    // frame before, body_easing_drawn_clear, its thumb as the grasp laid it) goes on at once.
    two_at_once = false;
    if (two) {
        if (two_w >= 0.999f || took_at_once) hands[oh].shown = on;
        else {
            const Pose from = hands[oh].shown;
            hands[oh].shown = Pose{lerp(from.position, on.position, two_w), q_mix(from.orientation, on.orientation, two_w)};
            if (hands[oh].on_foregrip && weapon_mesh_on()) {
                const float eased = body_grip_palm_clear(oh, hands[oh].shown, hands[oh].curl);
                const float drawn = body_drawn_hand_clear(oh, hands[oh].shown);
                const float late = body_easing_drawn_clear(oh);
                const float held = eased < -0.0005f || drawn < -0.0005f ? body_grip_hand_clear(oh, on) : 1e9f;
                const float held_palm = eased < -0.0005f ? body_grip_palm_clear(oh, on, hands[oh].curl) : 1e9f;
                const float held_drawn = drawn < -0.0005f ? body_drawn_hand_clear(oh, on) : 1e9f;
                const bool palm_in = eased < -0.0005f && (held > eased || held_palm > eased + 0.0005f);
                const bool drawn_in = drawn < -0.0005f && (held > drawn || held_drawn > drawn + 0.0005f);
                const bool late_in = late < -0.0005f;
                if (palm_in || drawn_in || late_in) {
                    took_at_once = true;
                    hands[oh].shown = on;
                    static int told = 0;
                    if (told < 40) {
                        told++;
                        auto mm = [](float v) { return v > 1e8f ? 99.9f : v * 1000.0f; };
                        rt_log("VR: frame %d: %s's second grip taken at once (eased %.2f, her palm or knuckles would be %.1f mm "
                               "off it, her hand as drawn %.1f, as drawn the frame before %.1f; on the grip her hand %.1f mm "
                               "off, her palm %.1f, as drawn %.1f; by %s)", rt_frame, weapon_name(game.weapon), two_w,
                               mm(eased), mm(drawn), mm(late), mm(held), mm(held_palm), mm(held_drawn),
                               palm_in ? "her palm" : drawn_in ? "her hand as drawn" : "her hand as drawn the frame before");
                    }
                }
            }
        }
        two_at_once = took_at_once && hands[oh].on_foregrip;
        if (native_on && two_w >= 0.5f && !finger_drawn(wf.profile)) native_shown[oh] = native_group_of(wf.profile, oh);
        if (hands[oh].on_foregrip || two_w >= 0.5f) hand_role[oh] = 2;
        // The rig's record (session 13, the owner: "be sure two hand grip works/looks smoothly on all guns/weapons"):
        // each frame of a take or a let-go, how far along the ease is; once a take settles, how the hand is turned on
        // the grip against the weapon (tracking: x right, y up, z back).
        static int eased_lines = 0, settled_for = -1;
        if (two_w < 0.999f && eased_lines < 300) {
            eased_lines++;
            rt_log("VR: frame %d: %s's second grip %s, eased %.2f: the hand %.1f cm from the grip, %.1f from the "
                   "controller", rt_frame, weapon_name(game.weapon), hands[oh].on_foregrip ? "taken" : "let go", two_w,
                   length(hands[oh].shown.position - on.position) * 100.0f,
                   length(hands[oh].shown.position - body_shown[oh].position) * 100.0f);
        }
        if (two_w >= 0.999f && settled_for != game.weapon) {
            settled_for = game.weapon;
            const float px = oh == kLeft ? 1.0f : -1.0f;
            const Vec3 palm = rotate(on.orientation, Vec3{px, 0, 0}), rod = rotate(on.orientation, Vec3{0, 0, -1});
            const Vec3 cpalm = rotate(hands[oh].grip.orientation, Vec3{px, 0, 0});
            const Vec3 up = rotate(wf.turn, Vec3{0, 1, 0}), fwd = rotate(wf.turn, Vec3{0, 0, -1});
            rt_log("VR: frame %d: %s's second grip held (%s): the palm toward %.2f %.2f %.2f, the fist along %.2f %.2f "
                   "%.2f (little finger to thumb); the weapon's top %.2f %.2f %.2f, forward %.2f %.2f %.2f; the "
                   "controller's palm toward %.2f %.2f %.2f", rt_frame, weapon_name(game.weapon),
                   native_on ? "the game's own hand" : other_surface(wf) ? "her finger hand where it took hold"
                                                                         : "her finger hand", palm.x, palm.y, palm.z, rod.x, rod.y, rod.z,
                   up.x, up.y, up.z, fwd.x, fwd.y, fwd.z, cpalm.x, cpalm.y, cpalm.z);
        }
        if (!hands[oh].on_foregrip) settled_for = -1;  // letting go: the next take is logged again
    }
    // The slide or the cocking knob in the other hand (LIST 46): the hand stays on it as it moves. A part it holds,
    // lined up with the well: the hand guided with it onto the well's line (its fingers stay on the part).
    Pose on_part;
    if (reload_hand_spot(oh, on_part)) {
        hands[oh].shown = on_part;
        native_shown[oh] = -1;
        if (reload_held_part(oh) < 0) hand_role[oh] = 3;
    }
    // 0.1.12 (owner 207's brief, section 9) the rig's grip debug view: the weapon's frame at its palm point (white;
    // its right red, its top green, 8 cm, its barrel or blade blue, 15 cm), its tip (red), the second grip's point
    // (blue), and where each hand is put (yellow the main hand's, cyan the other's)
    if (grip_debug()) {
        if (wf.placed) {
            const Vec3 o = wf.base;
            grip_debug_dot(o, 0xffffff);
            grip_debug_line(o, o + rotate(wf.turn, {0.08f, 0, 0}), 0xff3030);
            grip_debug_line(o, o + rotate(wf.turn, {0, 0.08f, 0}), 0x30ff30);
            grip_debug_line(o, o + rotate(wf.turn, {0, 0, -0.15f}), 0x3060ff);
            grip_debug_dot(frame_point(wf, wf.hold->tip), 0xff3030);
            if (wf.hold->second) grip_debug_dot(frame_point(wf, second_point(wf)), 0x3060ff);
        }
        if (hands[mh].valid) grip_debug_dot(hands[mh].shown.position, 0xffd000);
        if (hands[oh].valid) grip_debug_dot(hands[oh].shown.position, 0x00e0ff);
        // Session 45 (the brief's section 9: the collision proxies): the weapon's capsules (shape_caps: its parts as
        // her fingers and the probes take them; where its measured shape is loaded, sh3vr_shape.cpp, that is what her
        // fingers stop on, not drawn here), dark red with a dot at each end; each hand's palm and finger capsules as
        // drawn (body_hand_capsules: what the other hand's fingers keep out of), grey
        if (wf.placed) {
            Cap caps[kCapMax];
            const int nc = shape_caps(wf, caps);
            for (int i = 0; i < nc; i++) {
                const Vec3 a = frame_point(wf, caps[i].a), b = frame_point(wf, caps[i].b);
                grip_debug_line(a, b, 0xa02020);
                grip_debug_dot(a, 0xa02020);
                grip_debug_dot(b, 0xa02020);
            }
        }
        for (int h = 0; h < 2; h++) {
            Vec3 ha[18], hb[18];
            float hr[18];
            const int nh = body_hand_capsules(h, ha, hb, hr, 18);
            for (int i = 0; i < nh; i++) grip_debug_line(ha[i], hb[i], 0x808080);
        }
    }
    fit_step();  // (the PC rig's grip fit, SH3_GRIP_FIT=1; nothing otherwise)
}

void request_equip(int slot) {
    if (game.weapon > 0 && slot == base_slot(game.weapon)) {
        in_hand = true;
        rt_log("VR: %s drawn from the holster", weapon_name(slot));
        return;
    }
    pending_equip = slot;
    awaiting_draw = slot;
    awaiting_until = now + 4.0;  // the game loads its model over a few frames (sh3.c swap_step)
    rt_log("VR: %s drawn from the holster: the game is asked to equip it", weapon_name(slot));
}

// ---------------------------------------------------------------- per frame

void update_body_yaw() {
    const float head = tracking_yaw(fi.head.orientation);
    if (!body_yaw_set) {
        body_yaw = head;
        body_yaw_set = true;
    }
    const float d = wrap(head - body_yaw);
    // The body follows the head lazily: at once past 70 degrees, slowly within.
    if (std::fabs(d) > 1.2f) body_yaw = wrap(head - (d > 0 ? 1.2f : -1.2f));
    else body_yaw = wrap(body_yaw + d * std::min(1.0f, 1.5f * frame_dt()));
}

void track_weapon() {
    const int w = game.weapon;
    if (w != last_weapon) {
        // A new weapon: in the hand (the inventory equipped it, or a holster drew it).
        in_hand = w >= 0;
        if (w >= 0) rt_log("VR: weapon %d (%s) in the hand", w, weapon_name(w));
        // "Buzz on weapon change" (LIST 44): a weapon taken, changed or put away, after the first one seen.
        static bool seen = false;
        if (seen && opt.haptic_weapon_change) buzz(main_hand(), w >= 0 ? 0.35f : 0.2f, 0.05f, 140.0f);
        seen = true;
        last_weapon = w;
        kick = 0;
    }
    if (awaiting_draw >= 0 && (game.weapon == awaiting_draw || now > awaiting_until)) {
        if (game.weapon != awaiting_draw) rt_log("VR: the game did not equip %s", weapon_name(awaiting_draw));
        else in_hand = true;
        awaiting_draw = -1;
    }
    if (!opt.holsters && w >= 0) in_hand = true;
    // Each holster gives back the weapon last put there; one still empty takes the first of its kind the player owns,
    // in the inventory's order (a weapon taken away by the story leaves its holster empty again).
    if (game.weapons_owned != last_owned) {
        for (HolsterState& hst : holsters)
            if (hst.content >= 0 && !owned(hst.content)) hst.content = -1;
        for (int s : kInventoryOrder) {
            const int h = holster_of(s);
            if (h >= 0 && owned(s) && holsters[h].content < 0) {
                holsters[h].content = s;
                rt_log("VR: the %s holster holds %s (weapon %d)", holster_name(h), weapon_name(s), s);
            }
        }
        last_owned = game.weapons_owned;
    }
    const int mh = main_hand();
    hands[mh].holding_weapon = in_hand && w >= 0 && view_mode == ViewMode::kFirstPerson;
    hands[off_hand()].holding_weapon = false;
}

void update_holsters() {
    for (int h = 0; h < 2; h++) {
        const float g = h == kLeft ? fi.controls.left_grip : fi.controls.right_grip;
        const bool down = g > 0.6f && prev_grip_value[h] <= 0.6f, up = g < 0.4f && prev_grip_value[h] >= 0.4f;
        prev_grip_value[h] = g;
        if (down) grip_held[h] = true, stowing[h] = false;
        const HandState& s = hands[h];
        const bool is_main = h == main_hand();
        if (light_hand == h) {
            // The flashlight goes back on her chest when the hand lets go (anywhere: it is never lost), when the hand
            // is lost or play stops, or when the game puts a weapon in this hand.
            const bool weapon_here = is_main && in_hand && game.weapon > 0;
            if (up || g < 0.4f || !s.valid || !in_play() || view_mode != ViewMode::kFirstPerson || weapon_here) {
                light_hand = -1;
                light_trigger_down = false;
                if (s.valid) hand_sound(kSoundLightPocket, world_point(holster_place(kLightPocket)), 0);
                buzz(h, 0.3f, 0.03f);
                rt_log("VR: the flashlight back on her chest (the %s hand %s)", h == kLeft ? "left" : "right",
                       weapon_here ? "took a weapon" : up || g < 0.4f ? "let go" : "lost");
            }
            if (up) grip_held[h] = false, stowing[h] = false;
            continue;  // the hand holding it reaches no holster
        }
        if (!s.valid || !in_play()) {
            if (up) grip_held[h] = false, stowing[h] = false;
            continue;
        }
        int near_h = -1;
        float best = 1e9f;
        for (int k = 0; k < kHolsterCount; k++) {
            if (!holster_on(k)) continue;
            // Weapons from the main hand; the pouch and the light pocket from either; the ammo pouch from the off hand
            // (the main hand holds the gun), the shoulder ammo pocket too (0.1.18).
            if (!is_main && k != kPouch && k != kLightPocket && k != kAmmo && k != kAmmoShoulder) continue;
            if (is_main && (k == kAmmo || k == kAmmoShoulder)) continue;
            const float d = length(s.grip.position - holster_place(k));
            const bool over = d < holster_radius(k);
            if (over && !holsters[k].hovered[h]) buzz(h, 0.22f, 0.02f, 180.0f);
            holsters[k].hovered[h] = over;
            if (over && d < best) best = d, near_h = k;
        }
        // 0.1.18 (issue 4: "Grabbing a fresh mag is difficult ... the ability to grab anywhere after ejecting a mag"):
        // "Grab magazines anywhere": with the magazine (battery) out, the off hand closing anywhere takes a new one,
        // except on the gun (within 12 cm of its line or its two-hand grip: that hand holds the gun, as before), on a
        // door or an item it can use, or at a pouch or pocket (each its own). Off to start (0.1.18, owner: the belt
        // and the shoulder by default, "grab anywhere a toggle still if wanted").
        if (down && near_h < 0 && !is_main && opt.mag_anywhere && view_mode == ViewMode::kFirstPerson &&
            reload_needs_part() && hover_event[h] < 0 && door_hold.hand != h) {
            bool on_gun = false;
            float off_gun = -1.0f;
            if (wf_one_hand.placed) {
                const Vec3 p = body_shown[h].position;
                const Vec3 tip = frame_point(wf_one_hand, wf_one_hand.hold->tip);
                off_gun = seg_seg(p, p, wf_one_hand.base, tip);
                on_gun = off_gun < 0.12f;
                if (wf_one_hand.hold->second) on_gun |= length(p - second_spot(wf_one_hand)) < 0.12f;
            }
            if (!on_gun && reload_take_from_pouch(h))
                rt_log("VR: frame %d: the %s hand took the new magazine where it closed (Grab magazines anywhere; %.0f cm "
                       "from the gun's line)", rt_frame, h == kLeft ? "left" : "right", off_gun * 100.0f);
        }
        if (down && near_h >= 0) {
            if (near_h == kAmmo || near_h == kAmmoShoulder) {
                if (near_h == kAmmoShoulder)
                    rt_log("VR: frame %d: the %s hand reached over its shoulder for ammo (%.1f cm from the pocket, "
                           "within %.0f)", rt_frame, h == kLeft ? "left" : "right", best * 100.0f,
                           holster_radius(kAmmoShoulder) * 100.0f);
                reload_take_from_pouch(h);  // a magazine, shell or battery (or a click: none to spare)
            } else if (near_h == kPouch) {
                pouch_frames = 4;  // the supplies (health drinks, ampoules): the game's own menu
                buzz(h, 0.3f, 0.03f);
                hand_sound(kSoundPouch, world_point(holster_place(kPouch)), 0);
            } else if (near_h == kLightPocket) {
                const bool free = !(is_main && in_hand && game.weapon > 0);
                if (free && light_hand < 0 && view_mode == ViewMode::kFirstPerson) {
                    light_hand = h;  // taken off her chest: held while the grip stays closed
                    light_trigger_down = (h == kLeft ? fi.controls.left_trigger : fi.controls.right_trigger) > 0.6f;
                    hand_sound(kSoundLightPocket, world_point(s.grip.position), 1);
                    buzz(h, 0.4f, 0.04f);
                    rt_log("VR: the flashlight taken off her chest by the %s hand (%.1f cm from the pocket, within %.0f)",
                           h == kLeft ? "left" : "right", best * 100.0f, holster_radius(kLightPocket) * 100.0f);
                } else {
                    light_frames = 4;  // a hand holding a weapon: the flashlight on or off where it is
                    buzz(h, 0.3f, 0.03f);
                }
            } else if (is_main) {
                const int c = holsters[near_h].content;
                if (in_hand && game.weapon > 0 && fits(near_h, game.weapon)) {
                    // Holding one of its kind: it goes in when the grip lets go (below).
                    stowing[h] = true;
                } else if (c > 0 && owned(c)) {
                    // The one held (if any) goes to its own holster (a gun to the gun holster, a melee weapon to
                    // the melee holster); the holster's comes out.
                    if (in_hand && game.weapon > 0 && holster_of(game.weapon) >= 0)
                        holsters[holster_of(game.weapon)].content = base_slot(game.weapon);
                    request_equip(c);
                    buzz(h, 0.45f, 0.04f);
                    hand_sound(kSoundHolsterDraw, world_point(holster_place(near_h)), c);
                } else rt_log("VR: the %s holster is empty", holster_name(near_h));
            }
        }
        if (up) {
            grip_held[h] = false;
            // Only a grip that closed with the weapon already in the hand puts it away: a grip held through a draw and
            // let go before the hand has left the holster keeps the weapon just drawn.
            const bool stow = stowing[h];
            stowing[h] = false;
            if (stow && is_main && in_hand && game.weapon > 0 && near_h >= 0 && fits(near_h, game.weapon)) {
                holsters[near_h].content = base_slot(game.weapon);
                in_hand = false;
                // An extra weapon's model is not known to VR, so it cannot be hidden in her hand: the game puts it
                // away itself (nothing equipped) and draws it again from the holster.
                if (!info_of(game.weapon)) pending_put_away = true;
                buzz(h, 0.35f, 0.04f);
                hand_sound(kSoundHolsterPut, world_point(holster_place(near_h)), game.weapon);
                rt_log("VR: %s put away (%s holster)", weapon_name(game.weapon), holster_name(near_h));
            }
        }
    }
}

struct Thresholds {
    float speed, travel, net, cooldown;
};
Thresholds thresholds(int what, bool as_asked = true) {
    // 0.1.3 (owner 84: "physical melee seems to sensitive. im just simply moving the knife arm gently/arm in general,
    // and melee animation/sound happens"): every swing asks more than 0.1.2's (knife 1.75 m/s, 0.14 m; stun gun 1.40,
    // 0.10; heavy 2.80, 0.30; gun 2.60, 0.26; a punch 2.20, 0.18), on top of the speeds now taken over the real time
    // between frames (motion_dt). A deliberate swing passes 3 m/s; a gentle move or a wave stays under 1.5.
    // Owner 89 ("melee should be fixed for eveyrthing, not just knife ofc"), vr258: the heavy weapons' 0.32 m of fast
    // travel let a 40 cm swing at 5.8 m/s (the pipe, katana, maul) miss by a hair, so a heavy weapon and a gun as a club
    // ask a shorter fast path; the speed (twice 0.1.2's in real time, never reached by a gentle or moderate move) is
    // what keeps an arm that only moves from swinging.
    // 0.1.8 (owner message 146: "make sure the melee isnt too senstiive off the bat either"; his 0.1.7 log counted a
    // knife swing at 2.88 m/s, a gun clubbing at 2.96 while it was only moved about): "Swing strength needed". Light is
    // 0.1.7's; Normal (to start) asks a fifth more speed (the knife 2.88 m/s, a punch or a gun 3.36, a heavy weapon
    // 3.60), so only a firm swing counts; Hard asks half as much again and a tenth more of the fast path. The fast path
    // is measured above the speed asked, so a higher speed already asks a longer firm stretch of the swing.
    Thresholds t;
    switch (what) {
    case kLight: t = {2.40f, 0.20f, 0.14f, 0.22f}; break;  // the knife
    case kStun: t = {2.00f, 0.14f, 0.10f, 0.30f}; break;   // a jab with the stun gun's prongs
    case kHeavy: t = {3.00f, 0.26f, 0.20f, 0.38f}; break;  // the steel pipe, katana, maul, beam saber
    case kGun: t = {2.80f, 0.24f, 0.18f, 0.45f}; break;    // a gun as a club
    default: t = {2.80f, 0.22f, 0.15f, 0.30f}; break;      // a punch
    }
    if (!as_asked) return t;  // (0.1.7's: a harder swing's damage stays measured from them, swing_speed_factor)
    if (opt.swing_needed == 1) t.speed *= 1.2f;
    else if (opt.swing_needed == 2) t.speed *= 1.5f, t.travel *= 1.1f;
    return t;
}

// The hand's weapon segment in the world (grip and tip, game units): a weapon placed by its hold from its palm point to
// its far end (where it is drawn, held back at a wall too); else along the hand by the weapon's reach (a fist's).
void segment(int hand, int slot, Vec3& grip_w, Vec3& tip_w, float& radius) {
    const HandState& s = hands[hand];
    const WeaponInfo* w = info_of(slot);
    radius = (w ? w->radius : 0.12f) * kUnitsPerMetre;
    if (hand == main_hand() && wf.placed && slot == game.weapon) {
        grip_w = world_point(wf.base);
        tip_w = world_point(frame_point(wf, wf.hold->tip));
        return;
    }
    Vec3 axis = weapon_axis(slot, hand);
    Vec3 line;
    if (two_hand_line(slot, line)) axis = line;
    const float reach = w ? w->reach : 0.12f;  // a fist
    grip_w = world_point(s.shown.position);
    tip_w = world_point(s.shown.position + axis * reach);
}

// The PC VR mod's ExtendMeleeWeaponSegment: the game's volume is a thin swept line, so the segment is lengthened by
// the weapon's radius at both ends (the blade's width reaches past the grip and the tip).
void extend_segment(float* grip, float* tip, float radius) {
    float d[3] = {tip[0] - grip[0], tip[1] - grip[1], tip[2] - grip[2]};
    const float n = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!(n > 1e-3f) || !(radius > 0)) return;
    for (int i = 0; i < 3; i++) {
        d[i] *= radius / n;
        grip[i] -= d[i];
        tip[i] += d[i];
    }
}
void extend_hit(Sh3VrHit& h) {
    extend_segment(h.prev_grip, h.prev_tip, h.radius);
    extend_segment(h.cur_grip, h.cur_tip, h.radius);
}

// A hit volume VR adds at the battle step's start (the attack learned for learned_slot). `hand` >= 0: one of a
// swing's sweeps (owner 65), kept with its way to tell its hit.
bool queue_extra(int learned_slot, const Vec3& pg, const Vec3& pt, const Vec3& cg, const Vec3& ct, float radius,
                 int hand = -1, int slot = -1, int what = 0, float speed = 0) {
    if (n_extra >= 4 || learned_slot < 0 || learned[learned_slot].id < 0) return false;
    Sh3VrHit& h = extra[n_extra++];
    h.kind = learned[learned_slot].kind;
    h.battle_id = learned[learned_slot].id;
    const Vec3 v[4] = {pg, pt, cg, ct};
    float* dst[4] = {h.prev_grip, h.prev_tip, h.cur_grip, h.cur_tip};
    for (int i = 0; i < 4; i++) dst[i][0] = v[i].x, dst[i][1] = v[i].y, dst[i][2] = v[i].z, dst[i][3] = 1.0f;
    h.radius = radius;
    extend_hit(h);
    if (hand >= 0) {
        Sweep& s = sweeps_sent[sweep_next];
        sweep_next = (sweep_next + 1) % 16;
        s.hand = hand, s.slot = slot, s.what = what, s.speed = speed, s.at = now;
        s.kind = h.kind, s.battle_id = h.battle_id;
        // as the game takes it: kind 2 (0x4B37AD) the tip's motion; 0.1.18, kind 3 (0x4B342A: a heavy weapon's sweep,
        // tested at sub-steps by 0x4B2700) the tip now from the grip before
        for (int i = 0; i < 3; i++) s.way[i] = h.cur_tip[i] - (h.kind == 3 ? h.prev_grip[i] : h.prev_tip[i]);
    }
    return true;
}

// The learned attack to borrow: punches the knife's (the weakest), clubs the pipe's; else the nearest known.
int borrow(bool club) {
    static const int kOrderClub[4] = {5, 7, 6, 4};
    static const int kOrderPunch[4] = {4, 5, 6, 7};
    const int* order = club ? kOrderClub : kOrderPunch;
    // 0.1.18: a slash-like attack (kind 2) first: the pipe's and the maul's are kind 3, which 0.1.17 then dropped, so
    // a gun as a club never hit once the pipe had been used (the katana's slash is as strong as the pipe's: 130)
    for (int i = 0; i < 4; i++)
        if (learned[order[i]].id >= 0 && learned[order[i]].kind == 2) return order[i];
    for (int i = 0; i < 4; i++)
        if (learned[order[i]].id >= 0) return order[i];
    return -1;
}

// The game's own attack for a swing of a melee weapon (its motion, its sound, her stamina; the stun gun's touch also
// its hit): the trigger pulses (sh3vr_actions), its hit volumes put where the weapon went (combat_melee_volume) unless
// the swing has already hit at contact (owner 65: then they are dropped).
void fire_game_attack(const Swing& sw, int slot, int what, const Vec3& g, const Vec3& tip, float radius) {
    pending.armed = true;
    pending.taken = false;
    pending.landed = sw.landed;
    pending.slot = slot;
    pending.until = now + (what == kHeavy ? 1.3 : 0.9);
    const Vec3 v[4] = {sw.start_grip_w, sw.start_tip_w, g, tip};
    float* dst[4] = {pending.prev_grip, pending.prev_tip, pending.cur_grip, pending.cur_tip};
    for (int i = 0; i < 4; i++) dst[i][0] = v[i].x, dst[i][1] = v[i].y, dst[i][2] = v[i].z;
    pending.radius = radius;
    if (what == kHeavy) {
        aim_pulse_until = now + 1.2;
        attack_from = now + 0.12;
        attack_until = now + 0.42;
        still_until = now + 1.2;
    } else {
        aim_pulse_until = now + 0.95;
        attack_from = now + 0.035;
        attack_until = now + 0.24;
    }
}

// What each hand swings this frame (the main hand its weapon, a gun as a club; an empty hand its fist), -1 none.
int swing_kind(int h, int& slot) {
    slot = -1;
    if (h == main_hand() && in_hand && game.weapon >= 0) {
        slot = game.weapon;
        const WeaponInfo* w = info_of(slot);
        if (!w) return -1;  // an extra weapon: the game's own attack (the trigger)
        if (w->kind == kGun && !opt.gun_club) return -1;
        return w->kind;
    }
    if (h != main_hand() && hands[h].on_foregrip) return -1;  // the other hand on the weapon swings with it
    return opt.punches ? kUnknown : -1;                       // a fist
}

void update_swings() {
    if (!opt.physical_melee || view_mode != ViewMode::kFirstPerson || !in_play() || !map_ready()) {
        for (Swing& s : swings) s.active = false, s.travel = 0, s.seg_valid = false;
        last_seg_valid = false;
        return;
    }
    if (!learned_loaded) load_learned();  // 0.1.18: the attacks known before the game queues one (contact hits)
    for (int h = 0; h < 2; h++) {
        const HandState& s = hands[h];
        Swing& sw = swings[h];
        int slot;
        const int what = s.valid ? swing_kind(h, slot) : -1;
        if (what < 0) {
            sw.active = false, sw.travel = 0, sw.seg_valid = false;
            continue;
        }
        // 0.1.18 (issue 4: "Melee with anything but the knife really sucks, and takes forever ... the object touching
        // the enemy without relying on any character animations to confirm the attack, As the pipe is useless"): a
        // heavy weapon's swing hits at contact with its own attack (the pipe's and the maul's are kind 3, which 0.1.17
        // never sent: they hit only once the game's own swing reached its volume, about a second after the arm's, and
        // held her still 1.2 s after each), and presses no attack of the game's (Heavy weapon swing animation off)
        const bool contact_only =
            what == kHeavy && !opt.heavy_swing_animation && slot >= 0 && slot < 20 && learned[slot].id >= 0;
        const bool game_attack = (what == kLight || what == kHeavy || what == kStun) && !contact_only;
        const Thresholds t = thresholds(what);
        Vec3 g_now, tip_now;
        float radius;
        segment(h, slot, g_now, tip_now, radius);
        if (s.speed <= t.speed * 0.25f) sw.armed = true;
        // 0.1.3 (owner 84): a swing begins at half its speed (0.1.2: 0.4), only the fast part of the path counts as
        // its travel (at 60% of the speed and over; 0.1.2 counted all of it from 40%, so a slow wave added up), over
        // the real time (motion_dt), and the speed must hold 25 ms (three frames at 120 Hz) before the swing counts.
        if (s.speed >= t.speed * 0.5f) {
            if (!sw.active) {
                sw.active = true;
                sw.start = s.grip.position;
                sw.travel = 0;
                sw.fast_for = 0;
                sw.fired = sw.landed = false;
                sw.sweeps = 0;
                sw.most_speed = sw.most_fast = sw.most_net = 0;
                sw.was_armed = sw.armed;
                // the path from where the weapon was the frame before the hand sped up
                sw.start_grip_w = sw.seg_valid ? sw.seg_grip : g_now;
                sw.start_tip_w = sw.seg_valid ? sw.seg_tip : tip_now;
            }
            if (s.speed >= t.speed * 0.6f) sw.travel = std::min(0.75f, sw.travel + s.speed * motion_dt());
            sw.fast_for = s.speed >= t.speed ? sw.fast_for + motion_dt() : 0.0f;
        } else {
            if (sw.active && !sw.fired && game_attack &&
                sw.most_speed >= t.speed && sw.most_fast >= 0.025f && sw.travel >= t.travel) {
                // 0.1.7 (owner 140): a swing fast and long enough that pressed no game attack, and why
                static int told = 0;
                if (told++ < 20)
                    rt_log("VR: frame %d: the %s %s's swing ended without the game's attack: armed %d (at its start %d), "
                           "%.2f s since the last (it asks %.2f), the most speed %.2f m/s held %.0f ms, the fast travel "
                           "%.2f m, %.2f m from its start (it asks %.2f), the game's attack still pressed %d%s", rt_frame,
                           h == kLeft ? "left" : "right", weapon_name(slot), sw.armed, sw.was_armed, now - sw.last,
                           slot == 7 ? 0.56f : t.cooldown, sw.most_speed, sw.most_fast * 1000.0f, sw.travel,
                           sw.most_net, t.net, pending.armed, told == 20 ? "; no more of these lines" : "");
            }
            if (sw.active && sw.sweeps > 0 && !sw.landed) {
                static int told = 0;  // the rig (no one to hit at the start): the sweeps a swing sent, met no one
                if (told++ < 30)
                    rt_log("VR: frame %d: the %s %s's swing sent %d sweeps (the hand's travel %.2f m), met no one",
                           rt_frame, h == kLeft ? "left" : "right", what == kUnknown ? "fist" : weapon_name(slot),
                           sw.sweeps, sw.travel);
            }
            sw.active = false;
            sw.travel = 0;
            sw.fast_for = 0;
        }
        const float net = sw.active ? length(s.grip.position - sw.start) : 0.0f;
        if (sw.active) {
            sw.most_speed = std::max(sw.most_speed, s.speed);
            sw.most_fast = std::max(sw.most_fast, sw.fast_for);
            sw.most_net = std::max(sw.most_net, net);
        }
        const float cooldown = slot == 7 ? 0.56f : t.cooldown;
        // The swing felt once it is a real one (the PC mod's speed, travel and distance): a melee weapon's swing
        // presses the game's own attack. A hit is not waited for: it comes at contact (below).
        const bool heavy_busy = what == kHeavy && !contact_only && (now < still_until || pending.armed);
        if (sw.armed && sw.active && !sw.fired && !heavy_busy && now - sw.last >= cooldown && s.speed >= t.speed &&
            sw.fast_for >= 0.025f && sw.travel >= t.travel && net >= t.net) {
            sw.armed = false;
            sw.fired = true;
            sw.last = now;
            {
                static int told = 0;  // 0.1.3: what a swing that counted was (the first 20), to set the thresholds by
                if (told++ < 20)
                    rt_log("VR: frame %d: the %s %s's swing counts: %.2f m/s (it asks %.2f), held %.0f ms, the fast "
                           "travel %.2f m (asks %.2f), %.2f m from its start (asks %.2f)%s", rt_frame,
                           h == kLeft ? "left" : "right", what == kUnknown ? "fist" : weapon_name(slot), s.speed,
                           t.speed, sw.fast_for * 1000.0f, sw.travel, t.travel, net, t.net,
                           game_attack ? ": the game's attack" : "");
            }
            buzz(h, what == kHeavy ? 0.65f : 0.45f, 0.06f);
            if (game_attack) fire_game_attack(sw, slot, what, g_now, tip_now, radius);
            else if (what == kUnknown) punches_thrown++;
            // 0.1.18: no game attack, so no swing sound of its: the weapon's own swish through the air
            if (contact_only && !sw.landed) hand_sound(kSoundSwing, tip_now, slot);
            if ((what == kGun || what == kUnknown) && borrow(what == kGun) < 0) {
                static bool told[2];
                if (!told[what == kGun]) {
                    told[what == kGun] = true;
                    rt_log("VR: %s: no melee attack seen yet to borrow (use a melee weapon once)",
                           what == kGun ? "a gun swung as a club" : "a punch");
                }
            }
        }
        // Owner 65 (session 14: "proper directional hit reactions based on when and where hand/weapon/melee weapon
        // makes impact"): while a swing is fast and has not hit, each frame the weapon's (or fist's) sweep since the
        // frame before goes to the game's battle step as that weapon's own attack (its id learned from the game's
        // queue; a fist the knife's, a gun as a club the pipe's). The game's own test (0x4B3260) finds whom it meets
        // that frame and its damage, knock-back and sound follow at once; the way it gives the hit's reaction is the
        // tip's motion that frame (0x4B37AD: cur tip - prev tip), so the reaction goes the way the weapon went where it
        // met. The first sweep that hits ends the swing's hits (combat_melee_landed). A slow touch sends nothing (80%
        // of the swing's speed, half its fast travel: 0.1.3). Kind 2 only (the way tells the sweep's hit); the stun gun's
        // touch (kind 3) stays the game's attack.
        int ls = -1;
        if (what == kGun || what == kUnknown) ls = borrow(what == kGun);
        else if (what != kStun && slot >= 0 && slot < 20 && learned[slot].id >= 0) ls = slot;
        // 0.1.18: a heavy weapon's own kind 3 too (contact_only: it is its only hit)
        if (ls >= 0 && learned[ls].kind != 2 && !(contact_only && ls == slot && learned[ls].kind == 3)) ls = -1;
        const bool heavy_recovering = what == kHeavy && !contact_only && now < still_until && !sw.fired;
        // 0.1.3 (owner 84): a sweep from 80% of the swing's speed and half its fast travel (0.1.2: 60% and a third, a
        // gentle move's), so a hand that only moves meets no one and makes no hit's sound.
        if (ls >= 0 && sw.active && !sw.landed && sw.seg_valid && !heavy_recovering && s.speed >= t.speed * 0.8f &&
            sw.travel >= t.travel * 0.5f && now - sw.landed_at >= cooldown &&
            queue_extra(ls, sw.seg_grip, sw.seg_tip, g_now, tip_now, radius, h, slot, what, s.speed)) {
            sw.sweeps++;
            if (sh3_rig_attacker_at[3] > 0.0f) {
                // testing (session 16, LIST 27; SH3_STEER_AT_ATTACKER): how near each sweep came to the attacker's
                // place (across, the floor's plane; up, game Y is down), the first 40
                static int told = 0;
                if (told++ < 40) {
                    const float* a = sh3_rig_attacker_at;
                    auto across = [&](const Vec3& v) { return std::hypot(v.x - a[0], v.z - a[2]) / kUnitsPerMetre; };
                    rt_log("VR: frame %d: a sweep of the %s %s: grip %.2f m across from the attacker, %.2f m up; tip "
                           "%.2f m across, %.2f m up (its radius %.2f m)", rt_frame, h == kLeft ? "left" : "right",
                           what == kUnknown ? "fist" : weapon_name(slot), across(g_now), (a[1] - g_now.y) / kUnitsPerMetre,
                           across(tip_now), (a[1] - tip_now.y) / kUnitsPerMetre, radius / kUnitsPerMetre);
                }
            }
        }
        sw.seg_grip = g_now, sw.seg_tip = tip_now, sw.seg_valid = true;
    }
    const int mh = main_hand();
    // The live segment of the weapon in hand (for the volumes while the game's attack lasts).
    if (in_hand && info_of(game.weapon) && hands[mh].valid) {
        Vec3 g, tip;
        float r;
        segment(mh, game.weapon, g, tip, r);
        if (pending.armed && last_seg_valid) {
            // Before the game's first volume: from the swing's start to the weapon now (the whole path). After it:
            // from last frame's place to this frame's (each volume the attack queues sweeps the latest motion).
            if (pending.taken) {
                const Vec3 pg = last_grip_w[mh], pt = last_tip_w[mh];
                pending.prev_grip[0] = pg.x, pending.prev_grip[1] = pg.y, pending.prev_grip[2] = pg.z;
                pending.prev_tip[0] = pt.x, pending.prev_tip[1] = pt.y, pending.prev_tip[2] = pt.z;
            }
            pending.cur_grip[0] = g.x, pending.cur_grip[1] = g.y, pending.cur_grip[2] = g.z;
            pending.cur_tip[0] = tip.x, pending.cur_tip[1] = tip.y, pending.cur_tip[2] = tip.z;
        }
        last_grip_w[mh] = g;
        last_tip_w[mh] = tip;
        last_seg_valid = true;
    } else last_seg_valid = false;
    if (pending.armed && now > pending.until) pending.armed = false;
}

// A hand reaching out (its grip over 40 cm from the eyes, level) or down to the floor (under 55 cm over it, the
// player's; seated or with no floor known: 60 cm under the eyes). Session 11 (ask 28, the hand at the thing): over
// 25 cm took the hands as a player holds them idle (the sim's rest, 36 cm) and a hand hanging at her side was "down".
bool hand_reaching(const HandState& s) {
    Vec3 d = s.grip.position - fi.head.position;
    const float down = -d.y;
    d.y = 0;
    if (length(d) > 0.40f) return true;
    if (!opt.seated && fi.head_above_floor > 0.3f) return fi.head_above_floor - down < 0.55f;
    return down > 0.60f;
}

void update_grabbing() {
    if (!opt.grabbing || !in_play()) return;
    for (int h = 0; h < 2; h++) {
        const HandState& s = hands[h];
        const float g = h == kLeft ? fi.controls.left_grip : fi.controls.right_grip;
        const float pg = h == kLeft ? prev.left_grip : prev.right_grip;
        if (!s.valid || !(g > 0.6f && pg <= 0.6f)) continue;
        if (door_hold.hand == h) continue;  // 0.1.10: still holding a door's handle (its grip eased and closed again)
        if (s.on_foregrip || reload_owns_hand(h)) continue;
        // 0.1.18 (issue 4: "Interaction with the world stops working often (Opening doors, Grabbing items, Etc) ... when
        // i engage in combat of any kind"): a weapon stays in the main hand after a fight, and that hand used nothing
        // (0.1.17 left it out). It now uses what it is on (a door's handle, an item, a thing to examine), the weapon
        // kept in it; closed on nothing it does nothing (no press of the game's button with a weapon ready).
        if (s.holding_weapon && hover_event[h] < 0) continue;
        bool over_holster = false;
        for (int k = 0; k < kHolsterCount; k++) over_holster |= holster_on(k) && holsters[k].hovered[h];
        if (over_holster) continue;
        // Reaching out or down: the game's own action (pick up, open, examine), at the hand ("Take items with your
        // hand": the game looks for what is there, at the palm, instead of in front of her), else in front of her.
        if (hand_reaching(s)) {
            // 0.1.10: a door's handle taken (one door at a time; the other hand closing on a door meanwhile takes
            // nothing)
            if (opt.door_by_hand && opt.take_by_hand && map_ready() && hover_door[h] && hover_event[h] >= 0 &&
                hover_event[h] < 0x400) {
                if (door_hold.hand >= 0) continue;
                door_hold.hand = h;
                door_hold.event = hover_event[h];
                door_hold.world = world_point(s.shown.position + rotate(s.shown.orientation, Vec3{0, -0.06f, 0}));
                door_hold.start = s.grip.position;
                Vec3 to = fi.head.position - s.grip.position;
                to.y = 0;
                door_hold.toward = length(to) > 0.02f ? normalized(to) : Vec3{0, 0, 1};
                door_hold.held = 0.0f;
                door_hold.buzz_in = 0.1f;
                buzz(h, 0.30f, 0.035f, 180.0f);
                hand_sound(kSoundHandSurface, door_hold.world, 30);
                rt_log("VR: frame %d: the %s hand took door event %d's handle at %.0f %.0f %.0f (pull it toward her, "
                       "push it or slide it 10 cm to open it)", rt_frame, h == kLeft ? "left" : "right",
                       door_hold.event, door_hold.world.x, door_hold.world.y, door_hold.world.z);
                continue;
            }
            grab_frames = 3;
            // 0.1.18 (issue 4): a swing's pulses of the game's aim and attack still under way would make this press an
            // attack (the game's attack is its action button with its aim held): the hand's use comes first
            aim_pulse_until = std::min(aim_pulse_until, now);
            attack_until = std::min(attack_until, now);
            if (opt.take_by_hand && map_ready()) {
                hand_action.hand = h;
                hand_action.world = world_point(s.shown.position + rotate(s.shown.orientation, Vec3{0, -0.06f, 0}));
                hand_action.frames = 4;
                hand_action.found = false;
                hand_action.hover = hover_event[h];
                hand_action.retry_until = now + 2.0;  // 0.1.18 (issue 4; the rig: a shot held her 1.3 s)
                hand_action.tries = 0;
                hand_action.press_in = 0;
            } else if (opt.haptic_extra >= 1) buzz(h, 0.3f, 0.04f);  // "Extra vibration": pickups and doors
        }
    }
}

// 0.1.10: the door's handle held (door_hold): opened once moved 10 cm level, else let go (a soft buzz while it is
// pulled, firmer the farther it has come).
void update_door_hold() {
    DoorHold& d = door_hold;
    if (d.hand < 0) return;
    const int h = d.hand;
    const HandState& s = hands[h];
    const float g = h == kLeft ? fi.controls.left_grip : fi.controls.right_grip;
    d.held += frame_dt();
    Vec3 moved = s.grip.position - d.start;
    moved.y = 0;
    const float far = length(moved);
    const char* why = nullptr;
    if (!opt.door_by_hand || !opt.take_by_hand || !opt.grabbing || !in_play() || !s.valid || !map_ready())
        why = "the hand or play gone";
    else if (g < 0.35f)
        why = "let go";
    else if (d.held > 6.0f)
        why = "held 6 s";
    else if (far < 0.10f &&
             length(world_point(s.shown.position + rotate(s.shown.orientation, Vec3{0, -0.06f, 0})) - d.world) >
                 0.5f * kUnitsPerMetre)
        why = "the hand carried 50 cm from it";
    if (why) {
        rt_log("VR: frame %d: the %s hand let go of door event %d's handle without opening it (%s; moved %.1f cm, "
               "held %.2f s)", rt_frame, h == kLeft ? "left" : "right", d.event, why, far * 100.0f, d.held);
        d.hand = -1;
        return;
    }
    // (the other hand's action still running: the door waits for it, held, a frame at a time)
    if (far >= 0.10f && hand_action.frames == 0 && grab_frames == 0) {
        const float along = dot(moved, d.toward);
        const char* how = along > 0.07f ? "pulled it toward her" : along < -0.07f ? "pushed it away" : "slid it aside";
        rt_log("VR: frame %d: the %s hand %s %.1f cm (held %.2f s): door event %d used where the hand took it",
               rt_frame, h == kLeft ? "left" : "right", how, far * 100.0f, d.held, d.event);
        hand_action.hand = h;
        hand_action.world = d.world;
        hand_action.frames = 4;
        hand_action.found = false;
        hand_action.hover = d.event;
        hand_action.retry_until = now + 2.0;  // 0.1.18 (issue 4; the rig: a shot held her 1.3 s)
        hand_action.tries = 0;
        hand_action.press_in = 0;
        grab_frames = 3;
        aim_pulse_until = std::min(aim_pulse_until, now);
        attack_until = std::min(attack_until, now);
        d.hand = -1;
        return;
    }
    d.buzz_in -= frame_dt();
    if (d.buzz_in <= 0.0f && far > 0.01f) {
        buzz(h, 0.10f + 0.35f * far / 0.10f, 0.03f, 120.0f);
        d.buzz_in = 0.08f;
    }
}

// 0.1.10 (owner 172: "WHY ... IS THE GUN STILL CLIPPING THROUGH THE HAND"; vr493: the handgun's back strap across the
// rear of her palm, by the wrist, where the palm points the places were fitted and settled with never were): her
// hands as drawn against the weapon as drawn. Each skinned draw of hers in her own pose (not the ghost's copy of
// another, not the flashlight in her hand) is skinned as the game's shader skins it (sh3vr_ik.cpp shadow_part's way)
// and each vertex kept by the hand its weights are mostly on (that hand's own bone, its fingers' or a blend riding on
// one of them: ik_hand_of_bone), with that hand's bones as drawn; the weapon's own draw in the same frame (its body's
// pass) gives its held bone as drawn, so each vertex goes into the weapon's own units exactly (the held bone's inverse),
// wherever the head or the hands are, and is tested against the weapon's own shape (sh3vr_shape.cpp).
struct HandMesh {
    int frame = -100;
    std::vector<Vec3> v;      // world (the game's units)
    std::vector<int8_t> vt;   // ... each one's bone: its finger's segment (finger * 3 + segment, 90 percent or more on it),
                              // -2 the hand's own bone (90 percent or more), -1 blended between them
    std::vector<Vec3> rigid;  // ... those of them on the hand's own bone alone (90 percent or more): its palm, which
                              // no finger's curl moves
    std::vector<Vec3> fv;         // ... those on one finger's segment alone (90 percent or more) ...
    std::vector<uint8_t> fseg;    // ... and which (finger * 3 + segment)
    Vec3 wrist, knuckle[4], thumb[3];
    Vec3 joint[5][3];             // each finger's joints as drawn (its segments' bones)
    // ... each vertex's bones as skinned, 4 a vertex (0.1.10: her hand as drawn, posed at any curl in the hand's model,
    // sh3vr_body.cpp body_hand_skin): the finger's segment each is or rides on (finger * 3 + segment), -1 the hand's
    // own bone, -2 another (her forearm's); its weight (0: none); where that bone alone puts the vertex (world)
    std::vector<int8_t> it;
    std::vector<float> iw;
    std::vector<Vec3> iq;
    std::vector<int> tri;         // her hand's triangles (3 a triangle: indices into v, every corner this hand's)
    bool bones = false;
    // 0.1.10 (session 38): the draws this frame with any of this hand's vertices: their vertices and triangles, summed
    // (her model's own counts, the same whatever the pose: another costume's model gives others; skin_watch)
    int draw_nv = 0, draw_tri = 0;
};
HandMesh hand_mesh[2];
// Session 38 (vr549: the maul's end out through her left forearm, unseen by any hand's reading): each forearm's own
// vertices as drawn this frame (half their weight or more on her forearm's bones: ik_forearm_of_bone), world; the
// pictures' lines read them against the weapon (combat_hand_mesh_report)
struct ArmMesh {
    int frame = -100;
    std::vector<Vec3> v;
    bool bones = false;   // ... her elbow and wrist as drawn then (world), and the hand's pose shown then (tracking)
    Vec3 elbow, wrist;
    Pose shown;
};
ArmMesh arm_mesh[2];
// 0.1.10 (session 38; open since session 37: a costume change kept the hand skin taken from the costume before): her
// hand as drawn is watched (its draws' counts, HandMesh draw_nv/draw_tri), every 3 seconds once taken
// (hand_mesh_wanted; every frame on the rig); other counts than those it was taken with, the same at every look for 2
// seconds or more (two looks at least), are another model of her (a costume): her palm and whole hand as drawn are
// taken again (hand_skin_step), at most 8 times a session. Testing (rig): SH3_SKIN_FORGET_AT=frame takes them again at
// that frame as if changed.
struct SkinWatch {
    int nv = -1, tri = 0;           // the counts it was taken with (-1 not taken)
    int new_nv = -1, new_tri = 0;   // other counts seen ...
    int since = -1;                 // ... from this frame, the same at every look since (-1 none)
    int last = -100;                // the frame of the last look
    int again = 0;                  // times taken again
};
SkinWatch skin_watch[2];
constexpr int kSkinLookEvery = 270;  // frames between looks once taken (3 seconds at 90 a second)
Aff mesh_held{};  // the weapon's held bone as drawn (its body's pass) ...
int mesh_held_frame = -100;  // ... in this frame
enum HandPart { kPartPalm = 0, kPartKnuckles, kPartFingers, kPartThumb, kPartWrist, kHandParts };
const char* const kPartName[kHandParts] = {"palm", "knuckles", "fingers", "thumb", "wrist"};
struct HandDepth {
    int frame = -100, n = 0;
    float deep[kHandParts];   // metres off the weapon at the nearest (below 0: in it)
    int touching[kHandParts]; // vertices within 1 mm of it or in it
    int count[kHandParts];
    Vec3 where[kHandParts];   // the nearest's place on her hand, cm: along it from the wrist, across it toward the little
                              // finger, off the palm's plane
    Vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};  // the palm's vertices' places so (cm)
    // ... and by the bone each vertex is on (HandMesh::vt): each finger's segments 0-14 (finger * 3 + segment), 15 the
    // hand's own bone, 16 blended between them; their nearest (metres) and how many
    float bone_deep[17];
    int bone_count[17]{};
};
// (wanted while a main hand's place is to be settled; on the rig always, for its pictures' lines)
bool hand_mesh_wanted() {
    if (view_mode != ViewMode::kFirstPerson || !wf.placed || !in_hand || wf.profile < 0 || placed_weapon != game.weapon)
        return false;
#if !defined(__ANDROID__)
    static const bool rig = std::getenv("QUEST_SIM_SCRIPT") != nullptr;
    if (rig) return true;
#endif
    // (0.1.10: until her hands as drawn are taken, body_hand_skin)
    if (!body_hand_skin_ready(0) || !body_hand_skin_ready(1)) return true;
    // (session 38: a look every 3 seconds: skin_watch)
    if (rt_frame % kSkinLookEvery == 0) return true;
    return !heel_done[wf.profile][opt.left_handed ? 1 : 0] && main_fit(wf.profile, main_hand()) != nullptr;
}
// Which part of hand h (its bones as drawn, hm) a vertex of it is: the thumb (its two outer segments and its tip), the
// fingers past 1 cm beyond their knuckles, the knuckles (from 0.8 cm before their line to 1 cm past it), the palm (to
// 2 cm behind the wrist's joint), the wrist (2 to 6 cm behind it); -1 farther back.
int hand_part(const HandMesh& hm, int h, Vec3 v, Vec3* where) {
    const float U = kUnitsPerMetre;
    const Vec3 W = hm.wrist, a = normalized(hm.knuckle[1] - W);
    const Vec3 k0 = hm.knuckle[0], across = hm.knuckle[3] - k0;
    const float al = dot(v - W, a);
    const Vec3 t1 = hm.thumb[1], t2 = hm.thumb[2], tip = t2 + (t2 - t1) * 0.8f;
    int part;
    if (seg_seg(v, v, t1, t2) < 0.016f * U || seg_seg(v, v, t2, tip) < 0.016f * U) {
        part = kPartThumb;
    } else {
        const float s = std::clamp(dot(v - k0, across) / std::max(dot(across, across), 1e-6f), 0.0f, 1.0f);
        const float past = dot(v - (k0 + across * s), a);  // past the knuckles' line
        if (past > 0.010f * U) part = kPartFingers;
        else if (past > -0.008f * U) part = kPartKnuckles;
        else if (al >= -0.02f * U) part = kPartPalm;
        else if (al >= -0.06f * U) part = kPartWrist;
        else return -1;
    }
    if (where) {
        const Vec3 side = normalized(across - a * dot(across, a));
        const Vec3 off = cross(a, side) * (h == kLeft ? -1.0f : 1.0f);
        const Vec3 d = v - W;
        *where = Vec3{al, dot(d, side), dot(d, off)} * (100.0f / U);
    }
    return part;
}
// Hand h as last drawn against the weapon as drawn in the same frame: false when not both caught in the last two
// frames, or the weapon's shape not yet taken; `pts`: its palm's, wrist's and knuckles' vertices in the weapon's units.
bool hand_depth(int h, HandDepth& d, std::vector<Vec3>* pts) {
    d = HandDepth{};
    for (int k = 0; k < kHandParts; k++) d.deep[k] = 1e9f;
    for (float& b : d.bone_deep) b = 1e9f;
    if (h < 0 || h > 1 || !wf.placed || wf.profile < 0 || !shape_ready(wf.profile)) return false;
    const HandMesh& hm = hand_mesh[h];
    if (!hm.bones || hm.v.empty() || hm.frame != mesh_held_frame || hm.frame < rt_frame - 2) return false;
    Aff iH;
    // (session 58, vr1508: the held bone's origin can lie far from either hand, the shotgun's bone 1 about 0.55 m off her
    // main hand on its stock, so that hand was never measured, its anchor's parts and every check of its skin empty;
    // the hand within 0.35 m of the nearest of the bone's origin, the main grip and the second grip)
    auto off_grip = [&](Vec3 m) { return length(mul(mesh_held.r, m) + mesh_held.t - hm.wrist); };
    float near_grip = length(mesh_held.t - hm.wrist);
    if (wf.hold) {
        near_grip = std::min(near_grip, off_grip(wf.palm));
        if (wf.hold->second) near_grip = std::min(near_grip, off_grip(wf.hold->second_at));
    }
    if (!inverse(mesh_held, iH) || near_grip > 0.35f * kUnitsPerMetre) return false;
    d.frame = hm.frame;
    for (size_t i = 0; i < hm.v.size(); i++) {
        const Vec3& v = hm.v[i];
        Vec3 where;
        const int part = hand_part(hm, h, v, &where);
        const Vec3 m = mul(iH.r, v) + iH.t;
        const float c = shape_point(wf.profile, m) * wf.scale;
        if (i < hm.vt.size()) {
            const int b = hm.vt[i] >= 0 ? hm.vt[i] : hm.vt[i] == -2 ? 15 : 16;
            d.bone_count[b]++;
            d.bone_deep[b] = std::min(d.bone_deep[b], c);
        }
        if (part < 0) continue;
        d.n++, d.count[part]++;
        if (c < 0.001f) d.touching[part]++;
        if (c < d.deep[part]) d.deep[part] = c, d.where[part] = where;
        if (part == kPartPalm)
            d.lo = {std::min(d.lo.x, where.x), std::min(d.lo.y, where.y), std::min(d.lo.z, where.z)},
            d.hi = {std::max(d.hi.x, where.x), std::max(d.hi.y, where.y), std::max(d.hi.z, where.z)};
        if (pts && (part == kPartPalm || part == kPartWrist || part == kPartKnuckles)) pts->push_back(m);
    }
    return d.n > 0;
}
// The parts' line (each part's nearest, mm, how many of its vertices within 1 mm of the weapon or in it, and where)
int hand_parts_text(const HandDepth& d, char* out, int n) {
    int at = 0;
    out[0] = 0;
    for (int k = 0; k < kHandParts && at < n - 1; k++) {
        if (d.count[k] <= 0) continue;
        at += std::snprintf(out + at, (size_t)(n - at), "%s%s %.1f mm (%d of %d within 1 mm; at %.1f/%.1f/%.1f cm)",
                            at ? ", " : "", kPartName[k], d.deep[k] * 1000.0f, d.touching[k], d.count[k], d.where[k].x,
                            d.where[k].y, d.where[k].z);
        at = std::min(at, n - 1);
        if (k == kPartPalm && at < n - 1) {  // (where its vertices lie on her hand: along it, off its plane)
            at += std::snprintf(out + at, (size_t)(n - at), " [its vertices %.1f..%.1f cm along, %.1f..%.1f off the plane]",
                                d.lo.x, d.hi.x, d.lo.z, d.hi.z);
            at = std::min(at, n - 1);
        }
    }
    return at;
}

// Her palm as drawn, for the hand's own model (sh3vr_body.cpp body_palm_skin): once for each hand, the vertices on its
// own bone alone (no finger's curl moves them) from the palm's rear (1 cm behind the wrist's joint) to the knuckles, with
// that hand's bones as drawn the same frame.
void hand_skin_step() {
    static std::vector<Vec3> keep;
#if !defined(__ANDROID__)
    static const int forget_at = std::getenv("SH3_SKIN_FORGET_AT") ? std::atoi(std::getenv("SH3_SKIN_FORGET_AT")) : -1;
#else
    constexpr int forget_at = -1;
#endif
    static const char* const kSide[2] = {"left", "right"};
    for (int h = 0; h < 2; h++) {
        const HandMesh& hm = hand_mesh[h];
        SkinWatch& sw = skin_watch[h];
        // (session 38: another model of her drawn, a costume: skin_watch)
        if (hm.bones && hm.draw_nv > 0 && hm.frame >= rt_frame - 2 && hm.frame != sw.last && sw.nv >= 0 &&
            body_hand_skin_ready(h)) {
            sw.last = hm.frame;
            const bool same = hm.draw_nv == sw.nv && hm.draw_tri == sw.tri;
            const bool testing = forget_at >= 0 && hm.frame >= forget_at && sw.again == 0;
            if (same) sw.since = -1;
            else if (sw.since < 0 || hm.draw_nv != sw.new_nv || hm.draw_tri != sw.new_tri)
                sw.since = hm.frame, sw.new_nv = hm.draw_nv, sw.new_tri = hm.draw_tri;
            if (testing || (sw.since >= 0 && hm.frame - sw.since >= 180 && sw.again < 8)) {
                rt_log("VR: frame %d: her %s hand drawn by another model of her (%d vertices and %d triangles in its "
                       "draws, %d and %d when its skin was taken%s): her palm and whole hand as drawn taken again",
                       rt_frame, kSide[h], hm.draw_nv, hm.draw_tri, sw.nv, sw.tri,
                       testing ? "; testing, SH3_SKIN_FORGET_AT" : "");
                body_hand_skin_forget(h);
                sw.nv = -1, sw.since = -1, sw.again++;
            }
        }
        // (0.1.10: her whole hand as drawn, every vertex with its bones, sh3vr_body.cpp body_hand_skin; once, and again
        // for another model of her)
        HandDrawn d;
        if (!body_hand_skin_ready(h) && combat_hand_drawn(h, d) && d.ntri > 0) {
            body_hand_skin(h, d);
            if (body_hand_skin_ready(h)) {
                sw.nv = hm.draw_nv, sw.tri = hm.draw_tri, sw.last = hm.frame, sw.since = -1;
                if (sw.again > 0)
                    rt_log("VR: frame %d: her %s hand as drawn taken again (%d vertices and %d triangles in its draws)",
                           rt_frame, kSide[h], hm.draw_nv, hm.draw_tri);
            }
        }
        if (body_palm_skin_ready(h) || !hm.bones || hm.frame < rt_frame - 2 || hm.rigid.size() < 20) continue;
        keep.clear();
        for (const Vec3& v : hm.rigid) {
            Vec3 where;
            const int part = hand_part(hm, h, v, &where);
            if (part >= 0 && part != kPartWrist && where.x >= -1.0f) keep.push_back(v);
        }
        body_palm_skin(h, keep.data(), (int)keep.size(), (int)hm.rigid.size(), hm.wrist, hm.knuckle, hm.thumb);
    }
}

// Then her main hand on each weapon (and handedness), once: the first time it is held at rest at its fitted place with
// the weapon's own shape taken, her hand as drawn is measured against the weapon as drawn and logged (each part's
// nearest, the palm, the knuckles, the fingers, the thumb and the wrist): the places are fitted with her palm as drawn
// (body_palm_skin, body_grip_fit), so this is their check in play. Testing, SH3_HEEL_SETTLE=1 (build 277's way: moving
// the hand alone does not take a grip out of a flat palm, and it took the trigger out of the finger's reach): while its
// palm, wrist and knuckles lie within 1.5 mm of the weapon or in it, the hand's place is moved out (the deepest vertex's
// way out of the shape, the best place found kept, at most 3 cm in all) and measured again, up to three moves; kept in
// heel_extra, which main_fit adds to the place.
int heel_round[kProfiles][2], heel_moved_at[kProfiles][2];
float heel_moved[kProfiles][2];  // model units moved in all
void settle_heel() {
    if (!wf.placed || wf.profile < 0 || grip_fit_mode() == 1 || view_mode != ViewMode::kFirstPerson) return;
    const int p = wf.profile, m = opt.left_handed ? 1 : 0, mh = main_hand();
    if (heel_done[p][m] || !hands[mh].valid) return;
    const GripPlace* g = main_fit(p, mh);
    if (!g) {
        heel_seen[p][m] = 0;
        return;
    }
    static const char* const kSide[2] = {"right-handed", "left-handed"};
    const int seen = ++heel_seen[p][m];
    if (seen >= 3600) {
        heel_done[p][m] = true;
        rt_log("VR: frame %d: %s, the main hand's place (%s): her hand as drawn not caught at rest against the weapon's "
               "own shape (%s) in %d frames: left %s", rt_frame, weapon_name(game.weapon), kSide[m],
               shape_ready(p) ? "the shape taken" : "the shape not taken", seen,
               heel_round[p][m] ? "where it was moved" : "as fitted");
        return;
    }
    // (held at rest: no reload, no shot just made, the hand drawn at its place a while)
    if (seen < 8 || placed_frames < 8 || rt_frame - heel_moved_at[p][m] < 20 || now < flash_until + 0.3f ||
        reload_blocks_fire() || reload_owns_hand(kLeft) || reload_owns_hand(kRight))
        return;
    static std::vector<Vec3> pts;
    pts.clear();
    HandDepth d;
    if (!hand_depth(mh, d, &pts) || pts.empty() || d.frame <= heel_moved_at[p][m] + 2) return;
    const float want = 0.0015f;
    auto worst = [&](Vec3 D, int& wi) {
        float least = 1e9f;
        wi = -1;
        for (size_t i = 0; i < pts.size(); i++) {
            const float c = shape_point(p, pts[i] + D) * wf.scale;
            if (c < least) least = c, wi = (int)i;
        }
        return least;
    };
    int wi = -1;
    const float first = worst(Vec3{}, wi);
    static char parts[700];
    hand_parts_text(d, parts, sizeof parts);
    const int r = heel_round[p][m];
    // (testing: SH3_HEEL_SETTLE=1 moves the hand out too)
    static const int settle_on = std::getenv("SH3_HEEL_SETTLE") ? std::atoi(std::getenv("SH3_HEEL_SETTLE")) : 0;
    if (first >= want - 1e-4f || r >= 3 || !settle_on) {
        heel_done[p][m] = true;
        rt_log("VR: frame %d: %s, the main hand's place (%s): her hand as drawn (frame %d, %d vertices) off the weapon "
               "at the nearest (below 0: in it): %s; its palm, wrist and knuckles %.1f mm off it at the least: %s",
               rt_frame, weapon_name(game.weapon), kSide[m], d.frame, d.n, parts, first * 1000.0f,
               r == 0 ? "left as fitted" : first >= want - 1e-4f ? "clear of it where it was moved" : "still in it after "
               "3 moves: left where it was moved");
        if (r > 0)
            rt_log("VR: ... %s moved %.1f mm in all from its fitted place (%d moves)", weapon_name(game.weapon),
                   heel_moved[p][m] * wf.scale * 1000.0f, r);
        return;
    }
    // The move out: the deepest vertex's way out of the shape (its gradient there), all of them moved together.
    const float room = std::max(0.0f, 0.03f / std::max(wf.scale, 1e-6f) - heel_moved[p][m]);
    Vec3 D{}, best_D{};
    float least = first, best = first;
    int steps = 0;
    for (; steps < 12 && least < want && wi >= 0; steps++) {
        const Vec3 q = pts[(size_t)wi] + D;
        const float e = 0.5f;  // model units
        const Vec3 grad{shape_point(p, q + Vec3{e, 0, 0}) - shape_point(p, q - Vec3{e, 0, 0}),
                        shape_point(p, q + Vec3{0, e, 0}) - shape_point(p, q - Vec3{0, e, 0}),
                        shape_point(p, q + Vec3{0, 0, e}) - shape_point(p, q - Vec3{0, 0, e})};
        if (!(length(grad) > 1e-9f)) break;
        D = D + normalized(grad) * ((want - least) / std::max(wf.scale, 1e-6f));
        if (length(D) > room) D = normalized(D) * room;
        least = worst(D, wi);
        if (least > best) best = least, best_D = D;
    }
    heel_round[p][m]++;
    if (!(length(best_D) > 1e-4f)) {
        heel_done[p][m] = true;
        rt_log("VR: frame %d: %s, the main hand's place (%s): her hand as drawn (frame %d, %d vertices) off the weapon "
               "at the nearest (below 0: in it): %s; its palm, wrist and knuckles %.1f mm off it at the least, and no "
               "move of the hand (%.1f mm left of the 3 cm) takes them farther out: left %s", rt_frame,
               weapon_name(game.weapon), kSide[m], d.frame, d.n, parts, first * 1000.0f, room * wf.scale * 1000.0f,
               r == 0 ? "as fitted" : "where it was moved");
        return;
    }
    heel_extra[p][m] = heel_extra[p][m] + mirrored_dir(wf, best_D);
    heel_moved[p][m] += length(best_D);
    heel_moved_at[p][m] = rt_frame;
    rt_log("VR: frame %d: %s, the main hand's place (%s), move %d: her hand as drawn (frame %d, %d vertices) off the "
           "weapon at the nearest (below 0: in it): %s; its palm, wrist and knuckles %.1f mm off it at the least: the "
           "hand moved %.1f mm out (model %.2f %.2f %.2f, %d steps; %.1f mm in all), those vertices then %.1f mm off it "
           "at the least (her hand to be measured there as drawn)", rt_frame, weapon_name(game.weapon), kSide[m],
           r + 1, d.frame, d.n, parts, first * 1000.0f, length(best_D) * wf.scale * 1000.0f, best_D.x, best_D.y,
           best_D.z, steps, heel_moved[p][m] * wf.scale * 1000.0f, best * 1000.0f);
}

// Session 57 (owner 242's brief, sections 9 and 10: grip anchors drawn, errors measured, "less than 5 mm ... 3
// degrees"): her main hand as drawn against its anchor, in the weapon's model, right-handed (a left hand mirrored into
// it): her knuckles as drawn against where the anchor lays them (mm: an arm not reaching its target shows here), her
// knuckles' line against the grip's line, her hand's along axis against the barrel seen from above (degrees), and each
// part's nearest to the weapon (hand_parts_text). The rig logs it every 30 frames held (at most 900 lines) and 20
// frames after an SH3_ANCHOR entry takes effect; the grip debug view draws the anchor (magenta: her fist's centre and
// the grip's line through it; pink: her knuckles' line where the anchor lays it).
const std::vector<Vec3>* ref_of(int p);      // (the game's own hand, SH3_FIT_REF: below)
const std::vector<int>* ref_parts_of(int p);  // ... each vertex's part
// Session 58 (the rig; vr1507-1512: no anchor tried laid her fingers round the flamethrower's grip, closed on nothing or
// flat along it, where build 392's fitted place held it): her main hand's place as drawn read as an anchor would lay it,
// every 30 frames held: her index knuckle in the model, and the turn and tilt anchor_to_model's frames give (the palm's
// normal about the grip's line, then the knuckles' line about the palm's normal), less the player's move in her hand. On
// an anchor it reads that anchor back; with SH3_ANCHOR_OFF=1, the fitted places as anchors (converged on, owner 233).
static void place_as_anchor_check() {
#if !defined(__ANDROID__)
    static const bool rig = std::getenv("QUEST_SIM_SCRIPT") != nullptr;
    static int told = 0, last = -100;
    if (!rig || told >= 300 || rt_frame - last < 30 || !wf.hold || wf.mirror || kHolds[wf.profile].fist) return;
    const int mh = main_hand();
    if (!hands[mh].valid || !her_hands[kRight].valid) return;
    const Pose& g = hands[mh].shown;
    auto at = [&](Vec3 l) { return model_of(wf, g.position + rotate(g.orientation, l)); };
    Vec3 a[3], e[3];
    anchor_hand_axes(a[0], a[1], a[2]);
    const Vec3 o = at({0, 0, 0});
    for (int i = 0; i < 3; i++) e[i] = normalized(at(a[i] * 0.05f) - o);
    const Vec3 k = at(her_hands[kRight].f[kIndex].knuckle) - in_hand_shift(wf.profile);
    Vec3 b1, b2, b3;
    anchor_weapon_axes(wf, b1, b2, b3);
    const float t = std::atan2(dot(e[2], b2), dot(e[2], b3));
    const Vec3 c2 = b2 * std::cos(t) - b3 * std::sin(t);
    const float s = std::atan2(-dot(e[0], c2), dot(e[0], b1));
    told++, last = rt_frame;
    rt_log("VR: frame %d: the %s's place read as an anchor (%s): her index knuckle %.1f %.1f %.1f, turned %.1f, tilted "
           "%.1f (SH3_ANCHOR=%d:%.1f,%.1f,%.1f,%.1f,%.1f)", rt_frame, weapon_name(game.weapon),
           anchor_of(wf.profile) ? "its anchor" : "its fitted place", k.x, k.y, k.z, t * 57.29578f, s * 57.29578f, wf.profile, k.x,
           k.y, k.z, t * 57.29578f, s * 57.29578f);
#endif
}
void anchor_check() {
    if (!wf.placed || wf.profile < 0 || view_mode != ViewMode::kFirstPerson || !in_hand) return;
    place_as_anchor_check();
    const GripAnchor* a = anchor_of(wf.profile);
    if (!a) return;
    const int mh = main_hand();
    const HerHand& hh = her_hands[kRight];
    const Vec3 C = anchor_centre(wf, *a);
    Vec3 pk[4];  // her knuckles where the anchor lays them (model units, right-handed): index, middle, ring, little
    for (int k = 0; k < 4; k++) pk[k] = C + anchor_to_model(wf, *a, hh.f[kIndex + k].knuckle) * (1.0f / wf.scale);
    if (grip_debug()) {
        const Vec3 b1 = normalized(wf.hold->rod);
        auto M = [&](Vec3 p) { return frame_point(wf, mirrored_point(wf, p)); };
        grip_debug_dot(M(a->knuckle), 0xff00ff);
        grip_debug_line(M(a->knuckle - b1 * 25.0f), M(a->knuckle + b1 * 25.0f), 0xff00ff);
        grip_debug_line(M(pk[0]), M(pk[3]), 0xff80ff);
    }
#if !defined(__ANDROID__)
    static const bool rig = std::getenv("QUEST_SIM_SCRIPT") != nullptr;
    if (!rig) return;
    static int told = 0, last = -100;
    const bool fresh = anchor_set_frame >= 0 && rt_frame - anchor_set_frame == 20;
    if (told >= 900 || (!fresh && rt_frame - last < 30)) return;
    const HandMesh& hm = hand_mesh[mh];
    Aff iH;
    if (!hm.bones || hm.frame != mesh_held_frame || hm.frame < rt_frame - 2 || !inverse(mesh_held, iH)) return;
    auto to_model = [&](Vec3 v) { return mirrored_point(wf, mul(iH.r, v) + iH.t); };
    Vec3 dk[4];
    float worst = 0.0f;
    for (int k = 0; k < 4; k++) {
        dk[k] = to_model(hm.knuckle[k]);
        worst = std::max(worst, length(dk[k] - pk[k]) * wf.scale * 1000.0f);
    }
    const Vec3 dw = to_model(hm.wrist);
    Vec3 b1, b2, b3;
    anchor_weapon_axes(wf, b1, b2, b3);
    const float line_deg = std::acos(std::clamp(dot(normalized(dk[0] - dk[3]), b1), -1.0f, 1.0f)) * 57.29578f;
    Vec3 al = dk[1] - dw;
    al = normalized(al - b1 * dot(al, b1));
    const float along_deg = std::atan2(dot(al, b3), dot(al, b2)) * 57.29578f;
    HandDepth d;
    static char parts[700];
    parts[0] = 0;
    if (hand_depth(mh, d, nullptr)) hand_parts_text(d, parts, sizeof parts);
    told++, last = rt_frame;
    float tc = 0.0f;
    const bool on_trigger = body_trigger_on(mh, &tc);
    rt_log("VR: frame %d: %s anchor (her index knuckle) %.1f %.1f %.1f turned %.0f tilted %.0f: her knuckles drawn off "
           "the anchor's %.1f mm at most (index %.1f, little %.1f), their line %.1f degrees off the grip's, her hand's "
           "along axis %.1f degrees off the barrel (+ into the grip); her index knuckle at %.1f %.1f %.1f, her grip point "
           "at %.1f %.1f %.1f, %s (curl %.2f); %s", rt_frame, weapon_name(game.weapon), a->knuckle.x, a->knuckle.y,
           a->knuckle.z, a->turn, a->tilt, worst, length(dk[0] - pk[0]) * wf.scale * 1000.0f,
           length(dk[3] - pk[3]) * wf.scale * 1000.0f, line_deg, along_deg, dk[0].x, dk[0].y, dk[0].z, C.x, C.y, C.z,
           on_trigger ? "her index on the trigger" : "her index NOT on the trigger", tc, parts);
    // (session 57b, SH3_FIT_REF=ref193: her hand's skin by part against the game's own gripping hand on this weapon,
    // the middles of each part's vertices, model units: where hers would move to lie on the game's)
    const std::vector<Vec3>* rv = ref_of(wf.profile);
    const std::vector<int>* rp = ref_parts_of(wf.profile);
    if (rv && rp && rp->size() == rv->size()) {
        Vec3 hs[4] = {}, gs[4] = {};
        int hn[4] = {}, gn[4] = {};
        for (const Vec3& v : hm.v) {
            const int part = hand_part(hm, mh, v, nullptr);
            if (part < 0 || part > kPartThumb) continue;
            hs[part] = hs[part] + to_model(v), hn[part]++;
        }
        for (size_t i = 0; i < rv->size(); i++) {
            const int part = (*rp)[i];
            if (part < 0 || part > kPartThumb) continue;
            gs[part] = gs[part] + (*rv)[i], gn[part]++;
        }
        static const char* pn[4] = {"palm", "knuckles", "fingers", "thumb"};
        static char line[900];
        int at = 0;
        line[0] = 0;
        for (int k = 0; k < 4 && at < (int)sizeof line - 160; k++) {
            if (!hn[k] || !gn[k]) continue;
            const Vec3 h = hs[k] * (1.0f / (float)hn[k]), g = gs[k] * (1.0f / (float)gn[k]), e = g - h;
            at += std::snprintf(line + at, sizeof line - (size_t)at,
                                "%s%s hers %.1f %.1f %.1f, the game's %.1f %.1f %.1f (move %.1f %.1f %.1f, %.1f mm)",
                                at ? "; " : "", pn[k], h.x, h.y, h.z, g.x, g.y, g.z, e.x, e.y, e.z,
                                length(e) * wf.scale * 1000.0f);
        }
        rt_log("VR: frame %d: %s: her hand's skin against the game's own hand (SH3_FIT_REF): %s", rt_frame,
               weapon_name(game.weapon), line);
    }
#endif
}

// Testing (session 39, owner 193, the PC rig: "FORCE all hands to be in the proper position by default"; owners 184-185:
// the game's own models of her holding each weapon the reference): SH3_REF_DUMP=folder, with the game's own rigid
// gripping hands drawn (SH3_GRIP_HAND=1, right-handed), writes the game's main hand on each weapon as drawn, held at rest,
// to folder/ref<profile>.txt (each vertex in the weapon's held bone, model units, and its part: hand_part); SH3_FIT_REF=
// folder reads it back for the grip fit (SH3_GRIP_FIT=1): body_grip_mesh weighs each place by how far her own hand as
// drawn there lies from the game's (combat_ref_mm), so the search finds her hand where the game's is.
void ref_dump() {
    static const char* dir = std::getenv("SH3_REF_DUMP");
    if (!dir || grip_hand_test() != 1 || !wf.placed || wf.profile < 0 || opt.left_handed) return;
    static bool done[kProfiles];
    static int still[kProfiles];
    const int p = wf.profile, mh = main_hand();
    if (done[p] || placed_frames < 30 || reload_blocks_fire() || reload_owns_hand(kLeft) || reload_owns_hand(kRight))
        return;
    const HandMesh& hm = hand_mesh[mh];
    if (!hm.bones || hm.v.empty() || hm.frame != mesh_held_frame || hm.frame < rt_frame - 2) return;
    Aff iH;
    if (!inverse(mesh_held, iH) || length(mesh_held.t - hm.wrist) > 1.2f * kUnitsPerMetre) return;
    if (++still[p] < 20) return;
    done[p] = true;
    char path[600];
    std::snprintf(path, sizeof path, "%s/ref%d.txt", dir, p);
    FILE* f = std::fopen(path, "w");
    if (!f) {
        rt_log("VR: SH3_REF_DUMP: %s not written (%s)", weapon_name(game.weapon), path);
        return;
    }
    int n = 0, by[kHandParts + 1] = {};
    for (size_t i = 0; i < hm.v.size(); i++) {
        if (i < hm.vt.size() && hm.vt[i] != -2) continue;  // (the rigid hand: every vertex on her hand's own bone)
        const Vec3 m = mul(iH.r, hm.v[i]) + iH.t;
        const int part = hand_part(hm, mh, hm.v[i], nullptr);
        std::fprintf(f, "%.3f %.3f %.3f %d\n", m.x, m.y, m.z, part);
        n++, by[part >= 0 && part < kHandParts ? part : kHandParts]++;
    }
    std::fclose(f);
    rt_log("VR: frame %d: SH3_REF_DUMP: %s, the game's own %s hand (group %d) as drawn: %d vertices written to %s (palm "
           "%d, knuckles %d, fingers %d, thumb %d, wrist %d, none %d)", rt_frame, weapon_name(game.weapon),
           mh == kLeft ? "left" : "right", native_shown[mh], n, path, by[kPartPalm], by[kPartKnuckles],
           by[kPartFingers], by[kPartThumb], by[kPartWrist], by[kHandParts]);
}
struct RefHand {
    bool tried = false;
    std::vector<Vec3> v;
    std::vector<int> part;  // (session 57b: each vertex's hand part, as dumped)
};
RefHand ref_hand[kProfiles];
const std::vector<Vec3>* ref_of(int p) {
    static const char* dir = std::getenv("SH3_FIT_REF");
    if (!dir || p < 0 || p >= kProfiles) return nullptr;
    RefHand& r = ref_hand[p];
    if (!r.tried) {
        r.tried = true;
        char path[600];
        std::snprintf(path, sizeof path, "%s/ref%d.txt", dir, p);
        if (FILE* f = std::fopen(path, "r")) {
            float x, y, z;
            int part;
            while (std::fscanf(f, "%f %f %f %d", &x, &y, &z, &part) == 4) {
                r.v.push_back(Vec3{x, y, z});
                r.part.push_back(part);
            }
            std::fclose(f);
        }
        rt_log("VR: SH3_FIT_REF: %s: %d vertices of the game's own hand read from %s", kWeapons[p].name,
               (int)r.v.size(), path);
    }
    return r.v.empty() ? nullptr : &r.v;
}
const std::vector<int>* ref_parts_of(int p) { return ref_of(p) ? &ref_hand[p].part : nullptr; }

}  // namespace

// (session 50, the rig's pictures: vr949's shotgun pump hand, its little finger meeting nothing at one picture where
// the turns logged before it all kept it round the pump) the other hand's turn on its grip as drawn (degrees) and the
// fingers that close round the grip at the fitted hold (bit f for finger f; -1 not tried yet)
void combat_second_turn_now(float& rod, float& palm, int& held) {
    rod = second_turn.rod, palm = second_turn.palm, held = second_turn.held;
}

// (session 39, the rig: SH3_FIT_REF) her hand's points (model units, the weapon's held bone) against the game's own hand
// on the weapon in her hand: the mean of each one's nearest of the other's (mm), the farthest fifth of each side left out
// (her fingers close on the weapon, the game's are authored loose); a left hand's points mirrored across the weapon's
// middle onto the game's right hand. False with no reference.
bool ref_mm_model(const Vec3* model, int n, float& ours, float& theirs) {
    if (!wf.placed || wf.profile < 0 || n <= 0 || !model) return false;
    const std::vector<Vec3>* ref = ref_of(wf.profile);
    if (!ref) return false;
    static std::vector<Vec3> m;
    static std::vector<float> d1, d2;
    m.resize((size_t)n);
    for (int i = 0; i < n; i++) m[(size_t)i] = mirrored_point(wf, model[i]);
    d1.assign((size_t)n, 1e18f);
    d2.assign(ref->size(), 1e18f);
    for (size_t i = 0; i < m.size(); i++)
        for (size_t j = 0; j < ref->size(); j++) {
            const Vec3 e = m[i] - (*ref)[j];
            const float q = dot(e, e);
            if (q < d1[i]) d1[i] = q;
            if (q < d2[j]) d2[j] = q;
        }
    auto trimmed = [](std::vector<float>& d) {
        if (d.empty()) return 0.0f;
        const size_t keep = std::max<size_t>(1, d.size() * 4 / 5);
        std::nth_element(d.begin(), d.begin() + (keep - 1), d.end());
        double s = 0;
        for (size_t i = 0; i < keep; i++) s += std::sqrt(d[i]);
        return (float)(s / keep);
    };
    ours = trimmed(d1) * wf.scale * 1000.0f;
    theirs = trimmed(d2) * wf.scale * 1000.0f;
    return true;
}
// ... from tracking points (metres): body_grip_mesh's
bool combat_ref_mm(const Vec3* tracking, int n, float& ours, float& theirs) {
    if (!wf.placed || n <= 0 || !tracking) return false;
    static std::vector<Vec3> m;
    m.resize((size_t)n);
    for (int i = 0; i < n; i++) m[(size_t)i] = model_of(wf, tracking[i]);
    return ref_mm_model(m.data(), n, ours, theirs);
}
// ... and her main hand as drawn in play (its wrist's skin left out), held at rest, once a weapon and handedness: logged
void ref_read_played() {
    if (!std::getenv("SH3_FIT_REF") || !wf.placed || wf.profile < 0 || grip_hand_test() == 1) return;
    static bool done[kProfiles][2];
    static int still[kProfiles][2];
    const int p = wf.profile, m = opt.left_handed ? 1 : 0, mh = main_hand();
    if (done[p][m] || placed_frames < 30 || reload_blocks_fire() || reload_owns_hand(kLeft) || reload_owns_hand(kRight))
        return;
    const HandMesh& hm = hand_mesh[mh];
    if (!hm.bones || hm.v.empty() || hm.frame != mesh_held_frame || hm.frame < rt_frame - 2) return;
    Aff iH;
    if (!inverse(mesh_held, iH) || length(mesh_held.t - hm.wrist) > 0.35f * kUnitsPerMetre) return;
    if (++still[p][m] < 20) return;
    done[p][m] = true;
    static std::vector<Vec3> pts;
    pts.clear();
    for (const Vec3& v : hm.v) {
        const int part = hand_part(hm, mh, v, nullptr);
        if (part >= 0 && part != kPartWrist) pts.push_back(mul(iH.r, v) + iH.t);
    }
    float a = 0, b = 0;
    if (ref_mm_model(pts.data(), (int)pts.size(), a, b))
        rt_log("VR: frame %d: %s (%s): her hand as drawn %.1f mm from the game's own at the mean (hers to the game's %.1f, "
               "the game's to hers %.1f; %d of her vertices; SH3_FIT_REF)", rt_frame, weapon_name(game.weapon),
               m ? "left-handed" : "right-handed", 0.5f * (a + b), a, b, (int)pts.size());
}

// ================================================================ shared (sh3vr_internal.h)

// 0.1.10 (owner 172): each skinned draw of hers or of the weapon in her hand, as drawn (sh3vr_shadow_part): the weapon's
// body's pass gives its held bone; hers, her hands' vertices (hand_mesh, above).
void combat_hand_mesh(const uint8_t* v48, int nv, const uint16_t* tris, int ntris, const float* c, int kind) {
    if (!v48 || !c || nv <= 0 || !hand_mesh_wanted()) return;
    if (kind == 1) {
        if (parts_pass() != 0 || mesh_slot < 0 || mesh_slot >= kBones) return;
        Aff H;
        for (int r = 0; r < 3; r++) {
            const float* row = c + (kPaletteStart + mesh_slot * 3 + r) * 4;
            H.r.m[r][0] = row[0], H.r.m[r][1] = row[1], H.r.m[r][2] = row[2];
            (&H.t.x)[r] = row[3];
        }
        mesh_held = H;
        mesh_held_frame = rt_frame;
        return;
    }
    if (kind != 0 || !ik_plain_pass()) return;
    bool ok[2];
    for (int h = 0; h < 2; h++) {
        HandMesh& hm = hand_mesh[h];
        if (hm.frame != rt_frame)
            hm.frame = rt_frame, hm.v.clear(), hm.vt.clear(), hm.rigid.clear(), hm.fv.clear(), hm.fseg.clear(),
            hm.it.clear(), hm.iw.clear(), hm.iq.clear(), hm.tri.clear(), hm.bones = false, hm.draw_nv = 0,
            hm.draw_tri = 0;
        if (!hm.bones) hm.bones = ik_hand_drawn(h, hm.wrist, hm.knuckle, hm.thumb) && ik_fingers_drawn(h, hm.joint);
        ok[h] = hm.bones;
        if (arm_mesh[h].frame != rt_frame) {
            ArmMesh& am = arm_mesh[h];
            am.frame = rt_frame, am.v.clear();
            am.bones = ik_forearm(h, am.elbow, am.wrist), am.shown = hands[h].shown;
        }
    }
    if (!ok[0] && !ok[1]) return;
    int row_hand[46];  // each palette row's hand (-1 neither), looked up as met (-2 not yet)
    bool row_own[46]{};  // ... the hand's own bone
    int row_seg[46];     // ... the finger's segment (finger * 3 + segment; -1 none)
    int row_arm[46];     // ... the forearm it is of (-1 neither; -2 not yet): ArmMesh
    for (int& r : row_hand) r = -2;
    for (int& r : row_arm) r = -2;
    const float one = c[0], scale = c[3] / 255.0f, U = kUnitsPerMetre;
    static std::vector<int> at_hand, at_index;  // (each of the draw's vertices kept: its hand and its index there)
    at_hand.assign((size_t)nv, -1);
    at_index.assign((size_t)nv, -1);
    bool counted[2] = {false, false};  // (this draw's counts added to the hand's: skin_watch)
    for (int i = 0; i < nv; i++) {
        const uint8_t* x = v48 + (size_t)i * 48;
        float f[6];
        std::memcpy(f, x, sizeof f);
        const float wt[4] = {f[3], f[4], f[5], one - one * (f[3] + f[4] + f[5])};
        float to[2] = {0, 0}, own = 0;
        int rows[4];
        for (int k = 0; k < 4; k++) {
            rows[k] = -1;
            if (wt[k] == 0.0f) continue;
            const int a0 = (int)std::floor((float)x[24 + k] * scale + 1e-3f);
            if (a0 < 0 || a0 > 45) continue;
            rows[k] = a0;
            if (row_hand[a0] == -2) {
                const float* r = c + (48 + a0) * 4;
                // (its axes too: a forearm bone shares her wrist's origin, build 286)
                const Vec3 axes[3] = {{r[0], r[4], r[8]}, {r[1], r[5], r[9]}, {r[2], r[6], r[10]}};
                row_hand[a0] = ik_hand_of_bone(Vec3{r[3], r[7], r[11]}, &row_own[a0], &row_seg[a0], axes);
            }
            if (row_hand[a0] >= 0) to[row_hand[a0]] += wt[k], own += row_own[a0] ? wt[k] : 0.0f;
        }
        // (the finger segment it is mostly on, 90 percent or more of its weight: -1 none)
        int seg = -1;
        for (int k = 0; k < 4 && seg < 0; k++) {
            if (rows[k] < 0 || row_hand[rows[k]] < 0 || row_seg[rows[k]] < 0) continue;
            float w = 0;
            for (int m = 0; m < 4; m++)
                if (rows[m] >= 0 && row_hand[rows[m]] == row_hand[rows[k]] && row_seg[rows[m]] == row_seg[rows[k]])
                    w += wt[m];
            if (w >= 0.9f) seg = row_seg[rows[k]];
        }
        const int h = to[0] >= 0.5f ? 0 : to[1] >= 0.5f ? 1 : -1;
        if (h < 0) {  // (her forearm's own skin, half its weight or more on that forearm's bones: ArmMesh; the rig only)
#if !defined(__ANDROID__)
            static const bool arm_wanted = std::getenv("QUEST_SIM_SCRIPT") != nullptr;
#else
            constexpr bool arm_wanted = false;
#endif
            if (!arm_wanted) continue;
            float fa[2] = {0, 0};
            for (int k = 0; k < 4; k++) {
                if (rows[k] < 0) continue;
                const int a0 = rows[k];
                if (row_arm[a0] == -2) {
                    const float* r = c + (48 + a0) * 4;
                    const Vec3 axes[3] = {{r[0], r[4], r[8]}, {r[1], r[5], r[9]}, {r[2], r[6], r[10]}};
                    row_arm[a0] = ik_forearm_of_bone(Vec3{r[3], r[7], r[11]}, axes);
                }
                if (row_arm[a0] >= 0) fa[row_arm[a0]] += wt[k];
            }
            const int s = fa[0] >= 0.5f ? 0 : fa[1] >= 0.5f ? 1 : -1;
            if (s < 0 || !ok[s] || arm_mesh[s].v.size() >= 6000) continue;
            Vec3 q{};
            for (int k = 0; k < 4; k++) {
                if (rows[k] < 0) continue;
                const float* r = c + (48 + rows[k]) * 4;
                q = q + Vec3{r[0] * f[0] + r[1] * f[1] + r[2] * f[2] + r[3], r[4] * f[0] + r[5] * f[1] + r[6] * f[2] + r[7],
                             r[8] * f[0] + r[9] * f[1] + r[10] * f[2] + r[11]} * wt[k];
            }
            if (length(q - hand_mesh[s].wrist) <= 0.40f * U) arm_mesh[s].v.push_back(q);
            continue;
        }
        if (!ok[h] || hand_mesh[h].v.size() >= 6000) continue;
        Vec3 q{}, qk[4];
        for (int k = 0; k < 4; k++) {
            if (rows[k] < 0) continue;
            const float* r = c + (48 + rows[k]) * 4;
            qk[k] = Vec3{r[0] * f[0] + r[1] * f[1] + r[2] * f[2] + r[3], r[4] * f[0] + r[5] * f[1] + r[6] * f[2] + r[7],
                         r[8] * f[0] + r[9] * f[1] + r[10] * f[2] + r[11]};
            q = q + qk[k] * wt[k];
        }
        if (length(q - hand_mesh[h].wrist) > 0.25f * U) continue;
        HandMesh& hm = hand_mesh[h];
        if (!counted[h]) counted[h] = true, hm.draw_nv += nv, hm.draw_tri += ntris;  // (skin_watch)
        at_hand[(size_t)i] = h, at_index[(size_t)i] = (int)hm.v.size();
        for (int k = 0; k < 4; k++) {
            const bool on = rows[k] >= 0;
            // (-1 her hand's own bone, -2 another: her forearm's, which bends against her hand)
            hm.it.push_back((int8_t)(!on ? -1 : row_hand[rows[k]] == h ? row_seg[rows[k]] : -2));
            hm.iw.push_back(on ? wt[k] : 0.0f);
            hm.iq.push_back(on ? qk[k] : q);
        }
        hand_mesh[h].v.push_back(q);
        hand_mesh[h].vt.push_back((int8_t)(seg >= 0 ? seg : own >= 0.9f ? -2 : -1));
        if (own >= 0.9f) hand_mesh[h].rigid.push_back(q);
        if (seg >= 0) hand_mesh[h].fv.push_back(q), hand_mesh[h].fseg.push_back((uint8_t)seg);
    }
    for (int t = 0; tris && t < ntris; t++) {
        const int a = tris[t * 3], b = tris[t * 3 + 1], d = tris[t * 3 + 2];
        if (a >= nv || b >= nv || d >= nv) continue;
        const int h = at_hand[(size_t)a];
        if (h < 0 || at_hand[(size_t)b] != h || at_hand[(size_t)d] != h) continue;
        std::vector<int>& tr = hand_mesh[h].tri;
        tr.push_back(at_index[(size_t)a]), tr.push_back(at_index[(size_t)b]), tr.push_back(at_index[(size_t)d]);
    }
}

int combat_hand_finger_mesh(int h, const Vec3** v, const uint8_t** seg, Vec3 joint[5][3], Vec3& wrist, Vec3 knuckle[4],
                            Vec3 thumb[3]) {
    if (h < 0 || h > 1) return 0;
    const HandMesh& hm = hand_mesh[h];
    if (!hm.bones || hm.fv.empty() || hm.frame < rt_frame - 2) return 0;
    *v = hm.fv.data(), *seg = hm.fseg.data();
    std::memcpy(joint, hm.joint, sizeof hm.joint);
    wrist = hm.wrist;
    for (int k = 0; k < 4; k++) knuckle[k] = hm.knuckle[k];
    for (int k = 0; k < 3; k++) thumb[k] = hm.thumb[k];
    return (int)hm.fv.size();
}

bool combat_hand_drawn(int h, HandDrawn& out) {
    out = HandDrawn{};
    if (h < 0 || h > 1) return false;
    const HandMesh& hm = hand_mesh[h];
    if (!hm.bones || hm.v.empty() || hm.frame < rt_frame - 2 || hm.it.size() != hm.v.size() * 4 ||
        hm.iw.size() != hm.it.size() || hm.iq.size() != hm.it.size())
        return false;
    out.n = (int)hm.v.size(), out.ntri = (int)hm.tri.size() / 3, out.frame = hm.frame;
    out.v = hm.v.data(), out.it = hm.it.data(), out.iw = hm.iw.data(), out.iq = hm.iq.data();
    out.tri = hm.tri.empty() ? nullptr : hm.tri.data();
    out.wrist = hm.wrist;
    for (int k = 0; k < 4; k++) out.knuckle[k] = hm.knuckle[k];
    for (int k = 0; k < 3; k++) out.thumb[k] = hm.thumb[k];
    std::memcpy(out.joint, hm.joint, sizeof hm.joint);
    return true;
}

int combat_hand_mesh_report(int h, char* out, int n) {
    if (!out || n <= 1) return 0;
    HandDepth d;
    if (!hand_depth(h, d, nullptr)) return 0;
    int at = std::snprintf(out, (size_t)n, "her hand as drawn (frame %d, %d vertices) off the weapon at the nearest (below "
                           "0: in it): ", d.frame, d.n);
    at = std::min(std::max(at, 0), n - 1);
    at += hand_parts_text(d, out + at, n - at);
    at = std::min(at, n - 1);
    // (by the bone each vertex is on: the hand's own, the blends between bones, each finger's segments; - none on it)
    auto mm = [&](int b) { return d.bone_count[b] ? d.bone_deep[b] * 1000.0f : 0.0f; };
    if (at < n - 300) {
        at += std::snprintf(out + at, (size_t)(n - at), "; by bone (mm, vertices): its own %.1f (%d), blended %.1f (%d)",
                            mm(15), d.bone_count[15], mm(16), d.bone_count[16]);
        for (int f = 0; f < 5 && at < n - 60; f++) {
            at += std::snprintf(out + at, (size_t)(n - at), ", %c", "TIMRL"[f]);
            for (int j = 0; j < 3; j++) {
                const int b = f * 3 + j;
                at += d.bone_count[b] ? std::snprintf(out + at, (size_t)(n - at), "%s%.1f (%d)", j ? "/" : " ", mm(b),
                                                      d.bone_count[b])
                                      : std::snprintf(out + at, (size_t)(n - at), "%s-", j ? "/" : " ");
            }
        }
    }
    at = std::min(at, n - 1);
    // (session 65: her hand's own points as drawn in the weapon's model units: the wrist, the index and little knuckles,
    // the thumb's root and tip, each finger's tip (its last joint), to place a support pose by)
    {
        const HandMesh& hm = hand_mesh[h];
        Aff iK;
        if (at < n - 260 && inverse(mesh_held, iK)) {
            auto M = [&](Vec3 v) { return mul(iK.r, v) + iK.t; };
            const Vec3 w = M(hm.wrist), ki = M(hm.knuckle[0]), kl = M(hm.knuckle[3]), t0 = M(hm.thumb[0]),
                       t2 = M(hm.thumb[2] + (hm.thumb[2] - hm.thumb[1]) * 0.8f);
            at += std::snprintf(out + at, (size_t)(n - at), "; its points (model): wrist %.0f %.0f %.0f, knuckles 0 %.0f "
                                "%.0f %.0f 3 %.0f %.0f %.0f, thumb root %.0f %.0f %.0f tip %.0f %.0f %.0f, last joints",
                                w.x, w.y, w.z, ki.x, ki.y, ki.z, kl.x, kl.y, kl.z, t0.x, t0.y, t0.z, t2.x, t2.y, t2.z);
            for (int f = 1; f < 5 && at < n - 30; f++) {
                const Vec3 p = M(hm.joint[f][2]);
                at += std::snprintf(out + at, (size_t)(n - at), " %c %.0f %.0f %.0f", "TIMRL"[f], p.x, p.y, p.z);
            }
        }
    }
    at = std::min(at, n - 1);
    // (session 38, vr549: her forearm's own skin as drawn against the weapon, its nearest and how far behind her wrist
    // along her forearm; ArmMesh, the rig only)
    const ArmMesh& am = arm_mesh[h];
    Aff iH;
    if (at < n - 160 && !am.v.empty() && am.frame == mesh_held_frame && inverse(mesh_held, iH)) {
        float best = 1e9f;
        int in = 0;
        Vec3 near{};
        for (const Vec3& v : am.v) {
            const float c = shape_point(wf.profile, mul(iH.r, v) + iH.t) * wf.scale;
            if (c < 0) in++;
            if (c < best) best = c, near = v;
        }
        // (how far behind her wrist the nearest lies, along her forearm, and how far her forearm's vertices reach: cm)
        Vec3 E, W;
        float behind = -1.0f, lo = 0, hi = 0;
        if (ik_forearm(h, E, W) && length(W - E) > 1e-3f) {
            const Vec3 a = normalized(W - E);
            const float k = 100.0f / kUnitsPerMetre;
            behind = dot(W - near, a) * k, lo = 1e9f, hi = -1e9f;
            for (const Vec3& v : am.v) lo = std::min(lo, dot(W - v, a) * k), hi = std::max(hi, dot(W - v, a) * k);
        }
        at += std::snprintf(out + at, (size_t)(n - at), "; her forearm as drawn off the weapon at the nearest: %.1f mm, "
                            "%.1f cm behind her wrist, %d of %d vertices in it (they reach %.1f to %.1f cm behind it)",
                            best * 1000.0f, behind, in, (int)am.v.size(), lo, hi);
    }
    return std::min(at, n - 1);
}

float combat_forearm_clear(int h, const Pose& pose) {
    if (h < 0 || h > 1 || !wf.placed || wf.profile < 0 || !shape_ready(wf.profile)) return 1e9f;
    const ArmMesh& am = arm_mesh[h];
    Aff iH;
    if (am.v.empty() || !am.bones || am.frame < rt_frame - 2 || am.frame != mesh_held_frame || !inverse(mesh_held, iH))
        return 1e9f;
    // (her wrist in the hand's own frame as it was drawn, then where `pose` puts it)
    const Vec3 l = rotate(conjugate(am.shown.orientation), tracking_point(am.wrist) - am.shown.position);
    const Vec3 W1 = world_point(pose.position + rotate(pose.orientation, l));
    // (her forearm turned about her elbow onto it, stretched or shortened along its line as her arm reaches)
    const Vec3 a = am.wrist - am.elbow, b = W1 - am.elbow;
    const float la = length(a), lb = length(b);
    if (la < 1e-3f || lb < 1e-3f) return 1e9f;
    const Vec3 an = a * (1.0f / la);
    const Quat q = quat_arc(an, b * (1.0f / lb));
    float best = 1e9f;
    // Testing (session 38, vr588/vr591: the right-handed katana's place read her forearm 16 mm off the handle here, and
    // 10 mm into it, 6 cm behind her wrist, in every picture as played: her arm's solve turns her forearm with her hand
    // more than a turn about her elbow does): SH3_FIT_ARM=2 also reads her forearm carried with her hand as drawn (her
    // wrist's bend kept), the nearer of the two.
    static const bool carried = std::getenv("SH3_FIT_ARM") && std::atoi(std::getenv("SH3_FIT_ARM")) >= 2;
    for (const Vec3& v : am.v) {
        Vec3 r = v - am.elbow;
        r = r + an * (dot(r, an) * (lb / la - 1.0f));
        const Vec3 v1 = am.elbow + rotate(q, r);
        best = std::min(best, shape_point(wf.profile, mul(iH.r, v1) + iH.t) * wf.scale);
        if (carried) {
            const Vec3 lv = rotate(conjugate(am.shown.orientation), tracking_point(v) - am.shown.position);
            const Vec3 v2 = world_point(pose.position + rotate(pose.orientation, lv));
            best = std::min(best, shape_point(wf.profile, mul(iH.r, v2) + iH.t) * wf.scale);
        }
    }
    return best;
}

void combat_frame() {
    now += frame_dt();
    play_time = in_play() ? play_time + frame_dt() : 0.0f;
    if (!calib_loaded) load_calibration();
    if (!learned_loaded) load_learned();
    if (!head_known()) return;
    update_body_yaw();
    track_weapon();
    for (int h = 0; h < 2; h++) body_shown[h] = hands[h].shown;
    reload_frame();
    update_holsters();
    build_frame(wf_one_hand, false);
    update_two_hand();
    {   // the other hand onto and off the second grip, eased (two_w); none without a weapon in the hand to see
        const float want = hands[off_hand()].on_foregrip ? 1.0f : 0.0f;
        // 0.1.14 (the owner's 0.1.13 video: "the grips are a bit floaty, they don't really grab onto the gun
        // directly"; its log: a take eased over 25 frames, 0.2 s, a let-go over 0.3 s, the hand sliding on and off
        // the grip): taken in about 50 ms and let go in about 75 (rates 60 and 40, were 22 and 14), as a hand closes
        // on a grip; a take that would lay her hand in the weapon still goes on at once (took_at_once).
        two_w += (want - two_w) * ease_of(want > two_w ? 60.0f : 40.0f);
        if (std::fabs(want - two_w) < 0.01f) two_w = want;
        if (!in_hand || view_mode != ViewMode::kFirstPerson || !hands[off_hand()].valid) two_w = 0;
    }
    {   // 0.1.8: the weapons' own shapes (sh3vr_shape.cpp): built once their faces are taken; one just ready is checked
        // against its measured points (the grips' and capsules' lines lie inside it, the trigger's blade in or on it)
        static const char* names[kProfiles];
        for (int i = 0; i < kProfiles; i++) names[i] = kWeapons[i].name;
        const int p = shape_frame(names);
        if (p >= 0 && p < kProfiles) {
            const Hold& hd = kHolds[p];
            const Shape& sp = kShapes[p];
            char line[700];
            int at = std::snprintf(line, sizeof line, "palm point %.1f, second point %.1f; capsules' ends and middles:",
                                   shape_point(p, hd.palm), hd.second ? shape_point(p, hd.second_at) : 0.0f);
            for (int i = 0; i < sp.n && at < (int)sizeof line - 40; i++)
                at += std::snprintf(line + at, sizeof line - at, " %.1f/%.1f/%.1f (r %.1f)", shape_point(p, sp.c[i].a),
                                    shape_point(p, (sp.c[i].a + sp.c[i].b) * 0.5f), shape_point(p, sp.c[i].b), sp.c[i].r);
            if (kTriggers[p].on && at < (int)sizeof line - 40)
                std::snprintf(line + at, sizeof line - at, "; the trigger's blade %.1f/%.1f (r %.1f)",
                              shape_point(p, kTriggers[p].a), shape_point(p, kTriggers[p].b), kTriggers[p].r);
            rt_log("VR: %s's own shape against its measured points (units, negative inside): %s", kWeapons[p].name, line);
        }
    }
    place_weapon();
    hand_skin_step();  // 0.1.10: her palm as drawn, for the hand's own model (once)
    settle_heel();     // 0.1.10: her hand as drawn against the weapon, once per weapon (logged)
    anchor_check();    // (session 57: her main hand as drawn against its anchor: the rig's log, the grip debug view)
    ref_dump();        // (session 39, the rig: SH3_REF_DUMP, the game's own hands as drawn)
    ref_read_played(); // (session 39, the rig: SH3_FIT_REF, her hand as drawn against the game's)
    update_swings();
    if (hand_action.press_in > 0 && --hand_action.press_in == 0 && hand_action.frames > 0 && !hand_action.found)
        grab_frames = 3;
    const float main_trigger_now = main_hand() == kLeft ? fi.controls.left_trigger : fi.controls.right_trigger;
    if (hand_action.frames == 1 && !hand_action.found && hand_action.hand >= 0 && hand_action.hover >= 0 &&
        now < hand_action.retry_until && hands[hand_action.hand].valid && in_play() && !game.event_hold &&
        !game.gesture && main_trigger_now < 0.6f && now >= attack_until && now >= aim_pulse_until) {
        // 0.1.18 (issue 4): the hand could use something and the game used nothing yet: asked again (the button let go
        // for a frame first, so the game sees a new press), up to 2 s (the rig: after a shot she stood aiming, then
        // lowered the gun, 1.3 s that took no use). The trigger pulled or a swing under way ends it: the asking holds
        // the gun's trigger and the game's attack back, and the player's own wish comes first.
        hand_action.frames = 5;
        hand_action.press_in = 1;
        hand_action.tries++;
        grab_frames = 0;
        static int told = 0;
        if (told++ < 20)
            rt_log("VR: frame %d: the %s hand's use of event %d not taken yet (the game busy): asked again (%d)",
                   rt_frame, hand_action.hand == kLeft ? "left" : "right", hand_action.hover, hand_action.tries);
    } else if (hand_action.frames > 0 && --hand_action.frames == 0 && !hand_action.found && hand_action.hand >= 0) {
        // 0.1.7 (a player's 0.1.6 log: the left hand could use the hall's far door, event 48, again and again and no
        // use was ever logged): a closing hand's use that found nothing says so, with what the hand could use then
        // (every time it could use something; a hand closed on nothing only the first 20 times, so grabs at the air
        // never fill the log)
        static int told_nothing = 0;
        if (hand_action.hover >= 0 || told_nothing < 20) {
            if (hand_action.hover < 0) told_nothing++;
            rt_log("VR: frame %d: the %s hand closed at %.0f %.0f %.0f and the game used nothing there (the hand could "
                   "use %s%d as it closed)%s", rt_frame, hand_action.hand == kLeft ? "left" : "right",
                   hand_action.world.x, hand_action.world.y, hand_action.world.z,
                   hand_action.hover >= 0 ? "event " : "nothing: ", hand_action.hover,
                   hand_action.hover < 0 && told_nothing == 20 ? "; no more of these lines for a hand that could use nothing"
                                                                : "");
        }
        hand_action.hand = -1;
    }
    update_grabbing();
    update_door_hold();  // 0.1.10 (owner 170)
    kick = std::max(0.0f, kick - 90.0f * frame_dt());
    parts_frame();
    sounds_frame();
    struggle_frame();  // owner message 38: shakes counted while she is held
    // Her fingers on the weapon and the parts, with the hands as just posed (sh3vr_body.cpp).
    body_fingers();
}

Pose hand_pose_round(int hand, Vec3 at, Vec3 rod, Vec3 palm) { return hand_round(hand, at, rod, palm); }

// The PC rig (xr_sim's "lh_at_second 1", session 13): the held weapon's second grip as last placed (tracking), so a
// check can put the other controller there (its lh_x/lh_y/lh_z then offsets from it) on every weapon alike.
bool sim_second_spot(float out[3]) {
    if (!wf_one_hand.placed || !wf_one_hand.hold || !wf_one_hand.hold->second) return false;
    // (0.1.8: the natural spot as moved by the player's own, not where the hand wrapped it: the hand is put where a
    // player's would be)
    Vec3 at = second_natural(wf_one_hand) + second_offset(wf_one_hand);
    const float pump = reload_pump_back();
    if (pump > 0) at = at - wf_one_hand.fwd * (pump * kUnitsPerMetre);
    const Vec3 s = frame_point(wf_one_hand, at);
    out[0] = s.x, out[1] = s.y, out[2] = s.z;
    return true;
}
// The PC rig (xr_sim's "lh_at_holster N" / "rh_at_holster N", 0.1.6): a holster's place (tracking), N 1 the gun's, 2
// the melee weapon's, 3 the belt pouch, 4 the chest pocket, 5 the ammo pouch, 6 the shoulder ammo pocket; lh_x... then
// metres from it (the radius options checked at a known distance).
bool sim_holster_spot(int n, float out[3]) {
    if (n < 1 || n > kHolsterCount) return false;
    const Vec3 s = holster_place(n - 1);
    out[0] = s.x, out[1] = s.y, out[2] = s.z;
    return true;
}
// The PC rig (xr_sim's "grip_spot N", 0.1.7): the VR menu's "Two-hand grip spot" set as the menu would.
void sim_grip_spot(int v) {
    opt.grip_spot = std::clamp(v, 0, 3);
    rt_log("[sim] Two-hand grip spot set to %d", opt.grip_spot);
}

// 0.1.11 (owner 194): the VR menu's "Weapon in hand" rows, for the weapon drawn, else the one equipped (the menu is
// opened from the game's menus, so the game is paused under it and the weapon cannot change meanwhile). Rows 0-2 move
// it in her hand (in_hand_shift: right, up, forward; 0.5 cm a step, 5 cm each way at most), row 3 tilts it with her hand
// on the controller (TurnUpDegrees, as sh3quest_weapons.ini always could; 2 degrees a step, 90 at most); either way its
// shots, muzzle flash and guide dot leave its barrel as drawn. Each change is written to sh3quest_weapons.ini at once.
namespace {
int adjust_profile(int* weapon = nullptr) {
    if (!calib_loaded) load_calibration();  // (never write over the player's file before it is read)
    const int w = game.weapon > 0 ? game.weapon : game.weapon_slot;
    if (weapon) *weapon = w;
    return w > 0 ? profile_of(w) : -1;
}
float& adjust_value(int p, int k) { return k < 3 ? calib[p].hand_cm[k] : calib[p].turn_deg[0]; }
void log_adjust(int w, int p, const char* why) {
    const Calib& c = calib[p];
    rt_log("VR: frame %d: %s %s: in her hand %.1f cm right, %.1f up, %.1f forward; tilted %.0f degrees up "
           "(sh3quest_weapons.ini written)", rt_frame, weapon_name(w), why, c.hand_cm[0], c.hand_cm[1], c.hand_cm[2],
           c.turn_deg[0]);
}
}  // namespace
bool weapon_adjust_name(std::string& name) {
    int w = 0;
    if (adjust_profile(&w) < 0) return false;
    name = weapon_name(w);
    return true;
}
std::string weapon_adjust_text(int k) {
    const int p = adjust_profile();
    if (p < 0 || k < 0 || k > 3) return "no weapon";
    const float v = adjust_value(p, k);
    static const char* const kWays[4][2] = {{"left", "right"}, {"down", "up"}, {"back", "forward"}, {"down", "up"}};
    char buf[64];
    if (std::fabs(v) < 0.01f) std::snprintf(buf, sizeof buf, k < 3 ? "0 cm" : "0 degrees");
    else if (k < 3) std::snprintf(buf, sizeof buf, "%.1f cm %s", std::fabs(v), kWays[k][v > 0 ? 1 : 0]);
    else std::snprintf(buf, sizeof buf, "%.0f degrees %s", std::fabs(v), kWays[k][v > 0 ? 1 : 0]);
    return buf;
}
bool weapon_adjust_step(int k, int dir) {
    int w = 0;
    const int p = adjust_profile(&w);
    if (p < 0 || k < 0 || k > 3 || dir == 0) return false;
    float& v = adjust_value(p, k);
    const float step = k < 3 ? 0.5f : 2.0f, most = k < 3 ? kInHandMostCm : 90.0f;
    v = std::clamp(std::round((v + (dir > 0 ? step : -step)) / step) * step, -most, most);
    if (std::fabs(v) < 0.001f) v = 0.0f;  // (no "-0" in the file)
    write_default_calibration();
    log_adjust(w, p, "moved");
    return true;
}
int weapon_adjust_reset(bool all) {
    int w = 0;
    const int p = adjust_profile(&w);
    if (!all && p < 0) return 0;
    for (int s = 0; s < kProfiles; s++) {
        if (!all && s != p) continue;
        for (int k = 0; k < 4; k++) adjust_value(s, k) = 0.0f;
    }
    write_default_calibration();
    if (all) rt_log("VR: frame %d: every weapon back at its fitted place in her hand, level (sh3quest_weapons.ini "
                    "written)", rt_frame);
    else log_adjust(w, p, "back at its fitted place");
    return all ? kProfiles : 1;
}
// The PC rig (xr_sim's "adjust_axis K" / "adjust_steps N" / "adjust_reset N"): the rows changed as the menu would.
void sim_weapon_adjust(int k, int n) {
    rt_log("[sim] Weapon in hand row %d stepped %d times", k, n);
    for (int i = 0; i < std::abs(n); i++) weapon_adjust_step(k, n > 0 ? 1 : -1);
}
void sim_weapon_adjust_reset(bool all) {
    rt_log("[sim] Weapon in hand: %s put back", all ? "every weapon" : "the weapon in the hand");
    weapon_adjust_reset(all);
}
Quat quat_from_axes(Vec3 x, Vec3 y, Vec3 z) { return quat_of_axes(x, y, z); }

bool weapon_point(Vec3 model, Vec3& tracking) {
    if (!wf.placed) return false;
    tracking = frame_point(wf, model);
    return true;
}
bool weapon_dir(Vec3 model, Vec3& tracking) {
    if (!wf.placed) return false;
    tracking = frame_dir(wf, model);
    return true;
}
bool weapon_model_point(Vec3 tracking, Vec3& model) {
    if (!wf.placed) return false;
    model = model_of(wf, tracking);
    return true;
}
bool weapon_forward(Vec3& base, Vec3& fwd) {
    if (!wf.placed) return false;
    base = wf.base;
    fwd = rotate(wf.turn, Vec3{0, 0, -1});
    return true;
}
bool weapon_signature(uint32_t nv, uint32_t np) {
    const WeaponInfo* w = info_of(game.weapon);
    if (!w || view_mode != ViewMode::kFirstPerson) return false;
    for (int i = 0; i < w->sigs; i++)
        if (w->nv[i] == nv && w->np[i] == np) return true;
    return false;
}
bool weapon_reach(Vec3& from, Vec3& to) {
    if (!reach_valid) return false;
    from = reach_from;
    to = reach_to;
    return true;
}
int weapon_capsules(Capsule* out, int max, bool with_flash) {
    int n = 0;
    if (wf.placed) {
        Cap caps[kCapMax];
        const int nc = shape_caps(wf, caps);
        const float s = calib[wf.profile].scale;
        for (int i = 0; i < nc && n < max; i++)
            out[n++] = {world_point(frame_point(wf, caps[i].a)), world_point(frame_point(wf, caps[i].b)), caps[i].r * s};
    } else if (reach_valid && n < max) {
        // A weapon still in her animated hand: a rod along its line, where it is drawn (held back with the hand).
        const Vec3 held = normalized(reach_to - reach_from) * -wall_back;
        out[n++] = {world_point(reach_from + held), world_point(reach_to + held), 0.03f * kUnitsPerMetre};
    }
    // Just after a shot: the muzzle flash and its smoke, 1.2 m along the barrel, are not the world (session 6, run
    // vr51: the guide dot jumped from the floor 3.8 m ahead onto the flash 0.6 m past the muzzle for two frames).
    Vec3 from, dir;
    if (with_flash && now < flash_until && n < max && gun_ray(from, dir))
        out[n++] = {world_point(from), world_point(from + dir * 1.2f), 0.25f * kUnitsPerMetre};
    return n;
}
float weapon_clearance(int hand, Vec3 a, Vec3 b) {
    if (!wf.placed) return 1e9f;
    Vec3 ma = model_of(wf, a), mb = model_of(wf, b);
    float best = 1e9f;
    const int mh = main_hand();
    if (weapon_mesh_on() && shape_ready(wf.profile)) {
        // 0.1.8: the weapon's own shape (sh3vr_shape.cpp); the other hand on the shotgun's pump as it is drawn back
        // meets the pump where it is (the shape at rest, the hand's query moved forward with it)
        const float pump = hand != mh && hand_role[hand] == 2 ? reload_pump_back() : 0.0f;
        if (pump > 0) ma = ma + wf.fwd * (pump * kUnitsPerMetre), mb = mb + wf.fwd * (pump * kUnitsPerMetre);
        // (0.1.10: a point, one sample, as shape_segment takes it: her hand's skin, a vertex at a time)
        best = ma.x == mb.x && ma.y == mb.y && ma.z == mb.z ? shape_point(wf.profile, ma)
                                                           : shape_segment(wf.profile, ma, mb);
    } else {
        Cap caps[kCapMax];
        const int nc = shape_caps(wf, caps);
        for (int i = 0; i < nc; i++) best = std::min(best, seg_seg(ma, mb, caps[i].a, caps[i].b) - caps[i].r);
    }
    if (hand != mh && hand_role[mh] == 1 && native_shown[mh] < 0 && grip_fit_mode() != 0) {
        // 0.1.8: her main hand's own fingers and palm as drawn round the grip (the other hand wraps them, never through)
        Vec3 ha[18], hb[18];
        float hr[18];
        const int nh = body_hand_capsules(mh, ha, hb, hr, 18);
        float closest = best * wf.scale;
        for (int i = 0; i < nh; i++) closest = std::min(closest, seg_seg(a, b, ha[i], hb[i]) - hr[i]);
        // (session 38: and, in the grips' fit, her main hand's skin as drawn, each vertex 2.5 mm round, its vertices
        // about 5 mm apart; the capsules, inside it, stand for its inside: body_hand_skin_points. The fit alone: in play
        // its 400 vertices against every query of the other hand's fingers each frame would cost the headset's frame)
        // Session 38 (vr536, build 300: the maul's other hand, 0.3 mm off its shaft in vr533's fit, came 3.3 mm into it
        // as played: in the fit its thumb rested against her main hand's skin, as played it closes on to 0.65 and the
        // skin between it and her palm goes into the shaft): SH3_FIT_PLAY=1 (the rig) leaves this out of the fit too,
        // so the fit poses and reads the other hand exactly as it is played; her main hand as drawn is still kept out
        // of it by the fit's reading of her whole hand (hand_skin_between, body_grip_mesh).
        static const bool as_played = std::getenv("SH3_FIT_PLAY") != nullptr;
        const Vec3* sk = nullptr;
        Vec3 lo, hi;
        const int ns = grip_fit_mode() == 1 && !as_played ? body_hand_skin_points(mh, &sk, &lo, &hi) : 0;
        if (ns > 0) {
            const Vec3 gap{std::max(0.0f, std::max(lo.x - std::max(a.x, b.x), std::min(a.x, b.x) - hi.x)),
                           std::max(0.0f, std::max(lo.y - std::max(a.y, b.y), std::min(a.y, b.y) - hi.y)),
                           std::max(0.0f, std::max(lo.z - std::max(a.z, b.z), std::min(a.z, b.z) - hi.z))};
            if (length(gap) - 0.0025f < closest)
                for (int i = 0; i < ns; i++) closest = std::min(closest, seg_seg(a, b, sk[i], sk[i]) - 0.0025f);
        }
        return closest;
    }
    if (hand != mh) {
        // The main hand's fist round the grip (its fingers about 1.8 cm over the grip's surface).
        const Hold& hd = *wf.hold;
        best = std::min(best, seg_seg(ma, mb, wf.palm - hd.rod * 24.0f, wf.palm + hd.rod * 24.0f) - 20.0f);
    }
    return best * wf.scale;
}
bool grip_fit_mode_on() { return grip_fit_mode() != 0; }
GripTrigger weapon_trigger_at(float pull) {
    GripTrigger t;
    if (!wf.placed || wf.profile < 0 || !kTriggers[wf.profile].on || !weapon_is_gun()) return t;
    const int p = wf.profile;
    const TriggerBlade& k = kTriggers[p];
    const Quat q = trigger_turn(p, wf.fwd, pull);
    t.on = true;
    t.a = frame_point(wf, trigger_moved(p, q, k.a));
    t.b = frame_point(wf, trigger_moved(p, q, k.b));
    t.r = k.r * wf.scale;
    t.pad = kTriggerPad[p];
    t.up = frame_dir(wf, wf.up);
    return t;
}
GripTrigger weapon_trigger() { return weapon_trigger_at(0.0f); }
// Session 31: how far (degrees) the trigger of the gun in the main hand is turned as drawn: as far as her trigger
// finger, drawn, has pushed it (body_trigger_shown); 0 in the third-person view (the game's own hands).
float weapon_trigger_turn() {
    if (!wf.placed || !in_hand || wf.profile < 0 || !kTriggers[wf.profile].on || !weapon_is_gun() ||
        view_mode != ViewMode::kFirstPerson)
        return 0.0f;
    return body_trigger_shown(main_hand()) * kTriggers[wf.profile].turn;
}
bool weapon_trigger_place(uint32_t nv, uint32_t np, float m[12]) {
    for (int i = 0; i < 12; i++) m[i] = i % 5 == 0 ? 1.0f : 0.0f;
    const WeaponInfo* w = info_of(game.weapon);
    if (!w || weapon_trigger_turn() <= 0.0f) return false;
    bool same = false;
    for (int s = 0; s < w->sigs && s < 4; s++) same |= w->nv[s] == nv && w->np[s] == np;
    if (!same) return false;  // (not the gun in her hand)
    const int p = wf.profile;
    const Quat q = trigger_turn(p, wf.fwd, weapon_trigger_turn() / kTriggers[p].turn);
    const Vec3 X = rotate(q, Vec3{1, 0, 0}), Y = rotate(q, Vec3{0, 1, 0}), Z = rotate(q, Vec3{0, 0, 1});
    const Vec3 t = kTriggers[p].pin - rotate(q, kTriggers[p].pin);
    const float r[3][4] = {{X.x, Y.x, Z.x, t.x}, {X.y, Y.y, Z.y, t.y}, {X.z, Y.z, Z.z, t.z}};
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 4; j++) m[i * 4 + j] = r[i][j];
    return true;
}
int weapon_hand_role(int hand) { return hand >= 0 && hand < 2 ? hand_role[hand] : 0; }
// Session 36: what the fingers on the weapon meet (sh3vr_body.cpp's wrap kept while it is the same): the profile held
// and whether its own shape is ready (-1: no weapon placed).
int weapon_shape_key() {
    if (!wf.placed || wf.profile < 0) return -1;
    return wf.profile * 2 + (weapon_mesh_on() && shape_ready(wf.profile) ? 1 : 0);
}
// Session 56 (build 384's vr1278, the rig's SH3_SHAPE_WITHHOLD=40: as on a weapon's first draw ever, before its own
// shape is built, her fingers and thumb closed round the capsules standing in for it, her hand as drawn 1 to 15 mm into
// the weapon itself on every weapon; build 385's vr1282: held open there, 4 to 17 mm in it, her knuckles' skin and her
// thumb): until the weapon's own shape is built (its draws taken 1 frame in, built in 0.1 to 0.3 s on the PC) the weapon
// is held back, its draws taken for its shape but not drawn (d3d8.c, sh3vr_weapon_held_back), nor its shadow, her hand
// as the player holds it (body_fingers); then it is drawn and her hand closes round it. Once per weapon: its shape is
// kept for every later game (sh3vr_shape.cpp). Held back 1.5 s in the hand at the most (its take waits while it fires or
// is reloaded, and a shape out of bounds is never built): past that it is drawn, her hand closed round the capsules
// standing in for it, as before, until its shape is built (logged once a weapon). The rig's SH3_STANDIN_HIDE=0: drawn,
// closed round the capsules as before.
bool weapon_shape_standin() {
    static const bool hide = !(std::getenv("SH3_STANDIN_HIDE") && std::atoi(std::getenv("SH3_STANDIN_HIDE")) == 0);
    constexpr double kHeldBackMost = 1.5;
    if (!hide || !wf.placed || wf.profile < 0 || !weapon_mesh_on() || shape_ready(wf.profile)) return false;
    if (placed_weapon != game.weapon || now - placed_at < kHeldBackMost) return true;
    static uint32_t told = 0;
    if (wf.profile < 32 && !(told & (1u << wf.profile))) {
        told |= 1u << wf.profile;
        rt_log("VR: frame %d: %s's own shape not built %.1f s into its first draw (%d frames in the hand): drawn, her "
               "hand round the shapes standing in for it until it is", rt_frame, weapon_name(game.weapon), kHeldBackMost,
               placed_frames);
    }
    return false;
}
// The other hand's share of the second grip (0 at its controller .. 1 on the grip; 0 for the main hand): letting go it
// eases back to the controller over about 0.15 s (session 17: the body's surface hold leaves it alone until then).
float weapon_two_share(int hand) { return hand == off_hand() ? two_w : 0.0f; }
int native_hand_group(int hand) { return hand >= 0 && hand < 2 && wf.placed ? native_shown[hand] : -1; }
float weapon_hold_curl(int hand) {
    if (!wf.placed) return 0.8f;
    if (hand_role[hand] != 2) return wf.hold->curl;
    const SecondTest* t = second_test(wf.profile);
    return t && t->curl >= 0 ? t->curl : wf.hold->second_curl;
}
float weapon_hold_thumb(int hand) {
    if (!wf.placed || hand_role[hand] != 2) return -1.0f;
    const SecondTest* t = second_test(wf.profile);
    return t && t->thumb >= 0 ? t->thumb : wf.hold->second_thumb;
}
bool weapon_is_gun() {
    const WeaponInfo* w = info_of(game.weapon);
    return w && w->kind == kGun;
}
bool weapon_thumb_wraps() {
    const WeaponInfo* w = info_of(game.weapon);
    return w && (w->kind == kGun || w->kind == kStun);
}
// 0.1.11: the other hand's ease onto the second grip (two_w: 0 off it .. 1 on it), for her fingers' wraps (body_fingers)
float combat_two_hand_ease() { return two_at_once && two_w > 0.001f ? 1.0f : two_w; }  // (session 57: two_at_once)
bool combat_two_at_once() { return two_at_once; }
bool combat_second_turning() { return second_turn.moving; }  // (0.1.12, session 49: second_turned)
// Session 65: the other hand's authored curls on its second grip (support_curls), index to little finger.
bool combat_support_curls(int h, float out[4]) {
    static AnchorEnv env;
    anchor_env_read(env, "SH3_SUPPORT", support_curls, nullptr);
    if (!wf.placed || !wf.hold || h == main_hand() || hand_role[h] != 2 || other_surface(wf) ||
        !second_anchor_of(wf.profile))
        return false;
    const GripAnchor& s = support_curls[wf.profile];
    if (!s.on) return false;
    out[0] = s.knuckle.x, out[1] = s.knuckle.y, out[2] = s.knuckle.z, out[3] = s.turn;
    return true;
}

bool hand_action_at(Vec3& world) {
    if (hand_action.frames <= 0 || hand_action.hand < 0 || hand_action.found || !opt.take_by_hand) return false;
    world = hand_action.world;
    return true;
}

// Session 11 (ask 28, "drawers, objects, handles, doors"): each frame of play, where a free hand reaching out is (its
// palm, world), so sh3.c asks the game's action check there without the button and the hand feels what it can use
// before it closes (hand_hover). The same conditions as update_grabbing's.
bool hand_reach_point(int h, Vec3& world) {
    // after 0.5 s of play (vr171: a single play frame between the opening's shots felt the game's own event)
    if (!opt.grabbing || !opt.take_by_hand || play_time < 0.5f || !map_ready() || h < 0 || h > 1) return false;
    const HandState& s = hands[h];
    // 0.1.18 (issue 4): the hand holding the weapon too (it stays in the hand after a fight): it feels and uses what
    // it reaches (update_grabbing)
    if (!s.valid || s.on_foregrip || reload_owns_hand(h) || light_hand == h) return false;
    if (door_hold.hand == h) return false;  // 0.1.10: holding a door's handle
    for (int k = 0; k < kHolsterCount; k++)
        if (holster_on(k) && holsters[k].hovered[h]) return false;
    if (!hand_reaching(s)) return false;
    world = world_point(s.shown.position + rotate(s.shown.orientation, Vec3{0, -0.06f, 0}));
    return true;
}

// What hand_reach_point's check found (an event, a floor item as 0x400 + its place, or -1): a light tick when a hand
// comes onto something it can use ("Extra vibration": pickups and doors), once until it leaves it.
void hand_hover(int h, int event, bool door) {
    int* on = hover_event;
    if (h < 0 || h > 1) return;
    hover_door[h] = event >= 0 && door;  // (0.1.10)
    const bool by_hand = hover_door[h] && opt.door_by_hand;  // (0.1.10: take_by_hand is on, or no hand hovers)
    // (0.1.10: the door's hint, once, as soon as the label is free while a hand is on a door; vr492: at the first
    // touch another line was up, so it waited for the second)
    if (by_hand) tip_event(kTipDoor);
    if (event == on[h]) return;
    if (event >= 0) {
        rt_log("VR: frame %d: the %s hand can use event %d (%s)", rt_frame, h == kLeft ? "left" : "right", event,
               by_hand ? "a door: gripping its handle and pulling it opens it" : "closing it uses it");
        if (opt.haptic_extra >= 1) buzz(h, 0.18f, 0.025f, 220.0f);
    }
    on[h] = event;
}

void hand_action_found(int event) {
    if (event < 0 || hand_action.found || hand_action.hand < 0) return;
    hand_action.found = true;
    rt_log("VR: the %s hand used event %d at %.0f %.0f %.0f", hand_action.hand == kLeft ? "left" : "right", event,
           hand_action.world.x, hand_action.world.y, hand_action.world.z);
    if (opt.haptic_extra >= 1) buzz(hand_action.hand, 0.45f, 0.06f, 150.0f);  // "Extra vibration": pickups and doors
    // a sound for every VR action (session 11): the hand closing on the item, the handle or the thing examined (the
    // game's own door, pick-up chime or message follows)
    hand_sound(kSoundTake, hand_action.world);
    hand_used_at = now;
    hand_used_world = hand_action.world;
}

// 0.1.7 (a player on 0.1.6: "Sometimes it's not very clear if one has properly interacted with a door or object"): the
// action button found something the game uses now (a door, an item, a thing to examine): a soft knock and tick from the
// hand that pressed it (A: the right controller's) and a short buzz in it, before the game's own door, chime or message.
void button_action_found(int event, int pass) {
    const int h = kRight;
    const Vec3 at = hands[h].valid ? world_point(hands[h].grip.position) : world_point(fi.head.position);
    rt_log("VR: frame %d: the action button used event %d (pass %d): a tick and a buzz in the %s hand", rt_frame, event,
           pass, h == kLeft ? "left" : "right");
    buzz(h, 0.40f, 0.05f, 160.0f);
    hand_sound(kSoundUse, at);
}

// Session 11 (owners 42-43): the game's message after a hand used something stands by that thing (sh3vr.cpp's UI).
bool recent_hand_use(Vec3& world, float seconds) {
    if (hand_used_at < 0 || now - hand_used_at > seconds) return false;
    world = hand_used_world;
    return true;
}

void combat_pad(Sh3VrPad& p, uint16_t& add, bool& block_attack) {
    (void)p;
    enum { kA = 1, kB = 2, kRT = 7, kLS = 10 };
    // No weapon in the hand (holstered, or none): the trigger does not attack. LIST 46: nor a gun with its magazine out
    // or its slide (pump) still to work.
    block_attack = game.weapon < 0 || !in_hand || reload_blocks_fire();
    // The flashlight in a hand: that hand's trigger turns it on and off (the off hand's already does: map_pad), and
    // the main hand holding it never attacks.
    if (light_hand >= 0) {
        const bool t = (light_hand == kLeft ? fi.controls.left_trigger : fi.controls.right_trigger) > 0.6f;
        if (light_hand == main_hand()) {
            block_attack = true;
            if (t && !light_trigger_down) light_frames = 4;
        }
        light_trigger_down = t;
    }
    // Into the Radius's chest lamp (the owner: "similar to how into the radius handles its pocket lamp"): the main hand
    // at the light pocket with no weapon in it switches the lamp where it is with its trigger (its grip takes it off;
    // the off hand's trigger switches it anywhere, map_pad).
    {
        static bool was_pulled = false;
        const int mh = main_hand();
        const bool t = (mh == kLeft ? fi.controls.left_trigger : fi.controls.right_trigger) > 0.6f;
        if (t && !was_pulled && light_hand < 0 && block_attack && holster_on(kLightPocket) &&
            holsters[kLightPocket].hovered[mh] && view_mode == ViewMode::kFirstPerson) {
            light_frames = 4;
            buzz(mh, 0.3f, 0.03f);
            rt_log("VR: frame %d: the flashlight switched on her chest by the %s hand's trigger", rt_frame,
                   mh == kLeft ? "left" : "right");
        }
        was_pulled = t;
    }
    if (grab_frames > 0 || hand_action.press_in > 0) {
        // 0.1.18 (issue 4): a hand's use is the game's action button with no aim held (with it held, an attack)
        block_attack = true;
    } else {
        if (now < aim_pulse_until) add |= 1u << kRT;
        if (now >= attack_from && now < attack_until) add |= 1u << kA;
    }
    if (grab_frames > 0) {
        add |= 1u << kA;
        grab_frames--;
    }
    if (light_frames > 0) {
        add |= 1u << kLS;
        light_frames--;
    }
    if (pouch_frames > 0) {
        add |= 1u << kB;
        pouch_frames--;
    }
}

bool weapon_shown_in_hand() { return in_hand && game.weapon >= 0 && view_mode == ViewMode::kFirstPerson; }
bool combat_trigger_readies() {
    return game.weapon == 9 && in_hand && opt.physical_melee && view_mode == ViewMode::kFirstPerson;
}
bool combat_gun_in_hand() {
    const WeaponInfo* w = info_of(game.weapon);
    return w && (w->kind == kGun || w->kind == kStun) && in_hand && view_mode == ViewMode::kFirstPerson;
}

bool gun_ray(Vec3& from, Vec3& dir) {
    const int mh = main_hand();
    const WeaponInfo* w = info_of(game.weapon);
    if (!w || (w->kind != kGun && w->kind != kStun) || !in_hand || !hands[mh].valid) return false;
    const Calib& c = calib_of(game.weapon);
    // Along the barrel from the muzzle, as the weapon is placed (two hands' turn in, the recoil's kick not); a weapon
    // whose hold is not measured: along the controller.
    Quat q = hands[mh].aim.orientation;
    Vec3 d = rotate(q, Vec3{0, 0, -1});
    if (wf.placed) {
        q = wf.aim_turn;
        d = rotate(q, Vec3{0, 0, -1});
    } else {
        Vec3 line;
        if (two_hand_line(game.weapon, line)) d = line;
    }
    if (c.aim_pitch != 0 || c.aim_yaw != 0) {
        const Vec3 right = rotate(q, Vec3{1, 0, 0}), up = rotate(q, Vec3{0, 1, 0});
        d = rotate(quat_axis(right, rad(c.aim_pitch)), d);
        d = rotate(quat_axis(up, rad(-c.aim_yaw)), d);
    }
    dir = normalized(d);
    if (wf.placed) {
        WeaponFrame a = wf;
        a.turn = wf.aim_turn;
        from = frame_point(a, muzzle_point(wf.hold));
    } else from = hands[mh].aim.position + dir * w->muzzle;
    return true;
}

bool combat_weapon_map(Vec3& point, Vec3& dir, bool from_hand) {
    // Drawn in the hand this frame or the one before (the game's update runs before its draw): anything older is
    // a weapon put away, a view change or a scene.
    Aff map;
    if (!in_hand || view_mode != ViewMode::kFirstPerson || !live_weapon_map(map)) return false;
    Vec3 p = mul(map.r, point) + map.t;
    Vec3 d = mul(map.r, dir);
    // Mode 0 reads her hand bone, mode 1 the weapon's matrix: both as the game animated them (the matrix is not moved,
    // combat_weapon_world), so both take the map.
    (void)from_hand;
    if (!std::isfinite(p.x + p.y + p.z + d.x + d.y + d.z)) return false;
    point = p;
    if (length(d) > 1e-6f) dir = normalized(d) * length(dir);  // the game's length kept (a unit direction stays one)
    return true;
}

namespace {
// D3D's row-vector 4x4 (row 3 the place) as the map's column-vector form (r[i][j] = m[j][i]), and back
Aff from_d3d(const float m[16]) {
    Aff a;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) a.r.m[i][j] = m[j * 4 + i];
    a.t = {m[12], m[13], m[14]};
    return a;
}
}  // namespace

bool combat_weapon_world(float m[16], const float base[16]) {
    // m is the weapon in her own space; base her world matrix (the game's world place of it: m then base, 0x4954E0)
    const Aff B = from_d3d(base), L = from_d3d(m);
    Aff back;
    if (!inverse(B, back)) return false;
    const Aff W = mul(B, L);
    w_game = W;
    w_game_frame = rt_frame;
    // Recorded only, never moved: the knife's blade is drawn from this matrix, and moved it was moved twice,
    // stretched a metre from the hand (run vr78). The flash follows her hand, not it (vr75).
    return false;
}

bool weapon_guide_dot() {
    const WeaponInfo* w = info_of(game.weapon);
    return w && (w->kind == kGun || w->kind == kStun) && calib_of(game.weapon).guide_dot;
}

bool melee_hold_still() { return now < still_until; }

// 0.1.6 (owner 111, the arms twisting while two-handing): the weapon in the hand has the other hand on its second grip
// (more than half taken), for her body to keep facing the head (sh3vr.cpp's facing).
bool weapon_two_handed() { return in_hand && two_w > 0.5f; }

const char* weapon_name(int slot) {
    const WeaponInfo* w = info_of(slot);
    if (base_slot(slot) == 17) return "unlimited submachine gun";
    switch (base_slot(slot)) {  // the extras (session 13, vr192 pictures), whether or not they share a hold
        case 9: return "beam saber";
        case 10: return "flamethrower";
        case 13: return "gold pipe";
        case 14: return "silver pipe";
        }
    return w ? w->name : slot > 0 ? "an extra weapon" : "no weapon";
}

bool last_draw_was_weapon() { return weapon_draw_now; }

namespace {

// The game's own grips (above): her hand bone in the weapon's held bone, from the game's pose of both this frame (the
// weapon's palette as the game sent it, before VR places it; her hand as the game posed it, sh3vr_ik.cpp), taken once
// it has held still 8 frames (a hand that is not on the weapon, or still moving to it, is never taken).
void capture_native(int slots, const int* pal_bone, const float vsc[96][4]) {
    const int p = profile_of(game.weapon);
    const Hold* hd = hold_of(game.weapon);
    if (p < 0 || !hd) return;
    int held = -1;
    for (int k = 0; k < slots && held < 0; k++)
        if (pal_bone && pal_bone[k] == hd->bone) held = k;
    if (held < 0 && hd->bone < slots && (!pal_bone || pal_bone[hd->bone] < 0)) held = hd->bone;
    if (held < 0 || !bone_affine(vsc, held)) return;
    Aff wi;
    if (!inverse(read_bone(vsc, held), wi)) return;
    static const char* const kSide[2] = {"left", "right"};
    for (int h = 0; h < 2; h++) {
        const int group = native_group_of(p, h);
        NativeGrip& n = native[p][h];
        if (group < 0 || (n.have && !n.seeded)) continue;  // (session 56: one known before it is read, read too)
        Vec3 axes[3], origin;
        int frame = -1;
        if (!ik_game_hand(h, axes, origin, frame) || rt_frame - frame > 1) {
            n.still = 0;
            continue;
        }
        const Vec3 o = mul(wi.r, origin) + wi.t;
        Vec3 ax[3];
        for (int i = 0; i < 3; i++) ax[i] = normalized(mul(wi.r, axes[i]));
        // Her wrist within 35 cm of where that hand holds the weapon (the hold's measured fist centre), else she is not
        // holding it with that hand now.
        const Vec3 near = h == kRight ? hd->palm : hd->second_at;
        if (length(o - near) > 0.35f * kUnitsPerMetre) {
            n.still = 0;
            continue;
        }
        bool still = n.still > 0 && length(o - n.last_o) < 0.5f;
        for (int i = 0; i < 3 && still; i++) still = dot(ax[i], n.last_ax[i]) > 0.99996f;
        n.still = still ? n.still + 1 : 1;
        n.last_o = o;
        for (int i = 0; i < 3; i++) n.last_ax[i] = ax[i];
        if (n.still < 8) continue;
        // The controller's grip point in her hand bone (her hand at a grip pose at the origin), into the weapon.
        Vec3 a0[3], o0;
        if (!ik_hand_bone_for_pose(h, Pose{}, a0, o0)) continue;
        const Vec3 l = Vec3{dot(o0 * -1.0f, a0[0]), dot(o0 * -1.0f, a0[1]), dot(o0 * -1.0f, a0[2])} * kUnitsPerMetre;
        const Vec3 palm = o + ax[0] * l.x + ax[1] * l.y + ax[2] * l.z;
        // Session 13 (vr190, vr193: the shotgun's left hand on the receiver's front, 15.8 cm behind the pump; the
        // submachine gun's open hand past its muzzle, 12.5 cm off; both drawn there as the second grip): the game's
        // own hand is taken only where it holds the grip: its fist's centre within 8 cm of the measured one on a gun
        // (the good ones were 3-4 cm off; one submachine gun pose 5.6), 12 on a melee weapon (the steel pipe's
        // right hand 9 cm along its tube). Else her finger hand goes round the measured grip, and a later still pose
        // is tried again.
        // vr194: the submachine gun's left hand taken at 5.7 cm was the game's open palm flat on the receiver's side,
        // its fingers in the air (not a grip): a gun's second hand only within 4 cm (none of the game's are), so her
        // finger hand cups the measured grip (the shotgun's pump from below, vr194 c07450).
        // Session 14: never on a gun. The submachine gun's grip raised to its receiver's floor (vr197) lies 4.1 cm from
        // that open palm (112.5 31.9 -21.4), a hair over the 4; the shotgun's (15.8 cm) and the flamethrower's (10.6) are
        // no grips either: every gun's second hand is her finger hand round the measured grip.
        const WeaponInfo* wi_ = info_of(game.weapon);
        const bool gun_ = wi_ && wi_->kind == kGun;
        const float limit = (gun_ ? (h == kRight ? 0.08f : -1.0f) : 0.12f) * kUnitsPerMetre;
        if (length(palm - near) > limit) {
            static int refused[kProfiles][2];
            if (refused[p][h]++ % 600 == 0)
                rt_log("VR native grip: %s, %s hand (her group %d): the game's own hand %.1f cm from the grip (its fist at "
                       "%.1f %.1f %.1f, the grip's %.1f %.1f %.1f, over %.0f): not taken, her finger hand on the grip",
                       weapon_name(game.weapon), kSide[h], group, length(palm - near) / kUnitsPerMetre * 100.0f, palm.x,
                       palm.y, palm.z, near.x, near.y, near.z, limit / kUnitsPerMetre * 100.0f);
            n.still = 0;
            continue;
        }
        // (session 56: against the grip known before it was read: how far apart)
        const int was = n.have ? n.seeded : 0;
        float off_o = 0.0f, off_palm = 0.0f, least_dot = 1.0f;
        if (was) {
            off_o = length(o - n.o), off_palm = length(palm - n.palm);
            for (int i = 0; i < 3; i++) least_dot = std::min(least_dot, dot(ax[i], n.ax[i]));
        }
        const bool moved = was && (off_o > 0.05f || off_palm > 0.05f || least_dot < 0.99999f);
        n.o = o;
        for (int i = 0; i < 3; i++) n.ax[i] = ax[i];
        n.palm = palm;
        n.have = true, n.seeded = 0;
        char also[200] = "";
        if (was)
            std::snprintf(also, sizeof also, "; known before it was read (%s): %s (%.2f units, the fist %.2f, the axes "
                          "%.5f)", was == 1 ? (hd->bone == 0 ? "her hand bone" : "kKnownGrips") : "kept from an earlier game",
                          moved ? "this reading taken, the weapon moved" : "the same", off_o, off_palm, least_dot);
        rt_log("VR native grip: %s, %s hand (her group %d, game frame %d against weapon frame %d): her hand bone at "
               "%.1f %.1f %.1f in the weapon's bone %d, axes %.4f %.4f %.4f | %.4f %.4f %.4f | %.4f %.4f %.4f; the "
               "fist's centre at %.1f %.1f %.1f (the measured hold's %.1f %.1f %.1f, %.1f cm off)%s",
               weapon_name(game.weapon), kSide[h], group, frame, rt_frame, o.x, o.y, o.z, hd->bone, ax[0].x, ax[0].y,
               ax[0].z, ax[1].x, ax[1].y, ax[1].z, ax[2].x, ax[2].y, ax[2].z, n.palm.x, n.palm.y, n.palm.z, near.x,
               near.y, near.z, length(n.palm - near) / kUnitsPerMetre * 100.0f, also);
        if (was != 2 || moved) save_grips();  // (one kept and read the same: the file holds it)
    }
}

// testing (session 5): SH3_WEAPON_BONES=1 logs, for each weapon drawn in the hand, every skinned stride-48 draw of few
// bones in the first 240 frames after it changed (the melee weapons' and the extras' signatures, with their bones), and
// once, 60 frames after the change (the idle pose), the weapon's palette: each slot's model bone, its 3x4 and its place
// against the held bone (inverse(B0) Bk: how the game poses the second part against the body).
void diag_draw(uint32_t nv, uint32_t np, uint32_t stride, int pal_count, const int* pal_bone, const float vsc[96][4]) {
    static int on = -1;
    if (on < 0) on = std::getenv("SH3_WEAPON_BONES") ? 1 : 0;
    if (!on || stride != 48 || pal_count <= 0 || pal_count > 4 || view_mode != ViewMode::kFirstPerson) return;
    static int last_w = -99, change_frame = -1000, nsigs = 0;
    static uint32_t sigs[32][2];
    static bool full_logged = false;
    if (game.weapon != last_w) {
        last_w = game.weapon;
        change_frame = rt_frame;
        nsigs = 0;
        full_logged = false;
    }
    if (rt_frame - change_frame > 240) return;
    bool seen = false;
    for (int i = 0; i < nsigs; i++) seen |= sigs[i][0] == nv && sigs[i][1] == np;
    if (!seen && nsigs < 32) {
        sigs[nsigs][0] = nv, sigs[nsigs][1] = np;
        nsigs++;
        rt_log("weapon bones: weapon %d (%s), frame %d: a skinned draw %u/%u, %d bones (model bones %d %d %d %d)",
               game.weapon, weapon_name(game.weapon), rt_frame, nv, np, pal_count, pal_bone[0],
               pal_count > 1 ? pal_bone[1] : -9, pal_count > 2 ? pal_bone[2] : -9, pal_count > 3 ? pal_bone[3] : -9);
    }
    if (full_logged || rt_frame - change_frame < 60 || !weapon_signature(nv, np)) return;
    full_logged = true;
    rt_log("weapon bones: weapon %d (%s) %u/%u idle palette, %d slots:", game.weapon, weapon_name(game.weapon), nv, np,
           pal_count);
    Aff b0;
    const bool have0 = bone_affine(vsc, 0);
    if (have0) b0 = read_bone(vsc, 0);
    Aff inv0;
    const bool inv_ok = have0 && inverse(b0, inv0);
    for (int k = 0; k < pal_count; k++) {
        const Aff b = read_bone(vsc, k);
        rt_log("  slot %d bone %d: [%.4f %.4f %.4f | %.1f] [%.4f %.4f %.4f | %.1f] [%.4f %.4f %.4f | %.1f]", k, pal_bone[k],
               b.r.m[0][0], b.r.m[0][1], b.r.m[0][2], b.t.x, b.r.m[1][0], b.r.m[1][1], b.r.m[1][2], b.t.y, b.r.m[2][0],
               b.r.m[2][1], b.r.m[2][2], b.t.z);
        if (inv_ok && k > 0) {
            const Aff rel = mul(inv0, b);
            rt_log("    against slot 0: [%.4f %.4f %.4f | %.2f] [%.4f %.4f %.4f | %.2f] [%.4f %.4f %.4f | %.2f]",
                   rel.r.m[0][0], rel.r.m[0][1], rel.r.m[0][2], rel.t.x, rel.r.m[1][0], rel.r.m[1][1], rel.r.m[1][2],
                   rel.t.y, rel.r.m[2][0], rel.r.m[2][1], rel.r.m[2][2], rel.t.z);
        }
    }
}

// The pass being drawn: a moving part's offset (model units) after every bone, or VR's own mesh placed in the world.
bool apply_pass(float vsc[96][4], int slots) {
    PassPlace pp;
    const int pass = parts_pass();
    if (pass <= 0 || !parts_pass_place(pass, pp) || pp.kind == 0) return false;
    Aff m;
    for (int r = 0; r < 3; r++) {
        m.r.m[r][0] = pp.m[r * 4], m.r.m[r][1] = pp.m[r * 4 + 1], m.r.m[r][2] = pp.m[r * 4 + 2];
        (&m.t.x)[r] = pp.m[r * 4 + 3];
    }
    for (int k = 0; k < slots; k++) {
        if (pp.kind == 2) {
            write_bone(vsc, k, m);
            continue;
        }
        // Any bone with a real matrix (a weapon scaled by its adjustment has rows longer or shorter than 1; a collapsed
        // one's are zero and stay so).
        const Aff b = read_bone(vsc, k);
        bool real = true;
        for (int r = 0; r < 3 && real; r++) {
            const float l = b.r.m[r][0] * b.r.m[r][0] + b.r.m[r][1] * b.r.m[r][1] + b.r.m[r][2] * b.r.m[r][2];
            real = std::isfinite(l) && l > 1e-4f && l < 100.0f && std::isfinite((&b.t.x)[r]);
        }
        if (real) write_bone(vsc, k, mul(b, m));
    }
    return true;
}

}  // namespace

// The weapon in the hand (LIST 24): its held bone's palette slot (the model bone d3d8.c read each slot from, else the
// slot of that number) put where the hold places it, the weapon's other bones kept as the game poses them against it
// (B' = H inverse(B_held) B: faces stitched between its parts stay as drawn); hidden while holstered; a weapon whose hold
// is not measured stays in her animated hand. Then the pass being drawn (sh3vr_parts.cpp).
// The held bone's matrix as the hand in VR holds the weapon this frame (H: the hold's palm at the hand, turned with it).
bool hold_matrix(Aff& H) {
    if (!wf.placed) return false;
    const float s = calib[wf.profile].scale;
    for (int i = 0; i < 3; i++) {
        Vec3 e{};
        (&e.x)[i] = 1;
        const Vec3 col = world_dir(rotate(wf.turn, frame_local(wf, e))) * s;
        H.r.m[0][i] = col.x, H.r.m[1][i] = col.y, H.r.m[2][i] = col.z;
    }
    H.t = world_point(wf.base) - mul(H.r, wf.palm);
    return true;
}

// Owner 61 (session 15, run vr216): the beam saber's blade is a draw of its own, not part of the hilt's 126/154 mesh:
// 24 vertices, 30 indices, one palette slot (model bone 1) whose x row the game keeps at 0 while the beam is off and
// stretches as it extends. It is drawn just before the hilt and has no signature, so nothing moved it: the lit blade
// stayed at her animated hand (by her hip), the green bar across the view. It takes the hilt's map, the game's weapon
// -> the one in the hand this frame (the hold's H x inverse(the held bone in the weapon) x inverse(the game's
// weapon)), its stretch kept; holstered, collapsed with the hilt. Only a draw whose bone sits at the game's hilt.
bool saber_blade_draw(uint32_t nv, uint32_t np, int pal_count, const int* pal_bone, float vsc[96][4]) {
    if (game.weapon != 9 || nv != 24 || np != 30 || pal_count != 1 || (pal_bone && pal_bone[0] != 1)) return false;
    if (!bone_finite(vsc, 0) || rt_frame - w_game_frame > 1) return false;
    const Aff b = read_bone(vsc, 0);
    if (length(b.t - w_game.t) > 400.0f) return false;  // not at the game's own hilt (vr216: 76 units from it)
    if (!in_hand) {
        Aff z{};
        z.t = b.t;
        write_bone(vsc, 0, z);
        return true;
    }
    Aff H, ih, iw;
    if (!held_in_weapon_known || !hold_matrix(H) || !inverse(held_in_weapon, ih) || !inverse(w_game, iw)) return false;
    const Aff moved = mul(mul(mul(H, ih), iw), b);
    static int told = 0;
    if (told < 3 && b.r.m[0][0] * b.r.m[0][0] + b.r.m[1][0] * b.r.m[1][0] + b.r.m[2][0] * b.r.m[2][0] > 0.01f) {
        told++;
        rt_log("VR: frame %d: the beam saber's blade (its own draw) moved from her animated hand (%.0f %.0f %.0f) to the "
               "hilt in the hand (%.0f %.0f %.0f)", rt_frame, b.t.x, b.t.y, b.t.z, moved.t.x, moved.t.y, moved.t.z);
    }
    write_bone(vsc, 0, moved);
    return true;
}

// 0.1.9 (owner 164): the weapon drawn again in a mirror's reflection of her: its bones turned over (the first whole
// bone's determinant below 0), as the game reflects them about the glass.
static bool weapon_palette_mirrored(const float vsc[96][4], int slots) {
    for (int k = 0; k < slots; k++) {
        if (!bone_affine(vsc, k)) continue;
        const R3 r = read_bone(vsc, k).r;
        const float d = r.m[0][0] * (r.m[1][1] * r.m[2][2] - r.m[1][2] * r.m[2][1]) -
                        r.m[0][1] * (r.m[1][0] * r.m[2][2] - r.m[1][2] * r.m[2][0]) +
                        r.m[0][2] * (r.m[1][0] * r.m[2][1] - r.m[1][1] * r.m[2][0]);
        return d < -0.25f;
    }
    return false;
}
// ... never taken for the one in her hand (its place would set the shots', the effects' and the hold's numbers from the
// mirror's side of the glass). With the mirror's map X (sh3vr_ik.cpp ik_mirror_bones, its reflection of her this frame
// or the last) and the hand's map of this frame or the last (game_to_hand, from the weapon in her hand), it is placed
// as that one is, through the reflection: each bone back through the glass, moved as the one in the hand, the pass's
// part with it, then reflected again (B' = X rel X^-1 B): the reflection holds it where she does. Holstered, collapsed
// as the one in her hand. Without those maps, left as the game drew it. 3: a reflection's weapon (marked as hers in
// the stencil, never her shadow's caster: d3d8.c).
static int mirror_weapon_draw(float vsc[96][4], int slots) {
    if (!in_hand) {
        for (int b = 0; b < slots; b++)
            if (bone_affine(vsc, b)) {
                Aff z{};
                z.t = read_bone(vsc, b).t;
                write_bone(vsc, b, z);
            }
        return 3;
    }
    float x[16];
    Aff X, iX;
    if (!ik_mirror_map(x) || game_to_hand_frame < 0 || rt_frame - game_to_hand_frame > 1) return 3;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) X.r.m[i][j] = x[j * 4 + i];  // row-vector rows -> column form
    X.t = Vec3{x[12], x[13], x[14]};
    if (!inverse(X, iX)) return 3;
    for (int k = 0; k < slots; k++)
        if (bone_finite(vsc, k)) write_bone(vsc, k, mul(game_to_hand, mul(iX, read_bone(vsc, k))));
    apply_pass(vsc, slots);
    for (int k = 0; k < slots; k++)
        if (bone_finite(vsc, k)) write_bone(vsc, k, mul(X, read_bone(vsc, k)));
    static int told = -100000;
    if (rt_frame - told >= 600) {
        told = rt_frame;
        rt_log("VR: frame %d: the weapon in her reflection (a mirror) held as the one in her hand, through the "
               "reflection", rt_frame);
    }
    return 3;
}

int combat_weapon_draw(uint32_t nv, uint32_t np, uint32_t stride, int pal_count, const int* pal_bone, float vsc[96][4]) {
    weapon_draw_now = false;
    mesh_slot = mesh_sig = -1;
    diag_draw(nv, np, stride, pal_count, pal_bone, vsc);
    {
        // testing (session 15, owner 61): SH3_SABER_BONES=F logs, at frames F and F+30, every skinned draw while the
        // beam saber is out (its blade, a 24/30 part with its own texture, is not the hilt's 126/154 draw): its
        // palette's bones (model bone, row lengths, place)
        static int at = -2;
        if (at == -2) at = std::getenv("SH3_SABER_BONES") ? std::atoi(std::getenv("SH3_SABER_BONES")) : -1;
        if (at >= 0 && game.weapon == 9 && (rt_frame == at || rt_frame == at + 30) && nv && nv < 400) {
            const int n = pal_count > 0 ? std::min(pal_count, kBones) : 0;
            rt_log("saber draw: frame %d: %u/%u, stride %u, %d palette slots", rt_frame, nv, np, stride, n);
            for (int k = 0; k < n; k++) {
                const float* r0 = vsc[kPaletteStart + k * 3];
                const float* r1 = vsc[kPaletteStart + k * 3 + 1];
                const float* r2 = vsc[kPaletteStart + k * 3 + 2];
                rt_log("  slot %d (model bone %d): x %.3f %.3f %.3f, y %.3f %.3f %.3f, z %.3f %.3f %.3f, at %.0f %.0f %.0f", k,
                       pal_bone ? pal_bone[k] : -1, r0[0], r1[0], r2[0], r0[1], r1[1], r2[1], r0[2], r1[2], r2[2], r0[3],
                       r1[3], r2[3]);
            }
        }
    }
    const WeaponInfo* w = info_of(game.weapon);
    // 0.1.9 (owner 167, a player's 0.1.7 video at 11:21, the store's back room, "Stay back!": "during a cutscene, a
    // pistol didnt render in the 1st person view of her shooting, but it rendered in the 3rd person one"): a scene that
    // draws her away from her place with the eyes in her head (ik_scene_eyes) poses her hands and the weapon in them
    // itself, but the weapon was still moved to the controller (nowhere near the scene's hands) or, holstered, put away
    // (nothing drawn). Now it is left where the scene's hands hold it, marked as hers as the weapon in her hand is (her
    // own shadows leave it alone, it casts its shadow with her body; faded only right at the eyes); the beam saber's
    // blade, a draw of its own, stays on its hilt. A part of VR's own falling still shows where it is.
    if (w && view_mode == ViewMode::kFirstPerson && ik_scene_eyes()) {
        const bool blade =
            game.weapon == 9 && nv == 24 && np == 30 && pal_count == 1 && (!pal_bone || pal_bone[0] == 1);
        if (blade || weapon_signature(nv, np)) {
            weapon_draw_now = true;
            PassPlace pp;
            if (!blade && parts_pass() > 0 && parts_pass_place(parts_pass(), pp) && pp.kind == 2)
                apply_pass(vsc, pal_count > 0 ? std::min(pal_count, kBones) : kBones);
            static int told = -100000;
            if (rt_frame - told >= 600) {
                told = rt_frame;
                rt_log("VR: frame %d: a scene draws her with the eyes in her head: %s%s (weapon %d) left in the scene's "
                       "hands", rt_frame, w->name, blade ? "'s blade" : "", game.weapon);
            }
            return blade ? 2 : 1;
        }
    }
    if (w && view_mode == ViewMode::kFirstPerson && map_ready() && saber_blade_draw(nv, np, pal_count, pal_bone, vsc)) {
        weapon_draw_now = true;  // faded as the weapon is (near the eyes only), not as her body
        // 2: a glow, so d3d8.c keeps it out of her own-mesh shadow (a beam of light casts none), its pixels still
        // marked as the weapon's (not darkened by the game's shadows)
        return 2;
    }
    if (!w || view_mode != ViewMode::kFirstPerson || !map_ready() || !weapon_signature(nv, np)) return 0;
    if (weapon_palette_mirrored(vsc, pal_count > 0 ? std::min(pal_count, kBones) : kBones))
        return mirror_weapon_draw(vsc, pal_count > 0 ? std::min(pal_count, kBones) : kBones);
    weapon_draw_now = true;
    bool known = false;
    for (int i = 0; i < n_strides; i++) known |= skinned_strides[i] == stride;
    if (!known && n_strides < 4) {
        skinned_strides[n_strides++] = stride;
        rt_log("VR: the weapons' skinned vertices are %u bytes (Heather's own draws are told by it too)", stride);
    }
    const int slots = pal_count > 0 ? std::min(pal_count, kBones) : kBones;
    capture_native(slots, pal_bone, vsc);
    if (!in_hand) {
        // Holstered: the weapon's bones collapsed to a point (nothing drawn), its parts with it.
        for (int b = 0; b < slots; b++)
            if (bone_affine(vsc, b)) {
                Aff z{};
                z.t = read_bone(vsc, b).t;
                write_bone(vsc, b, z);
            }
        if (parts_pass() > 0) {
            PassPlace pp;
            if (parts_pass_place(parts_pass(), pp) && pp.kind == 2) apply_pass(vsc, slots);  // a part falling still shows
        }
        return 1;
    }
    bool changed = false;
    if (wf.placed) {
        int held = -1;
        for (int k = 0; k < slots && held < 0; k++)
            if (pal_bone && pal_bone[k] == wf.hold->bone) held = k;
        if (held < 0 && wf.hold->bone < slots && (!pal_bone || pal_bone[wf.hold->bone] < 0)) held = wf.hold->bone;
        static int not_found = 0;
        if (held < 0 || !bone_affine(vsc, held)) {
            if (not_found++ < 4)
                rt_log("VR: %s's held bone %d is not in its palette (%d slots): left in her hand", w->name, wf.hold->bone,
                       slots);
        } else {
            Aff H;
            hold_matrix(H);
            Aff inv_held;
            if (inverse(read_bone(vsc, held), inv_held)) {
                const Aff rel = mul(H, inv_held);
                game_gun = read_bone(vsc, held).t;
                game_gun_frame = rt_frame;
                game_to_hand = rel;  // the game's weapon -> the one in the hand (its shots and effects: 0x4954E0)
                game_to_hand_frame = rt_frame;
                // The palette drawn is always the game's own (her animated hand's, from the update before this frame:
                // run vr70), so the held bone against that update's weapon matrix is where it sits in the weapon.
                {
                    const Aff hb = read_bone(vsc, held);
                    Aff iw, ik;
                    if (rt_frame - w_game_frame <= 1 && inverse(w_game, iw)) {
                        const Aff k = mul(iw, hb);
                        static int told = 0;
                        if (told++ < 3 || (now < flash_until && told < 12))
                            rt_log("VR: frame %d: %s's held bone in its weapon matrix at %.1f %.1f %.1f (was %.1f %.1f "
                                   "%.1f)", rt_frame, w->name, k.t.x, k.t.y, k.t.z, held_in_weapon.t.x, held_in_weapon.t.y,
                                   held_in_weapon.t.z);
                        held_in_weapon = k;
                        held_in_weapon_known = true;
                    }
                    if (held_in_weapon_known && inverse(held_in_weapon, ik)) {
                        vr_weapon = mul(H, ik);
                        vr_weapon_frame = rt_frame;
                    }
                }
                // The rest of the palette with it, scaled bones too (bone_finite: a weapon part the game stretches or
                // collapses keeps that). The beam saber's blade is not here: a draw of its own (saber_blade_draw).
                {
                    static int at = -2;
                    if (at == -2) at = std::getenv("SH3_SABER_BONES") ? std::atoi(std::getenv("SH3_SABER_BONES")) : -1;
                    if (at >= 0 && (rt_frame == at || rt_frame == at + 30)) {
                        rt_log("saber bones: frame %d: %s %u/%u, %d slots, held %d:", rt_frame, w->name, nv, np, slots, held);
                        for (int k = 0; k < slots; k++) {
                            const float* r0 = vsc[kPaletteStart + k * 3];
                            const float* r1 = vsc[kPaletteStart + k * 3 + 1];
                            const float* r2 = vsc[kPaletteStart + k * 3 + 2];
                            rt_log("  slot %d (model bone %d): rows %.3f %.3f %.3f long, at %.0f %.0f %.0f, unit rows %d", k,
                                   pal_bone ? pal_bone[k] : -1, std::sqrt(r0[0] * r0[0] + r0[1] * r0[1] + r0[2] * r0[2]),
                                   std::sqrt(r1[0] * r1[0] + r1[1] * r1[1] + r1[2] * r1[2]),
                                   std::sqrt(r2[0] * r2[0] + r2[1] * r2[1] + r2[2] * r2[2]), r0[3], r1[3], r2[3],
                                   bone_affine(vsc, k));
                        }
                    }
                }
                for (int k = 0; k < slots; k++)
                    if (k == held ? bone_affine(vsc, k) : bone_finite(vsc, k))
                        write_bone(vsc, k, k == held ? H : mul(rel, read_bone(vsc, k)));
                changed = true;
                // (0.1.8: this draw's held slot and which of the weapon's draws it is, for its own shape)
                mesh_slot = held;
                for (int i = 0; i < w->sigs; i++)
                    if (w->nv[i] == nv && w->np[i] == np) mesh_sig = i;
            }
        }
    }
    changed |= apply_pass(vsc, slots);
    return changed ? 1 : 0;
}

// 0.1.8 (owner messages 146-148: the fingers' collision on the weapons too, "guns/weapons/melee weapons"): the weapon's
// faces for its own shape (sh3vr_shape.cpp), from a draw of it just made in the hand (d3d8.c her_shadow_capture, by
// sh3vr_shadow_part): each vertex skinned as the game's vertex shader skins it (sh3vr_ik.cpp shadow_part's way: three
// weights and a fourth, each a palette slot) with the constants it was drawn with, then into the held bone's model units
// by the inverse of the held slot as drawn, each face wound to its vertices' normals' side (outward). Taken once the
// weapon has been in the hand for 36 frames running, whole and at rest: no reload under way (no part out of it or in a
// hand, the slide or pump forward), no shot within 0.3 s of its flash; its own moving part at rest, its trigger not
// pulled. (Session 56: first taken 1 frame in, a field to use at once, and taken again at 36 to check it: sh3vr_shape.cpp)
void combat_weapon_mesh(const uint8_t* v48, int nv, const uint16_t* tris, int nt, const float* c, uint32_t key) {
    const WeaponInfo* w = info_of(game.weapon);
    if (!w || !wf.placed || !in_hand || mesh_slot < 0 || mesh_slot >= kBones || mesh_sig < 0 || !v48 || !tris || !c ||
        nv <= 0 || nt <= 0 || wf.profile < 0)
        return;
    const int p = wf.profile;
    const int wait = shape_wanted(p);
    if (!wait || placed_frames < wait || placed_weapon != game.weapon || now < flash_until + 0.3f ||
        reload_blocks_fire() || reload_owns_hand(kLeft) || reload_owns_hand(kRight) || reload_pump_back() > 0.0f)
        return;
    // (session 31: every pass of it at rest in the frame taken, as the shape takes one frame's draws: its moving part
    // forward and its trigger not pulled past 2 degrees (one turned less is taken where it is drawn, a fraction of a
    // millimetre off); before, a frame with the slide held back took the frame without the slide)
    if (weapon_trigger_turn() > 2.0f) return;
    for (int k = 1; k < 8; k++) {
        PassPlace pp;
        if (!parts_pass_place(k, pp)) break;
        if (pp.kind != 1) continue;
        const float id[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
        for (int i = 0; i < 12; i++)
            if (std::fabs(pp.m[i] - id[i]) > (i % 4 == 3 ? 0.01f : 1e-4f)) return;  // the moving part not at rest
    }
    if (const int pass = parts_pass()) {
        PassPlace pp;
        if (!parts_pass_place(pass, pp) || pp.kind == 2) return;  // a part in a hand or falling: not the weapon
    }
    Aff H, iH;
    for (int r = 0; r < 3; r++) {
        const float* row = c + (kPaletteStart + mesh_slot * 3 + r) * 4;
        H.r.m[r][0] = row[0], H.r.m[r][1] = row[1], H.r.m[r][2] = row[2];
        (&H.t.x)[r] = row[3];
    }
    if (!inverse(H, iH)) return;
    static std::vector<Vec3> pos, nrm;
    static std::vector<float> faces;
    pos.resize((size_t)nv);
    nrm.resize((size_t)nv);
    const float one = c[0], scale = c[3] / 255.0f;
    for (int i = 0; i < nv; i++) {
        const uint8_t* x = v48 + (size_t)i * 48;
        float f[12];
        std::memcpy(f, x, sizeof f);
        const float wt[4] = {f[3], f[4], f[5], one - one * (f[3] + f[4] + f[5])};
        Vec3 q{}, n{};
        for (int k = 0; k < 4; k++) {
            if (wt[k] == 0.0f) continue;
            const int a0 = (int)std::floor((float)x[24 + k] * scale + 1e-3f);
            if (a0 < 0 || a0 > 45) continue;
            const float* r = c + (48 + a0) * 4;
            q = q + Vec3{r[0] * f[0] + r[1] * f[1] + r[2] * f[2] + r[3], r[4] * f[0] + r[5] * f[1] + r[6] * f[2] + r[7],
                         r[8] * f[0] + r[9] * f[1] + r[10] * f[2] + r[11]} * wt[k];
            n = n + Vec3{r[0] * f[7] + r[1] * f[8] + r[2] * f[9], r[4] * f[7] + r[5] * f[8] + r[6] * f[9],
                         r[8] * f[7] + r[9] * f[8] + r[10] * f[9]} * wt[k];
        }
        pos[(size_t)i] = mul(iH.r, q) + iH.t;
        nrm[(size_t)i] = mul(iH.r, n);
        if (!std::isfinite(pos[(size_t)i].x) || !std::isfinite(pos[(size_t)i].y) || !std::isfinite(pos[(size_t)i].z)) return;
    }
    faces.clear();
    faces.reserve((size_t)nt * 9);
    for (int t = 0; t < nt; t++) {
        int a = tris[t * 3], b = tris[t * 3 + 1], cc = tris[t * 3 + 2];
        if (a >= nv || b >= nv || cc >= nv) continue;
        const Vec3 g = cross(pos[(size_t)b] - pos[(size_t)a], pos[(size_t)cc] - pos[(size_t)a]);
        if (dot(g, g) < 1e-10f) continue;  // no area
        if (dot(g, nrm[(size_t)a] + nrm[(size_t)b] + nrm[(size_t)cc]) < 0) std::swap(b, cc);
        for (int v : {a, b, cc}) faces.push_back(pos[(size_t)v].x), faces.push_back(pos[(size_t)v].y), faces.push_back(pos[(size_t)v].z);
    }
    if (!faces.empty()) shape_add(p, mesh_sig, w->sigs, key, faces.data(), (int)(faces.size() / 9));
}

// LIST 24 (session 13): the extra weapons (unlimited submachine gun, flamethrower, beam saber...: slots 9, 10, 13, 14,
// 17) have no mesh signature, so combat_weapon_draw leaves them alone and they hung in her ANIMATED hand, away from
// the controller. Their model's bones, as the game posed them (sh3.c's 0x45EC00 wrapper, a small model while a
// weapon is out), are carried with her hand to her IK hand at the controller (ik_hand_carry: from the game's hand bone
// to VR's), the way the game holds them kept; holstered, collapsed to a point as the known weapons are. Only for a
// model whose bone 0 sits on her animated right hand (where the game hangs every weapon).
int combat_weapon_bones(float* bones, int n) {
    // (0.1.9, owner 167: in a scene that draws her with the eyes in her head the weapon stays in the scene's hands)
    if (n < 1 || n > 4 || view_mode != ViewMode::kFirstPerson || !map_ready() || game.weapon <= 0 || info_of(game.weapon) ||
        ik_scene_eyes())
        return 0;
    float m0[16];
    std::memcpy(m0, bones, sizeof m0);
    {
        // 0.1.9 (owner 164): the same weapon in a mirror's reflection of her (its bone turned over): carried through the
        // reflection to the reflection's hand (sh3vr_ik.cpp ik_mirror_carry), never taken for the one on her hand
        const float d = m0[0] * (m0[5] * m0[10] - m0[6] * m0[9]) - m0[1] * (m0[4] * m0[10] - m0[6] * m0[8]) +
                        m0[2] * (m0[4] * m0[9] - m0[5] * m0[8]);
        if (d < -0.25f) return ik_mirror_carry(kRight, bones, n, in_hand) ? 1 : 0;
    }
    if (!ik_hand_carry(kRight, m0, true)) return 0;  // not on her animated right hand: not the weapon
    static int told = -1;
    if (told != game.weapon) {
        told = game.weapon;
        rt_log("VR: %s (weapon %d, no hold of its own): %s, carried from her animated hand to her hand as posed", weapon_name(game.weapon),
               game.weapon, in_hand ? "in the hand" : "holstered (not drawn)");
    }
    if (!in_hand) {
        for (int b = 0; b < n; b++) {
            float* m = bones + 16 * b;
            for (int i = 0; i < 12; i++) m[i] = 0.0f;
        }
        return 1;
    }
    // Her right hand, the one the game holds every weapon in (with "Left-handed" her IK right hand is where VR poses it).
    for (int b = 0; b < n; b++) ik_hand_carry(kRight, bones + 16 * b, false);
    return 1;
}


// The flashlight held in a hand (session 7): its model is Heather's part 48 (group 32), a flat box 8 x 5 x 4 cm skinned
// to bone 4 alone (mesh dump vr104: local x -7.2..32.3 her up, y -55.6..-30.4, z 66.4..85.3 her forward, the lens on
// the +z face). In the hand the box's up runs along the controller's up, its lens along the controller's pointing, its
// middle where sh3vr_body.cpp found her fingers hold it from the side (body_light_place: the palm on one side, the
// fingers over its lower front, the thumb on its top; the beam from the lens' clear upper part), else 3 cm ahead of
// the fist.
namespace {
constexpr float kLightCentre[3] = {12.55f, -43.0f, 75.85f};  // the box's middle, bone 4's space (units)
constexpr float kLightLens = 85.3f;                           // the lens face's z
struct LightFrame {
    Vec3 x, y, z, centre, lens;
};
bool light_in_hand(LightFrame& f) {
    if (light_hand < 0 || view_mode != ViewMode::kFirstPerson || !map_ready()) return false;
    const HandState& s = hands[light_hand];
    if (!s.valid) return false;
    // The pointing (aim) turned as the drawn hand is turned from the tracked grip (a hand held back at a wall).
    const Quat o = s.shown.orientation * conjugate(s.grip.orientation) * s.aim.orientation;
    f.z = normalized(world_dir(rotate(o, Vec3{0, 0, -1})));
    Vec3 up = world_dir(rotate(o, Vec3{0, 1, 0}));
    up = up - f.z * dot(up, f.z);
    if (length(up) < 1e-3f) return false;
    f.x = normalized(up);
    f.y = cross(f.z, f.x);  // right-handed as her bone 4 is (z = x cross y)
    // The beam leaves 2 units ahead of the lens' part her fingers leave clear (session 8: they hold its lower front,
    // as a phone is held to take a picture; before, its middle, under her fingers).
    Vec3 c, lens;
    if (body_light_place(light_hand, c, lens)) {
        f.centre = world_point(s.shown.position + rotate(s.shown.orientation, c));
        f.lens = world_point(s.shown.position + rotate(s.shown.orientation, lens)) + f.z * 2.0f;
    } else {
        f.centre = world_point(s.shown.position) + f.z * (0.03f * kUnitsPerMetre);
        f.lens = f.centre + f.z * (kLightLens - kLightCentre[2] + 2.0f);
    }
    return true;
}
}  // namespace

int combat_flashlight_bone(float m[16]) {
    LightFrame f;
    if (!light_in_hand(f)) return 0;
    // D3D row-vector 4x4 as the game keeps bones: rows 0-2 the bone's axes in the world, row 3 its origin, placed so
    // the box's middle (kLightCentre in the bone's space) lands at f.centre.
    const Vec3 t = f.centre - f.x * kLightCentre[0] - f.y * kLightCentre[1] - f.z * kLightCentre[2];
    const Vec3 rows[4] = {f.x, f.y, f.z, t};
    for (int r = 0; r < 4; r++) {
        m[r * 4 + 0] = rows[r].x, m[r * 4 + 1] = rows[r].y, m[r * 4 + 2] = rows[r].z;
        m[r * 4 + 3] = r == 3 ? 1.0f : 0.0f;
    }
    return 1;
}

// The light's place (session 7; docs/GAME_FACTS.md, The flashlight): sh3.c wraps the game's copy of Heather's light
// into the light buffer (0x457AC0) and hands over the beam's position and direction (buffer +0x40, +0x50, from
// 0x712C1D0 / 0x712C1E0: her chest) and its shadow caster's (+0x60, +0x70, about 0.5 m ahead along the beam). The lit
// shaders take the position as c16 and the beam's turn as c80-c82 (0x461840), the shadows the caster's, so moving these
// moves the light, its beam and the shadows together. In first person: on her chest the beam turns to where the eyes
// look (aimed at the point 4 m along the gaze, so it lights what is looked at); in a hand it leaves the flashlight's
// lens there along the controller's pointing. The caster keeps its place relative to the beam.
namespace {
// The beam as last placed and the light's level (session 8, for her own draws' light: body_light in sh3vr_ik.cpp).
struct Beam {
    Vec3 pos, dir;
    int frame = -1;
    float level = 0;
} beam;
}  // namespace

void combat_flashlight_level(float level) { beam.level = std::isfinite(level) ? std::clamp(level, 0.0f, 1.0f) : 0.0f; }

bool combat_beam(Vec3& pos, Vec3& dir, float& level) {
    if (beam.frame < rt_frame - 2 || beam.level <= 0.001f) return false;
    pos = beam.pos, dir = beam.dir, level = beam.level;
    return true;
}

int combat_flashlight_place(float* pos, float* dir, float* pos2, float* dir2) {
    // Where the beam comes from, told in the log as it changes (with the game's place and VR's).
    static int last_mode = -1;
    auto told = [&](int mode, Vec3 p, Vec3 d, Vec3 np, Vec3 nd) {
        if (mode == last_mode) return;
        last_mode = mode;
        static const char* const kModes[] = {"the game's", "her chest, aimed where the eyes look", "the left hand",
                                             "the right hand"};
        rt_log("VR: frame %d: the flashlight's beam from %s (the game's at %.0f %.0f %.0f along %.2f %.2f %.2f; VR's at "
               "%.0f %.0f %.0f along %.2f %.2f %.2f)", rt_frame, kModes[mode], p.x, p.y, p.z, d.x, d.y, d.z, np.x, np.y,
               np.z, nd.x, nd.y, nd.z);
    };
    const Vec3 p0{pos[0], pos[1], pos[2]}, d_raw{dir[0], dir[1], dir[2]};
    if (view_mode != ViewMode::kFirstPerson || !map_ready() || !game.player_valid || !(length(d_raw) > 0.5f) ||
        !std::isfinite(p0.x + p0.y + p0.z)) {
        told(0, p0, d_raw, p0, d_raw);
        return 0;
    }
    const Vec3 d0 = normalized(d_raw);
    Vec3 np, nd;
    int mode;
    LightFrame f;
    if (light_in_hand(f)) {
        np = f.lens, nd = f.z, mode = light_hand == kLeft ? 2 : 3;
    } else if (opt.flashlight == 0) {
        const Vec3 eye = world_point(fi.head.position);
        const Vec3 gaze = normalized(world_dir(rotate(fi.head.orientation, Vec3{0, 0, -1})));
        // On her chest as VR poses it (her lean and crouch carry it; session 12, vr188: at the game's place her own
        // trunk stood ahead of the lamp in the weapon stances and shaded the beam's middle).
        np = p0;
        Vec3 carried;
        if (ik_chest_carry(p0, carried)) {
            static int carry_told = 0;
            const float moved = length(carried - p0) / kUnitsPerMetre;
            if (carry_told < 4 && moved > (carry_told ? 0.15f : 0.0f)) {
                carry_told++;
                rt_log("VR: frame %d: the chest lamp rides her chest as drawn: %.2f m from the game's place", rt_frame,
                       moved);
            }
            np = carried;
        }
        nd = normalized(eye + gaze * (4.0f * kUnitsPerMetre) - np);
        mode = 1;
    } else {
        told(0, p0, d0, p0, d0);
        beam.pos = p0, beam.dir = d0, beam.frame = rt_frame;
        return 0;  // "Where Heather faces": the game's own
    }
    if (!(length(nd) > 0.5f)) return 0;
    told(mode, p0, d0, np, nd);
    const R3 D = arc(d0, nd);
    Vec3 o2 = mul(D, Vec3{pos2[0] - p0.x, pos2[1] - p0.y, pos2[2] - p0.z});
    const Vec3 n2 = mul(D, Vec3{dir2[0], dir2[1], dir2[2]});
    // The shadow caster's place against the beam, told once (session 8: her hand reaching into the beam drew dark,
    // vr116). SH3_CASTER_AHEAD (metres, the PC rig's test switch) puts it that far along the beam instead.
    static bool caster_told = false;
    if (!caster_told) {
        caster_told = true;
        const float along = dot(o2, nd);
        rt_log("VR: the flashlight's shadow caster: %.2f m along the beam, %.2f m off it, turned %.2f %.2f %.2f "
               "(the beam %.2f %.2f %.2f)", along / kUnitsPerMetre, length(o2 - nd * along) / kUnitsPerMetre, n2.x, n2.y,
               n2.z, nd.x, nd.y, nd.z);
    }
    static const char* const ahead_env = std::getenv("SH3_CASTER_AHEAD");
    if (ahead_env) o2 = nd * (static_cast<float>(std::atof(ahead_env)) * kUnitsPerMetre);
    pos[0] = np.x, pos[1] = np.y, pos[2] = np.z;
    dir[0] = nd.x, dir[1] = nd.y, dir[2] = nd.z;
    pos2[0] = np.x + o2.x, pos2[1] = np.y + o2.y, pos2[2] = np.z + o2.z;
    dir2[0] = n2.x, dir2[1] = n2.y, dir2[2] = n2.z;
    beam.pos = np, beam.dir = nd, beam.frame = rt_frame;
    return 1;
}
int combat_light_hand() { return light_hand; }
bool combat_light_held() {
    LightFrame f;
    return light_in_hand(f);
}

int combat_melee_volume(int slot, Sh3VrHit* hit) {
    if (!learned_loaded) load_learned();
    if (slot >= 0 && slot < 20 && (learned[slot].id != hit->battle_id || learned[slot].kind != hit->kind)) {
        learned[slot] = {hit->kind, hit->battle_id};
        save_learned();
        rt_log("VR: %s's melee attack id %d (kind %d) learned", weapon_name(slot), hit->battle_id, hit->kind);
    }
    if (!pending.armed || pending.slot != slot || now > pending.until || view_mode != ViewMode::kFirstPerson) return 0;
    // Owner 65: the swing that pressed this attack has already hit at contact: the game's own volumes would hit again.
    if (pending.landed) return 2;
    const float* src[4] = {pending.prev_grip, pending.prev_tip, pending.cur_grip, pending.cur_tip};
    float* dst[4] = {hit->prev_grip, hit->prev_tip, hit->cur_grip, hit->cur_tip};
    for (int i = 0; i < 4; i++) dst[i][0] = src[i][0], dst[i][1] = src[i][1], dst[i][2] = src[i][2], dst[i][3] = 1.0f;
    hit->radius = pending.radius;
    extend_hit(*hit);
    // From now on the volumes follow the weapon frame by frame (update_swings), until the attack is over.
    pending.taken = true;
    return 1;
}

int combat_extra_hit(Sh3VrHit* out) {
    if (n_extra <= 0) return 0;
    *out = extra[0];
    for (int i = 1; i < n_extra; i++) extra[i - 1] = extra[i];
    n_extra--;
    return 1;
}

// testing (0.1.7, the PC rig, sh3.c's SH3_HOLD_HIT): one sweep of the knife's attack (as learned from the game; else the
// nearest known) sent to the game's battle step the way a swing's contact sweep is (queue_extra), so the game takes it
// as a hit of Heather's through its own test, damage and hit records.
int combat_test_sweep(const float* pg, const float* pt, const float* cg, const float* ct, float radius) {
    if (!learned_loaded) load_learned();
    const int ls = learned[4].id >= 0 ? 4 : borrow(false);
    const bool sent = queue_extra(ls, Vec3{pg[0], pg[1], pg[2]}, Vec3{pt[0], pt[1], pt[2]}, Vec3{cg[0], cg[1], cg[2]},
                                  Vec3{ct[0], ct[1], ct[2]}, radius);
    rt_log("hold test: frame %d: a sweep of attack %d (kind %d, learned slot %d) %s", rt_frame,
           ls >= 0 ? learned[ls].id : -1, ls >= 0 ? learned[ls].kind : -1, ls, sent ? "sent to the battle step" : "not sent");
    return sent ? 1 : 0;
}

// 0.1.7 (a player on 0.1.6: "The enemies seem to take an absurd amount of knifing to kill"): the game's own damage is
// light for a swing that took a whole arm (its table 0x6CE170, 24 bytes a kind: the knife's slashes 30, its strong 40;
// the hall's dog has about 712 health, so 25 stabs, vr242; in the game a button mashed them). Physical melee and punches
// deal "Melee damage" of it (200%), and a swing faster than its kind asks up to half as much again (at twice the speed).
// The characters a swing hit, with that swing's own factor, until the game takes the damage (sh3vr_hit_given).
namespace {
struct MeleeHit {
    uint32_t character = 0;
    double at = -10;
    float speed_factor = 1.0f;
};
MeleeHit melee_hits[4];
float swing_speed_factor(int what, float speed) {
    const float ask = thresholds(what, false).speed;
    if (!(ask > 0.0f) || !std::isfinite(speed)) return 1.0f;
    return 1.0f + 0.5f * std::clamp(speed / ask - 1.0f, 0.0f, 1.0f);
}
// Owner message 128 ("make sure the melee damage option is on by default and adjusted to make combat feel better in
// VR"): in VR a knife's slash or a punch takes a whole arm, as a pipe's swing does, and the game's knife deals a third
// of the pipe's (its table: 40 against 130), so the light weapons hit half as hard again on top: at the default 200%
// the hall's dog takes about 6 slashes of the knife (4 hard ones), 3 swings of the pipe (2 hard ones), 12 punches.
float melee_class_factor(int what) { return what == kLight || what == kUnknown ? 1.5f : 1.0f; }
void note_melee_hit(uint32_t character, float factor) {
    MeleeHit* slot = &melee_hits[0];
    for (MeleeHit& m : melee_hits) {
        if (m.character == character) {
            slot = &m;
            break;
        }
        if (m.at < slot->at) slot = &m;
    }
    *slot = {character, now, factor};
}
}  // namespace

// Owner 65: one of Heather's hits as the game recorded it (sh3.c after the battle step). A sweep's own way tells it
// was that sweep's: that swing has hit (no more sweeps; a melee weapon's game attack pressed now if the swing had not
// yet, for her motion and its sound, its own volumes dropped), a knock in that hand, a fist's thud. Else it was the
// game's own attack's volume (the swing's path): that swing's hits are done too.
void combat_melee_landed(const float way[3], const float point[3], uint32_t character, int battle_id) {
    if (!std::isfinite(way[0]) || !std::isfinite(way[1]) || !std::isfinite(way[2])) return;
    int found = -1;
    for (int i = 0; i < 16 && found < 0; i++) {
        const Sweep& s = sweeps_sent[i];
        if (s.hand < 0 || now - s.at > 0.5) continue;
        const float tol = 1e-3f * (std::fabs(s.way[0]) + std::fabs(s.way[1]) + std::fabs(s.way[2])) + 0.05f;
        if (std::fabs(s.way[0] - way[0]) <= tol && std::fabs(s.way[1] - way[1]) <= tol &&
            std::fabs(s.way[2] - way[2]) <= tol)
            found = i;
    }
    // 0.1.18: a heavy weapon's kind 3 sweep, should its way not match (its sub-stepped test), by its attack id sent
    // this frame or the one before (never while the game's own attack is under way: its volumes share the id)
    if (found < 0 && !pending.armed) {
        double best = -1;
        for (int i = 0; i < 16; i++) {
            const Sweep& s = sweeps_sent[i];
            if (s.hand >= 0 && s.kind == 3 && s.battle_id == battle_id && now - s.at <= 0.05 && s.at > best)
                best = s.at, found = i;
        }
        if (found >= 0) {
            static int told = 0;
            if (told++ < 10)
                rt_log("VR: frame %d: a hit of attack %d told as a kind 3 sweep by its id (its way %.1f %.1f %.1f)",
                       rt_frame, battle_id, way[0], way[1], way[2]);
        }
    }
    const Vec3 at{point[0], point[1], point[2]};
    const float wl = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
    const float wn = wl > 1e-4f ? 1.0f / wl : 0.0f;
    if (found < 0) {
        if (pending.armed) {  // 0.1.7: the swing's own game attack ("Melee damage")
            const WeaponInfo* pw = info_of(pending.slot);
            note_melee_hit(character, pw ? melee_class_factor(pw->kind) : 1.0f);
        }
        if (pending.armed && !pending.landed) {
            pending.landed = true;
            const int mh = main_hand();
            swings[mh].landed = true, swings[mh].landed_at = now;
            buzz(mh, 0.8f, 0.08f);
            rt_log("VR: frame %d: %s's own attack hit %08X (attack %d) at %.0f %.0f %.0f, its way %.2f %.2f %.2f: the "
                   "swing's hits done", rt_frame, weapon_name(pending.slot), character, battle_id, at.x, at.y, at.z,
                   way[0] * wn, way[1] * wn, way[2] * wn);
        }
        return;
    }
    const Sweep& s = sweeps_sent[found];
    Swing& sw = swings[s.hand];
    const bool again = sw.landed && sw.landed_at == now;  // a second character in the same sweep
    rt_log("VR: frame %d: the %s %s hit %08X at contact (attack %d, sweep %d of the swing, the hand at %.1f m/s): at "
           "%.0f %.0f %.0f, its way %.2f %.2f %.2f (the tip's motion, %.0f units)%s",
           rt_frame, s.hand == kLeft ? "left" : "right", s.what == kUnknown ? "fist" : weapon_name(s.slot), character,
           battle_id, sw.sweeps, s.speed, at.x, at.y, at.z, way[0] * wn, way[1] * wn, way[2] * wn, wl,
           again ? " (another in the same sweep)" : "");
    note_melee_hit(character, swing_speed_factor(s.what, s.speed) * melee_class_factor(s.what));  // 0.1.7: "Melee damage"
    if (s.what == kUnknown)
        for (FistHit& f : fist_hits)
            if (f.character == character || now - f.at > 1.0) {
                f = {character, now};
                break;
            }
    if (again) return;
    sw.landed = true;
    sw.landed_at = now;
    // The knock of the impact: a heavy weapon hardest.
    const float strength = s.what == kHeavy ? 1.0f : s.what == kGun ? 0.85f : s.what == kUnknown ? 0.75f : 0.7f;
    buzz(s.hand, strength, s.what == kHeavy ? 0.10f : 0.07f, 90.0f);
    if (s.hand != main_hand() || s.what == kUnknown) {
        // a fist: the game's hit sound is the borrowed knife's; the knuckles' thud with it
        hand_sound(kSoundHandSurface, at, static_cast<int>(s.speed * 100.0f));
    } else if (s.what == kGun)
        hand_sound(kSoundWeaponWall, at, s.slot);
    // A melee weapon's swing that hit before it was fast enough to press the game's attack presses it now (her
    // swing's sound and stamina as the game's own), its volumes dropped (the hit is done).
    // 0.1.7 (owner 140, the PC VR mod's maker: knife stabs spammed broke the game's animations; their mod's fix: a
    // cooldown a weapon, and no new swing while a heavy one's sequence or its hit is pending): this press keeps the same
    // limits as a swing that counted (update_swings), so contact hits never press the game's attack faster than it.
    const float landed_cooldown = s.slot == 7 ? 0.56f : thresholds(s.what).cooldown;
    const bool landed_busy = s.what == kHeavy && (now < still_until || pending.armed);
    // 0.1.18 (issue 4): a heavy weapon's contact hit presses nothing more (Heavy weapon swing animation off)
    const bool contact_only = s.what == kHeavy && !opt.heavy_swing_animation;
    if ((s.what == kLight || s.what == kHeavy) && !contact_only && !sw.fired && s.hand == main_hand() &&
        s.slot == game.weapon && !landed_busy && now - sw.last >= landed_cooldown) {
        sw.fired = true;
        sw.armed = false;
        sw.last = now;
        Vec3 g, tip;
        float radius;
        segment(s.hand, s.slot, g, tip, radius);
        fire_game_attack(sw, s.slot, s.what, g, tip, radius);
    } else if (pending.armed && pending.slot == s.slot && s.hand == main_hand())
        pending.landed = true;
}

// A character other than Heather took damage from her this frame (0x4B6A20 for it): logged with the hit's way and
// reaction (owner 65: the reaction the game gives goes the way the weapon went); a fist's hit keeps half (LIST 27:
// bare hands at half the weakest melee weapon's damage, the knife's attack borrowed).
float combat_hit_given(uint32_t character, const float way[3], const float point[3], float damage, int reaction) {
    float keep = 1.0f;
    bool fist = false;
    for (FistHit& f : fist_hits)
        if (f.character == character && now - f.at <= 1.0) {
            keep = 0.5f;
            fist = true;
            f = {};
            break;
        }
    // 0.1.7: a swing's or a punch's hit (never a shot): "Melee damage" of the game's, a harder swing more
    float melee = 0.0f;
    for (MeleeHit& m : melee_hits)
        if (m.character == character && now - m.at <= 1.0) {
            melee = m.speed_factor;
            m = {};
            break;
        }
    if (melee > 0.0f) keep *= std::clamp(opt.melee_damage_pct, 50.0f, 400.0f) * 0.01f * melee;
    char why[96] = "";
    if (melee > 0.0f)
        std::snprintf(why, sizeof why, " (%s: %.0f%% of the game's, the swing's speed and kind x%.2f)",
                      fist ? "a fist's, half of a knife's" : "melee", keep * 100.0f, melee);
    rt_log("VR: frame %d: %08X took %.1f damage from her%s (reaction %d) at %.0f %.0f %.0f, the way %.2f %.2f %.2f",
           rt_frame, character, damage * keep, melee > 0.0f ? why : fist ? " (a fist's: half)" : "", reaction, point[0],
           point[1], point[2], way[0], way[1], way[2]);
    return keep;
}

// LIST 50 (the owner: "physical blocking, on by default, responsive (the guard from raising the weapon or arms as a
// guard)"). SH3 has no guard of its own: a monster's hit on Heather is gathered by 0x4B6A20 into her pending damage
// (+0x15C), then taken from her health by 0x4EC800 (sh3.c wraps 0x4B6A20 and asks here). A hit is guarded when her
// weapon, or else a forearm, is up between her chest and where the hit came from: its middle 8 to 85 cm out from her
// chest, within 45 degrees of the line to the attacker seen from above (or, without one, to the hit's own point, or
// ahead of her), from her waist to over her head.
// What it keeps of the damage: a quarter behind a melee weapon (a knife a third), half behind a gun, 60% on a bare arm.
// A buzz in the guarding hand and the weapon's knock (or the hand's pat) where it took the hit.
float combat_block(const float at[3], const float way[3], const float from[3], int has_from, float damage, int kind) {
    if (!opt.blocking || view_mode != ViewMode::kFirstPerson || !map_ready() || !game.player_valid ||
        !(damage > 0.0f))
        return 1.0f;
    const Vec3 eye = world_point(fi.head.position);
    const Vec3 chest = eye + Vec3{0.0f, 0.30f * kUnitsPerMetre, 0.0f};  // the game's up is -y
    const Vec3 hit{at[0], at[1], at[2]};
    Vec3 toward;  // from her chest toward the attack
    const char* by;
    if (has_from) {
        Vec3 a{from[0], from[1], from[2]};
        a.y = chest.y;  // at her chest's height: monsters strike high and low
        toward = a - chest, by = "the attacker";
    } else {
        toward = hit - chest, by = "the hit's point";
    }
    toward.y = 0.0f;
    if (length(toward) < 0.15f * kUnitsPerMetre) {
        const Vec3 f{std::sin(game.yaw), 0.0f, std::cos(game.yaw)};  // her facing (sh3vr.h)
        toward = Vec3{f.x, 0.0f, f.z}, by = "ahead of her";
    }
    toward = normalized(toward);
    char seen[320] = "";  // each candidate's distance and angle, for the log
    int seen_n = 0;
    // Ahead of her along the attack's line, taken flat (vr147: a forearm raised before her face sat 45 degrees above
    // her chest and was missed, though monsters strike high): 8 to 85 cm out, within 45 degrees of the line seen from
    // above, and from 45 cm below her chest to 55 cm above it (her waist to over her head).
    auto guards = [&](Vec3 a, Vec3 b, float& out_cos, Vec3& mid) {
        mid = (a + b) * 0.5f;
        const Vec3 d = mid - chest;
        const Vec3 flat{d.x, 0.0f, d.z};
        const float l = length(flat), up = -d.y / kUnitsPerMetre;  // the game's up is -y
        out_cos = l > 1.0f ? dot(flat * (1.0f / l), toward) : -1.0f;
        if (seen_n < (int)sizeof seen - 48)
            seen_n += std::snprintf(seen + seen_n, sizeof seen - seen_n, "%s%.0f cm out, %.0f deg, %.0f cm up",
                                    seen_n ? "; " : "", l / kUnitsPerMetre * 100.0f,
                                    std::acos(std::clamp(out_cos, -1.0f, 1.0f)) * 180.0f / kPi, up * 100.0f);
        return l >= 0.08f * kUnitsPerMetre && l <= 0.85f * kUnitsPerMetre && out_cos >= 0.707f && up >= -0.45f &&
               up <= 0.55f;
    };
    float keep = 1.0f, c = 0.0f;
    int h_by = -1;
    Vec3 mid{};
    const char* what = nullptr;
    const WeaponInfo* w = info_of(game.weapon);
    const int mh = main_hand();
    if (w && in_hand && hands[mh].valid) {
        Vec3 g, tip;
        float r;
        segment(mh, game.weapon, g, tip, r);
        if (guards(g, tip, c, mid)) {
            keep = w->kind == kGun || w->kind == kStun ? 0.5f : game.weapon == 4 ? 0.33f : 0.25f;
            h_by = mh, what = weapon_name(game.weapon);
        }
    }
    for (int h = 0; h < 2 && h_by < 0; h++) {
        Vec3 e, wr;
        if (hands[h].valid && ik_forearm(h, e, wr) && guards(e, wr, c, mid)) {
            keep = 0.6f;
            h_by = h, what = h == kLeft ? "her left forearm" : "her right forearm";
        }
    }
    const Vec3 wv{way[0], way[1], way[2]};
    // Logged: every hit on her for the first 40, then at most one a second with how many went unwritten since
    // (session 16: a monster's touch is a hit every frame, the hall's dog's 0.2 a frame; vr230 and vr234 wrote over
    // 4,000 of these lines in five minutes, each a flushed write on the game's thread on the Quest).
    static int hits_logged = 0, hits_quiet = 0, quiet_guarded = 0;
    static float quiet_damage = 0.0f, quiet_kept = 0.0f;
    static double hit_logged_at = -10.0;
    const bool log_hit = hits_logged < 40 || now - hit_logged_at >= 1.0;
    if (log_hit) {
        char since[160] = "";
        if (hits_quiet)
            std::snprintf(since, sizeof since, " [since the last written: %d more hits, %d guarded, %.1f damage of which "
                          "%.1f kept]", hits_quiet, quiet_guarded, quiet_damage, quiet_kept);
        rt_log("VR: frame %d: a hit on her (kind %d, %.1f damage, its point %.0f cm from her chest, its way %.2f %.2f "
               "%.2f; from %s): %s (the weapon's or forearms' middles from her chest, off the attack's line: %s)%s",
               rt_frame, kind, damage, length(hit - chest) / kUnitsPerMetre * 100.0f, wv.x, wv.y, wv.z, by,
               what ? "guarded" : "not guarded", seen_n ? seen : "none to try", since);
        hits_logged++;
        hit_logged_at = now;
        hits_quiet = quiet_guarded = 0;
        quiet_damage = quiet_kept = 0.0f;
    } else {
        hits_quiet++;
        quiet_guarded += what ? 1 : 0;
        quiet_damage += damage;
        quiet_kept += what ? damage * keep : damage;
    }
    if (!what) return 1.0f;
    if (log_hit)
        rt_log("VR: frame %d: guarded by %s (%.0f degrees off the attack's line): %.1f of %.1f damage kept", rt_frame,
               what, std::acos(std::clamp(c, -1.0f, 1.0f)) * 180.0f / kPi, damage * keep, damage);
    buzz(h_by, 0.9f, 0.12f, 120.0f);
    hand_sound(w && h_by == mh && in_hand ? kSoundWeaponWall : kSoundHandSurface, mid, 400);
    return keep;
}

void combat_actions(Sh3VrActions* out) {
    if (pending_equip >= 0) {
        out->equip_slot = pending_equip;
        pending_equip = -1;
    }
    if (pending_put_away) {
        out->put_away = 1;
        pending_put_away = false;
    }
}

void combat_shot() {
    const WeaponInfo* w = info_of(game.weapon);
    if (!w || (w->kind != kGun && w->kind != kStun)) return;
    const int mh = main_hand(), oh = off_hand();
    buzz(mh, w->kind == kStun ? 0.5f : 0.8f, w->kind == kStun ? 0.15f : 0.07f, w->kind == kStun ? 90.0f : 160.0f);
    if (hands[oh].on_foregrip) buzz(oh, 0.5f, 0.06f);
    Vec3 f, d;  // the shot's line (the kick not yet in the gun's turn either way: gun_ray takes aim_turn)
    shot_line_known = map_ready() && gun_ray(f, d);
    if (shot_line_known) shot_from_w = world_point(f), shot_dir_w = normalized(world_dir(d));
    kick = w->kick * (hands[oh].on_foregrip ? 0.5f : 1.0f);
    flash_until = now + 0.2f;
    effects_until = now + 0.8f;
    shots_fired++;
}

bool combat_effect_rel(const float point[3], int tex_w, float r[3][3], float t[3], float info[7]) {
    Aff map;
    Vec3 from, dir;
    (void)tex_w;
    // (The beam saber: session 14 moved its screen-space effects here rigidly; its beam is a 3D mesh, moved in the
    // eyes by sh3vr_beam_mesh: vr208. Its other screen-space effects (sparks, the lights' halos) stay where drawn.)
    if (!in_hand || view_mode != ViewMode::kFirstPerson || now > effects_until || rt_frame - game_gun_frame > 1 ||
        !live_weapon_map(map) || !gun_ray(from, dir))
        return false;
    // the game's gun at the update these effects are of (its held bone in that update's matrix)
    const Vec3 g = held_in_weapon_known && rt_frame - w_game_frame <= 1 ? mul(w_game, held_in_weapon).t : game_gun;
    const Vec3 p{point[0], point[1], point[2]};
    const Vec3 muzzle = world_point(from);
    const float d = std::min(length(p - g), length(p - muzzle));
    if (!(d < 0.5f * kUnitsPerMetre)) return false;  // not the gun's own: within half a metre of the gun, either one
    // Session 22 (vr275): read back through the game's own camera (sh3vr_effect_map), the gun's effects are already at
    // the gun in the hand: the game places them from the weapon's place (0x4954E0), which VR moves there (sh3.c), and
    // its shot from the muzzle (0x4B3D50). The flash's quads lay along the hand's barrel from its muzzle (-15650 -615
    // 19889, the shot's origin to the unit), the ejected case from the slide. Moved again with the gun's map (build
    // 221) they landed 33 cm off, beside the slide; vr75's "on her grip" was the head's camera read for the game's.
    // So they stay at their place in the world, only turned to face the head, and are drawn whole wherever the game's
    // camera has them (no fade at its picture's edge, no lamp rule).
    // Owner 109 ("double check pistol ... be sure muzzle flash is actually at where it should be"): the flash's quads
    // stay where the shot left them, on the shot's line from the muzzle without the recoil's kick (gun_ray), while the
    // gun is drawn turned up by the kick about the fist (wf.turn = kick * aim_turn: 7 degrees on the handgun, its muzzle
    // 2.6 cm higher). So the quads on that line are turned with the gun, the kick's turn about the fist carried into the
    // game's world, and sit at the drawn muzzle. The effects the game places from the drawn gun afterwards (0x4954E0,
    // the kick already in it: vr276 frame 7373) are off that line and kept as they are.
    R3 k;
    k.m[0][0] = k.m[1][1] = k.m[2][2] = 1.0f;
    Vec3 kt{0, 0, 0};
    if (kick > 0.05f && wf.placed && shot_line_known) {
        const Vec3 rel = p - shot_from_w;
        const float along = dot(rel, shot_dir_w);
        const float off = length(rel - shot_dir_w * along);
        if (off < 0.012f * kUnitsPerMetre && along > -0.1f * kUnitsPerMetre && along < 0.5f * kUnitsPerMetre) {
            const Quat kq = wf.turn * conjugate(wf.aim_turn);
            const Vec3 e[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
            for (int j = 0; j < 3; j++) {
                const Vec3 c = world_dir(rotate(kq, tracking_dir(e[j])));
                k.m[0][j] = c.x, k.m[1][j] = c.y, k.m[2][j] = c.z;
            }
            const Vec3 b = world_point(wf.base);
            kt = b - mul(k, b);
        }
    }
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r[i][j] = k.m[i][j];
    t[0] = kt.x, t[1] = kt.y, t[2] = kt.z;
    const Vec3 q = mul(k, p) + kt;
    info[0] = d;
    info[1] = g.x, info[2] = g.y, info[3] = g.z;
    info[4] = q.x, info[5] = q.y, info[6] = q.z;
    return true;
}

bool combat_beam_map(float r[3][3], float t[3]) {
    Aff map;
    if (game.weapon != 9 || !in_hand || view_mode != ViewMode::kFirstPerson || rt_frame - w_game_frame > 1 ||
        !live_weapon_map(map))
        return false;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r[i][j] = map.r.m[i][j];
    t[0] = map.t.x, t[1] = map.t.y, t[2] = map.t.z;
    return true;
}

bool combat_beam_line(float game_a[3], float game_b[3], float vr_a[3], float vr_b[3]) {
    Aff map;
    if (game.weapon != 9 || !in_hand || view_mode != ViewMode::kFirstPerson || !wf.placed || !wf.hold ||
        !held_in_weapon_known || rt_frame - w_game_frame > 1 || !live_weapon_map(map))
        return false;
    // the hold's points are in the held bone's own space (combat_weapon_draw's H), the bone as the game drew it the
    // weapon matrix times its place in it (vr208: through the weapon matrix alone the VR palm came out behind the eyes)
    const Aff hb = mul(w_game, held_in_weapon);
    const Vec3 a = mul(hb.r, wf.palm) + hb.t, b = mul(hb.r, wf.hold->tip) + hb.t;
    const Vec3 qa = mul(map.r, a) + map.t, qb = mul(map.r, b) + map.t;
    if (!(length(b - a) > 0.02f * kUnitsPerMetre) || !(length(qb - qa) > 0.02f * kUnitsPerMetre)) return false;
    game_a[0] = a.x, game_a[1] = a.y, game_a[2] = a.z;
    game_b[0] = b.x, game_b[1] = b.y, game_b[2] = b.z;
    vr_a[0] = qa.x, vr_a[1] = qa.y, vr_a[2] = qa.z;
    vr_b[0] = qb.x, vr_b[1] = qb.y, vr_b[2] = qb.z;
    return true;
}

void combat_crash_info(FILE* f) {
    std::fprintf(f, "VR weapon: game %d (%s), slot %d, owned %08x, in hand %d, awaiting %d, holsters:", game.weapon,
                 weapon_name(game.weapon), game.weapon_slot, game.weapons_owned, in_hand, awaiting_draw);
    for (int k = 0; k < kHolsterCount; k++) std::fprintf(f, " %s=%d", holster_name(k), holsters[k].content);
    std::fprintf(f, "\nVR melee: pending %d (slot %d), aim until %.2f, attack %.2f-%.2f, still until %.2f, now %.2f, "
                    "extra hits %d, punches %d\n", pending.armed, pending.slot, aim_pulse_until, attack_from,
                 attack_until, still_until, now, n_extra, punches_thrown);
    std::fprintf(f, "VR weapon frame: placed %d (profile %d), palm %.3f %.3f %.3f, turn %.3f %.3f %.3f %.3f, scale %.5f "
                    "m a unit, mirrored %d; held back from a wall %.3f m (touching %d), its line %s; hands' roles %d %d\n",
                 wf.placed, wf.profile, wf.base.x, wf.base.y, wf.base.z, wf.turn.x, wf.turn.y, wf.turn.z, wf.turn.w,
                 wf.scale, wf.mirror, wall_back, wall_touching, reach_valid ? "probed" : "none", hand_role[0],
                 hand_role[1]);
    std::fprintf(f, "VR native grips (the game's own gripping hands): shown now left %d right %d; read:", native_shown[0],
                 native_shown[1]);
    for (int p = 0; p < kProfiles; p++)
        for (int h = 0; h < 2; h++)
            if (native_group_of(p, h) >= 0)
                std::fprintf(f, " %s %s %s (still %d),", kWeapons[p].name, h == kRight ? "right" : "left",
                             native[p][h].have ? "yes" : "no", native[p][h].still);
    std::fprintf(f, " grip point %.1f %.1f %.1f\n", wf.palm.x, wf.palm.y, wf.palm.z);
}


// ---------------------------------------------------------------- shake to break free (owner message 38)
// The owner: "not sure how it works when enemies grab you, but see about adding an option to shake hands or something to
// break out of holds. on by default". The game's own way (the guides: "mash the shoulder and directional buttons"):
// while she is knocked down or held, its struggle step 0x4D44E0 (wrapped in sh3.c) counts the buttons and directions
// newly pressed each frame and takes one frame's time ([0x712C108]) off the time left to get free (0x712C608) for each,
// a fifth of one by itself; she is free at 0. "Shake to break free" counts each sharp turn of a controller's motion (a
// hand moved fast one way, then back) as one more press: shaking both hands, pulling free, works as mashing does, and
// the buttons still count. A buzz and a sound for each shake counted, a buzz in both hands as a hold starts and as she
// gets free. Shakes outside a hold count for nothing. Since a press is worth one frame's time to the game, at the
// headset's 120 Hz it would be worth half what it is at the PC game's steady 60 (vr153: [0x712C108] 1/72 on the rig);
// in VR sh3.c makes each press, shaken or a button, worth 1/60 s.
namespace {
constexpr float kShakeFast = 0.75f;    // m/s: a stroke this fast arms a turn
constexpr float kShakeBack = 0.30f;    // m/s the other way: the turn, one shake
constexpr float kShakeGap = 0.06f;     // s: at most one shake a hand this often
constexpr double kStruggleKeep = 0.5;  // s: the game's struggle step seen this recently = she struggles now
constexpr int kStruggleMostAStep = 4;  // presses given to one of the game's steps (the rest wait for the next)
struct ShakeHand {
    Vec3 dir;
    float peak = 0;
    double last = -10;
};
ShakeHand shake_hand[2];
double struggle_clock = 0, struggle_seen = -10, struggle_began = 0, struggle_told = -10;
int struggle_pending = 0, struggle_shakes = 0, struggle_given = 0, struggle_buttons = 0, struggle_holds = 0,
    struggle_freed = 0;
bool struggling = false;
float struggle_left = 0, struggle_left_first = 0;
}  // namespace

void struggle_frame() {
    struggle_clock += frame_dt();
    const bool now = struggling && struggle_clock - struggle_seen < kStruggleKeep;
    if (struggling && !now) {  // the hold ended without the step saying she got free (a cutscene, her death...)
        rt_log("VR: frame %d: the hold ended after %.1f s (%d shakes counted, %d given as presses, %d buttons)", rt_frame,
               struggle_clock - struggle_began, struggle_shakes, struggle_given, struggle_buttons);
        struggling = false;
        tip_moment_over(kTipHeld);
    }
    for (int h = 0; h < 2; h++) {
        ShakeHand& s = shake_hand[h];
        const HandState& hs = hands[h];
        if (!hs.valid || !std::isfinite(hs.speed)) {
            s.peak = 0;
            continue;
        }
        const Vec3 v = hs.vel;
        const float sp = hs.speed;
        if (s.peak >= kShakeFast && dot(v, s.dir) < -kShakeBack && struggle_clock - s.last >= kShakeGap) {
            s.last = struggle_clock;
            if (now && opt.shake_free) {
                struggle_pending++;
                struggle_shakes++;
                buzz(h, 0.45f, 0.04f);
                hand_sound(kSoundStruggle, world_point(hs.grip.position), (int)(s.peak * 100.0f));
            }
            s.dir = v * (1.0f / std::max(sp, 1e-4f));
            s.peak = sp;
            continue;
        }
        if (sp > s.peak) {
            if (sp > 0.05f) s.dir = v * (1.0f / sp);
            s.peak = sp;
        }
        s.peak *= std::exp(-frame_dt() * 2.0f);  // a stroke long past forgotten
    }
    if (!now) struggle_pending = 0;
}

int struggle_presses(float left) {
    struggle_seen = struggle_clock;
    if (!struggling) {
        struggling = true;
        struggle_holds++;
        struggle_began = struggle_clock, struggle_told = struggle_clock;
        struggle_shakes = 0, struggle_given = 0, struggle_buttons = 0, struggle_pending = 0;
        struggle_left_first = left;
        if (opt.shake_free) {
            buzz(kLeft, 0.6f, 0.15f);
            buzz(kRight, 0.6f, 0.15f);
        }
        rt_log("VR: frame %d: she is knocked down or held: the game's time to get free %.2f; %s", rt_frame, left,
               opt.shake_free ? "shake the controllers (or press the buttons) to get free sooner"
                              : "\"Shake to break free\" is off: the buttons only");
        tip_event(kTipHeld);  // 0.1.7 (owner message 143): how to get free, the first holds
    }
    struggle_left = left;
    const int n = opt.shake_free ? std::min(struggle_pending, kStruggleMostAStep) : 0;
    struggle_pending -= n;
    struggle_given += n;
    if (struggle_clock - struggle_told >= 1.0) {
        struggle_told = struggle_clock;
        rt_log("VR: frame %d: held %.1f s: the time to get free %.2f of %.2f; %d shakes counted, %d given as presses, %d "
               "buttons",
               rt_frame, struggle_clock - struggle_began, left, struggle_left_first, struggle_shakes, struggle_given,
               struggle_buttons);
    }
    return n;
}

void struggle_done(int freed, int buttons) {
    if (struggling && buttons > 0) struggle_buttons += buttons;
    if (!freed || !struggling) return;
    struggling = false;
    struggle_freed++;
    tip_moment_over(kTipHeld);  // 0.1.7: the break-free hint ends with the hold
    if (opt.shake_free) {
        buzz(kLeft, 0.8f, 0.2f);
        buzz(kRight, 0.8f, 0.2f);
    }
    rt_log("VR: frame %d: she got free after %.1f s (%d shakes counted, %d given as presses, %d buttons; the time to get "
           "free was %.2f)",
           rt_frame, struggle_clock - struggle_began, struggle_shakes, struggle_given, struggle_buttons, struggle_left_first);
}

void struggle_crash_info(FILE* f) {
    std::fprintf(f, "VR shake to break free: %s; %s; holds %d, got free %d; this hold: %d shakes, %d given, %d buttons, the "
                    "time to get free %.2f of %.2f\n",
                 opt.shake_free ? "on" : "off", struggling ? "held now" : "not held", struggle_holds, struggle_freed,
                 struggle_shakes, struggle_given, struggle_buttons, struggle_left, struggle_left_first);
}

StruggleBar struggle_bar() {
    StruggleBar b;
    b.held = struggling;
    b.start = struggle_left_first;
    b.left = struggle_left;
    b.presses = struggle_given + struggle_buttons;
    b.freed = struggle_freed;
    b.holds = struggle_holds;
    return b;
}

}  // namespace sh3q

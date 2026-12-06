// SPDX-License-Identifier: GPL-3.0-or-later
// SH3 Quest VR: what the VR layer's parts share (all on the game's thread, its GL context current; no locks).
//
//   sh3vr.cpp         options, the headset's frame, the view and the eyes, the panel, the pad, movement, the C API
//   sh3vr_menu.cpp    the in-game VR menu (every option as a row), drawn with the launcher's font onto the panel
//   sh3vr_body.cpp    the hands against the world (fingers from the controls, stopped by the depth probes; a hand
//                     through a wall), the head-in-wall fade, the comfort vignette, the guide dot
//   sh3vr_ik.cpp      Heather's whole body in first person (lean, crouch, head, legs, her own arms, hands and fingers),
//                     her draws' fades and cuts, the ghost hands' pose
//   sh3vr_combat.cpp  weapons in the hand, holsters, physical melee, punches, guns as clubs, two-hand grips, the
//                     flashlight, grabbing, haptic events
//   sh3vr_reload.cpp  manual reload: magazines, shells and the battery by hand, the slide and the pump, the hints
//
// Spaces: tracking (OpenXR: Y up, -Z forward, metres) and the game's world (Y down, Z forward, 490 units a metre).
// world_point() and the others below carry tracking into the world as the eyes see it this frame (first person: at
// Heather; third person and cutscenes: at the game's camera).

#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "sh3vr.h"
#include "hand.h"  // dot, Mat3; before pointer.h, whose beam_pose uses dot
#include "pointer.h"
#include "rig.h"
#include "xr.h"

extern "C" {
#include "../d3d8/gl.h"
void rt_log(const char* fmt, ...);
extern char rt_game_dir[512];
extern int rt_frame;  // frames presented so far (rt.h)
}

namespace sh3q {
using namespace quest;

// The world's scale: Heather's own (measured on the PC rig, 2026-11-24, her 73 bones in play: eyes about 760 units over
// her feet, shoulder joints 154 apart, hips 436 up, knees 266 up: 450-550 units a metre, 490 putting the eye height
// below (1.65 m x 0.936) on her eyes). The PC VR mod's 360 made her 1.4 times the player and the world as big again.
constexpr float kUnitsPerMetre = 490.0f;
constexpr float kHeatherHeight = 1.65f;   // metres (the PC VR mod's player height)
constexpr float kEyeRatio = 0.936f;       // eye height / body height

// ---------------------------------------------------------------- options (sh3vr.ini; the launcher writes the same keys)

struct Options {
    bool vr = true;
    // Performance (the launcher's "Recommended performance options" are these defaults: LIST 7)
    float refresh_hz = 120.0f;  // owner 98, and 121 for 0.1.6 ("BEST defaults for BEST performance"): 120 Hz (the head's
                                // turns redrawn at 120 Hz, a late frame held 8.3 ms more, not 13.9 as at 72)
    float resolution = 1.0f;  // every headset from 0.1.5 (owner 97; 0.1.0-0.1.4 started a Quest 3 or 3S at 1.5)
    bool dynamic_resolution = true;  // LIST 51: the game's 3D pictures drawn smaller while the headset falls behind
    int foveation = 2;
    bool boost = true;
    int sharpen = 0;             // 0.1.3: Off (owner 84: "no screen filters or ANYTHING like that shit on by default"; the
                                 // headset's sharpening was on, Normal, from session 7's "all vr options should be on by default")
    bool space_warp = false;     // 0.1.5 off (owner: "keep appsw off by default going forward"). Smoother frames (AppSW): 0.1.3 off and out of the menus (SH3 drew no motion: the
                                 // owner's 0.1.2 log, "smoother frames on 0% of them"); 0.1.4 back in both menus, the
                                 // motion drawn (sh3vr.cpp motion_frame) and on to start (vr261: motion on every frame of
                                 // play, right for standing, walking, turning and the head alone). The launcher's
                                 // Options.SPACE_WARP_ON the same; a file from before 0.1.4 gets it on once (load_options).
    bool show_performance = false;
    // View
    bool first_person = true;
    int cutscenes = 0;  // 0 dynamic (her eyes while the scene shows her, else the game's camera: LIST 48; the default), 1 first
                        // person, 2 cinema screen, 3 at the camera (0.1.3, owner 87: the row says "Dynamic"; 0.1.2's
                        // own switch "Dynamic cutscenes" off with "In the scene at the camera" is 3: load_options)
    // 0.1.12 (owner 221: "add an option for 2d cutscenes as a toggle"): every scene on the flat screen before you (the
    // Cutscenes row's "Cinema screen"), whatever that row says; off (the default) keeps the row's choice. A right-stick
    // click in a scene switches it (sh3vr.cpp map_pad). The game's movies are on that screen either way.
    bool cutscenes_2d = false;
    bool auto_third_person = true;  // LIST 35: third person where the game's own camera is needed
    bool height_auto = true;     // LIST 42 (session 6): the player's height measured from the headset, standing
    float player_height_cm = 165.0f;  // "Your height" when it is not measured
    bool seated = false;
    bool room_walk = true;       // walking in the room moves Heather
    int body = 0;                // Heather's body in first person: 0 shown (her head hidden), 1 hidden (hands only)
    bool arms_follow = true;     // LIST 19: her arms reach the controllers (IK on her own bones), her own hands at the ends
    // 0.1.12 (owner 217: "Add debug visualization for IK targets, joint constraints, grip anchors, and elbow positions so
    // problems can be objectively diagnosed"): the grip debug lines over the eyes' pictures in the headset (the PC rig's
    // SH3_GRIP_DEBUG view); off to start, a testing view
    bool grip_debug_view = false;
    bool body_fade = true;       // LIST 43: Jak's body fade near the eyes
    bool hide_arms_near = false; // LIST 43: her arms fade from further away (12-30 cm, not 7-16)
    bool spatial_sound = true;   // LIST 34: 3D sounds placed from the head (sh3.c, the listener of 0x46CDF0 / 0x46CFE0)
    bool film_grain = false;     // the game's noise effect (session 7, the owner: "sh3's built in noise/film grain effect should
                                 // be disabled by default. can be re-enabled via in game settings"): sh3.c 0x41C090
    bool drifting_fog = false;   // owner 79 (session 16): the game's drifting fog, on a far layer in the world (d3d8.c,
                                 // sh3vr_far_layer_map); 0.1.3 off (owner 84: "drifting fog should be off by default")
    // owner 81 (session 16): the PC VR mod's picture settings ([Image] ExposureStops, Contrast, Saturation,
    // VignetteStrength; [OpenXR] EnableFXAA), sh3vr.cpp picture_pass; 100 % = the game's own look
    float brightness = 100.0f;   // %, the picture's light (a multiple of it)
    float contrast = 100.0f;     // %
    float saturation = 100.0f;   // %, "Color saturation"
    float dark_edges = 0.0f;     // %, "Darker edges" (the PC VR mod's vignette)
    bool smooth_edges = false;   // FXAA (the PC VR mod's EnableFXAA); 0.1.3 off (owner 84: no screen filters by default)
    bool her_shadow = false;     // LIST 56 (session 12, owner messages 49-50): her IK body, her weapon and a part held cast
                                 // shadows from the flashlight in the game's own stencil shadows (her_shadow_tris, d3d8.c);
                                 // 0.1.5 off by default (owner 100: "turn the ik body shadow off by default too");
                                 // 0.1.7 no longer offered (owner 135): the game's own shadow, cast from her body as drawn
    float panel_distance = 1.4f;
    float panel_width = 1.2f;
    bool panel_follow = true;    // the screen comes round when the head turns far from it
    bool menus_in_view = true;   // session 11 (owner 44): a screen (menus, inventory, map) opens where you look, fades
    bool messages_at_things = true;  // session 11 (owners 42-43): the game's messages by the thing they are about
    // Comfort
    int turn = 1;                // 0 snap, 1 smooth: 0.1.3 smooth (owner 84: "smooth turn should be on by default")
    float snap_degrees = 45.0f;
    float smooth_degrees = 120.0f;  // a second, the stick fully over
    int move_by = 0;             // 0 head (the default, the owner 2026-11-24), 1 the left hand
    bool sprint_toggle = true;   // 0.1.6 (owner 111: "an option for a sprint toggle (on by default)"): a left-stick click runs
                                 // until clicked again or the stick is let go; off, she runs while it is held in
    bool vignette = false;       // the comfort vignette while turning or moving: 0.1.3 off (owner 84: no screen filters)
    float vignette_strength = 50.0f;  // %
    bool head_fade = true;       // the head in a wall darkens the view
    // Pointer
    bool pointer = true;
    int pointer_hand = 0;        // 0 either (the last trigger pulled), 1 left, 2 right
    int beam_look = 0;           // 0 Silent Hill (rust red), 1 white
    // Hands and weapons
    bool left_handed = false;
    bool aim_by_hand = true;     // the gun aims where the controller points
    bool quick_raise = true;     // a pull raises the gun and fires at once (sh3.c: her raise and the shot's start sped up)
    bool laser = true;           // the guide dot
    bool auto_aim_first_person = false;
    bool two_hand = true;
    int grip_spot = 0;           // 0.1.7 (owner message 124): the two-hand grip spot: 0 as saved, 1 adjust (taking hold
                                 // sets it), 2 the weapon in the hand reset, 3 every weapon reset (then 0 again;
                                 // sh3vr_combat.cpp update_two_hand)
    bool grip_anywhere = true;   // 0.1.8 (owner message 146: "the grip gun anywhere mode should be a seperate toggle"):
                                 // the other hand takes the weapon wherever it takes hold, wrapped round the part there;
                                 // on by default from 0.1.13 (owner: "make it so take hold where you want it is the new
                                 // default for weapon grip with two hand"; defaults 7, load_options)
    int swing_needed = 1;        // 0.1.8 (owner message 146: "make sure the melee isnt too senstiive off the bat"): how
                                 // hard a real swing must be: 0 light (0.1.7's), 1 normal, 2 hard
    bool physical_melee = true;
    bool heavy_swing_animation = false;  // 0.1.18 (issue 4: "Melee with anything but the knife really sucks, and takes
                                         // forever ... the object touching the enemy without relying on any character
                                         // animations"): off, a heavy weapon (pipe, katana, maul, beam saber) hits where
                                         // and when it touches and presses no attack of the game's (her animation and its
                                         // second's stand); on, as 0.1.17 (her own attack too)
    float melee_damage_pct = 200.0f;  // 0.1.7 (a player on 0.1.6: "The enemies seem to take an absurd amount of knifing to
                                      // kill"): physical melee and punches deal this much of the game's damage
    bool punches = true;
    bool gun_club = true;
    bool holsters = true;
    bool gun_on_hip = true;      // 0.1.6 (owner 122): the gun's holster at the main-hand hip, the melee weapon's over the
                                 // main-hand shoulder; off: as 0.1.0-0.1.5 (the gun over the shoulder, melee at the hip)
    float holster_radius_cm = 18.0f;     // 0.1.6 (owner 122): how near the hand must come to a weapon holster
    float ammo_pouch_radius_cm = 14.0f;  // 0.1.6 (owner 122: "a bit larger"): the ammo pouch's (it was 10 cm)
    float chest_light_radius_cm = 7.0f;  // 0.1.17 (owner 267: "make that ... lamp grip or grab area on the chest
                                         // smaller ... add an area to expand its radius"): it was 13 cm
    bool holster_pouch = true;   // supplies
    int flashlight = 0;          // the chest flashlight aims: 0 where the eyes look, 1 where she faces (the game's)
    bool chest_light_touch = true;
    bool finger_bending = true;
    bool ghost_hands = false;    // owner 98: off by default ("annoying seeing it every time i feel a wall")
    bool grabbing = true;
    bool take_by_hand = true;    // LIST 45: items taken by closing the hand on them (the game's own pick-up runs)
    bool door_by_hand = true;    // 0.1.10 (owner 170, 171): a door's handle taken and pulled or pushed to open it
    bool manual_reload = true;   // LIST 46: guns reloaded with the hands (sh3vr_reload.cpp)
    bool mag_shoulder = true;    // 0.1.18 (owner: "grab from waist and shoulder for mags, left/right shoulder
                                 // accordingly. this will be the default"): an ammo pocket over the off hand's shoulder
    bool mag_anywhere = false;   // 0.1.18 (issue 4: "the ability to grab anywhere after ejecting a mag"): with the
                                 // magazine out, the off hand closing anywhere off the gun takes a new one; off to start
                                 // (owner: "grab anywhere a toggle still if wanted")
    bool hand_sounds = true;     // a sound for every hand action (holsters, the pouch, the slide, a hand on a wall...: sh3vr_sounds.cpp)
    bool wrist_health = true;    // LIST 49: the health and stamina bars on her left wrist, where her watch is, shown when
                                 // looked at; 0.1.6 "Health and stamina on your wrist", on the View page (owner 111: a toggle)
    bool blocking = true;        // LIST 50: a raised weapon or arm takes a monster's hit (less damage)
    bool shake_free = true;      // owner message 38: shaking the controllers counts as the game's button mashing to get free
                                 // when she is knocked down or held (sh3vr_combat.cpp struggle_frame; sh3.c 0x4D44E0)
    bool hold_bar = true;        // 0.1.7 (owner message 128): the purple break-free bar in view while she is held or down
    bool hints = true;           // 0.1.7 (owner messages 143, 144): every hint, each shown once (sh3vr_tips.cpp): the start,
                                 // a door or an item in reach, a grab, the first gun and melee weapon, the flashlight, low
                                 // health, and the reload's steps (the first reload of each gun); the VR menu's Hints page
    // Vibration (LIST 23, 44; the keys stay haptics* so earlier sh3vr.ini files keep their settings)
    bool haptics = true;
    float haptics_strength = 100.0f;  // %
    bool heartbeat = true;
    bool damage_pulse = true;
    bool haptic_surfaces = true; // walls and floors under the hands, harder the harder a hand presses
    int haptic_extra = 2;        // 0 off, 1 pickups (and doors), 2 the whole world (steps, landings, knock-downs...)
    bool haptic_weapon_change = true;
};
extern Options opt;

enum class Kind { kSwitch, kChoice, kNumber };
struct OptionRow {
    const char* key;            // sh3vr.ini
    const char* name;           // as players say it
    const char* page;
    Kind kind;
    void* value;                // bool*, int* (choices), float* (numbers; choices too when `values` is set)
    float lo, hi, step;         // numbers
    const char* const* choices; // choices: their names
    int count;
    const float* values;        // a float option chosen from a list (refresh rate)
    const char* unit;           // numbers: shown after the value
    bool next_start;            // takes effect when the game starts again
};
const OptionRow* option_rows(int& count);
const char* const* option_pages(int& count);
void load_options();
bool save_options();
std::string option_value_text(const OptionRow& r);
void option_step(const OptionRow& r, int dir);  // -1 / +1; a switch flips either way

// ---------------------------------------------------------------- the frame (sh3vr.cpp)

enum class ViewMode { kFlat, kFirstPerson, kCamera, kScreen };

extern Headset* hs;
extern bool active;
extern FrameInfo fi;
extern bool have_frame;
extern float display_hz;
extern Sh3VrGame game;
extern ViewMode view_mode;
extern bool third_person;      // the player's toggle (the left menu button held)
extern bool auto_third;        // LIST 35: the game's camera taken for a place that needs it
extern bool vr_menu_open;
extern Sh3VrMove move;
extern Controls prev;          // last frame's controls
extern int point_hand;         // the hand that points at screens (0 left, 1 right)
extern bool mouse_on;          // the pointer is on a screen this frame
extern bool catching_up;       // Heather walks to the head (room walk)
extern float blocked_seconds;  // ... and has not got closer: something holds her

bool head_known();
bool in_play();                // playable, no cutscene or demo, no VR menu
float frame_dt();              // the display's period: the game's own tick (one a frame)
float motion_dt();             // 0.1.3: the real seconds since the last frame (hand speeds, swings, smooth turn)
int main_hand();               // kRight, or kLeft when left-handed
// LIST 45: the spot (world) a closing hand asks the game's action at this frame, and the event the game found there.
bool hand_action_at(Vec3& world);
void hand_action_found(int event);
void button_action_found(int event, int pass);  // 0.1.7: the action button used something (a tick and a buzz)
// Session 11: a free hand reaching out (its palm, world) for the action check without the button, and what it found.
bool hand_reach_point(int hand, Vec3& world);
// Session 11: where a hand last used something (world) if within `seconds`; the GL link helper (sh3vr_body.cpp).
bool recent_hand_use(Vec3& world, float seconds);
unsigned gl_link_program(const char* vs, const char* fs, const char* what);
void hand_hover(int hand, int event, bool door);  // (0.1.10: door, sh3.c sh3_event_is_door)
int off_hand();

Vec3 to_game(Vec3 v);
Quat to_game(Quat q);
Vec3 game_yaw(Vec3 v, float yaw);
Quat game_yaw_quat(float yaw);
float heading_of(Vec3 f);
float wrap(float a);
Vec3 normalized(Vec3 v);
Vec3 cross(Vec3 a, Vec3 b);
Vec3 lerp(Vec3 a, Vec3 b, float t);

// Tracking <-> the game's world this frame (false from map_ready: no view yet).
bool map_ready();
Vec3 world_point(Vec3 tracking);
Quat world_quat(Quat tracking);
Vec3 world_dir(Vec3 tracking_dir);
Vec3 tracking_point(Vec3 world);
Quat tracking_quat(Quat world);
// 0.1.12 (owner 207's brief, section 9) the PC rig's grip debug view (SH3_GRIP_DEBUG=1): dots and lines (tracking
// space, metres; rgb 0xRRGGBB) laid over the sim's pictures of this frame (none on the headset); grip_debug(): on.
bool grip_debug();
void grip_debug_dot(Vec3 tracking, unsigned rgb);
void grip_debug_line(Vec3 tracking_a, Vec3 tracking_b, unsigned rgb);
Vec3 heather_chest_world();    // first person: where her chest is (the flashlight's place)
float player_height_m();       // the player's height (m): measured standing (the default) or "Your height"

// The frame camera as the eyes drew it (for VR's own drawing and the probes).
bool camera_ready();
const float* frame_vp();               // 16 floats, column-major: P * V of the frame camera (D3D clip space)
const float* eye_corrections();        // 32 floats: the two eyes' mat4 (uEye)
float linear_depth(float d);           // a depth-buffer value (D3D z / w, 0..1) to the eye's distance (game units)
// A world point (game units) through eye `e`'s full transform: D3D clip space.
void clip_of(int e, Vec3 world, float out[4]);

// Haptics (the Haptics option and strength applied).
void buzz(int hand, float strength, float seconds, float hz = 160.0f);

// Comfort: the vignette's strength wanted this frame (0..1) and the head-in-wall darkening (0..1).
float comfort_vignette();
float head_in_wall();

// ---------------------------------------------------------------- the hands (sh3vr_body.cpp)

enum Finger { kThumb = 0, kIndex, kMiddle, kRing, kPinky };

struct HandState {
    bool valid = false;
    Pose grip, aim;            // tracking
    Vec3 vel;                  // tracking, m/s (smoothed; the room's, not Heather's walk)
    float speed = 0;           // |vel|
    float want[5]{};           // finger curls the controls ask (0 open .. 1 fist)
    float curl[5]{};           // as shown (stopped by the world; below 0 bent back against a surface)
    float stop[5] = {1, 1, 1, 1, 1};  // the world lets each finger close this far (the probes, a frame late)
    bool inside = false;       // the hand went through a surface: it is shown at `contact`, its ghost where it is
    Vec3 contact;              // tracking
    Vec3 push;                 // tracking: the palm moved out of the surface it is at (session 8), eased as it lets go
    bool resting = false;      // the palm rests on a surface (a plane fitted where it is)
    bool touching = false;     // a surface at the fingertips (a haptic tick when it starts)
    bool holding_weapon = false;  // the weapon is in this hand (sh3vr_combat.cpp)
    bool on_foregrip = false;     // this (off) hand holds the weapon's other grip
    Pose shown;                // tracking: the pose the hand is drawn at
};
extern HandState hands[2];

void body_frame();             // begin_next_frame: poses, fingers, the probes' answers
void body_draw(unsigned bb_tex, unsigned depth_tex, int w, int h);  // present: the probes, head fade, vignette
void body_crash_info(FILE* f);
// The guide dot's place (tracking) when the gun's ray met the world last frame.
bool guide_hit(Vec3& at);
float view_blocked(int* seen = nullptr, int* behind = nullptr);  // the world before the eyes in a scene in first
                                                                // person (m; 0 none that near, -1 not known)

// ---------------------------------------------------------------- Heather's body (sh3vr_ik.cpp, LIST 19, 41-44)

// One of her fingers in a controller's grip space (metres, that hand's own: not mirrored), from her model's rest pose:
// the base joint, the three segments (base to middle, middle to last joint, last joint to the tip) open, the axis it
// closes about and each joint's angle at a full fist (radians).
struct FingerGeo {
    Vec3 knuckle;
    Vec3 seg[3];
    Vec3 axis;
    float joint[3];
    Vec3 across;               // session 43, the thumb's: its bend across the palm toward the little finger (unit)
    Vec3 twist;                // session 57c, the thumb's: its metacarpal's line, + its opposition twist (ThumbPose)
};
struct HerHand {
    bool valid = false;
    FingerGeo f[5];            // thumb, index, middle, ring, pinky
};
extern HerHand her_hands[2];   // the probes (sh3vr_body.cpp) use her own fingers' shapes
// Session 31: each hand's index spread sideways at its knuckle as drawn (degrees: sh3vr_body.cpp finger_points' spread,
// body_fingers sets it, the trigger finger reaching a gun's trigger; sh3vr_ik.cpp pose_fingers draws it).
extern float index_spread[2];
// Session 31: each hand's thumb swung sideways at its root as drawn (degrees, the same rotation; body_fingers sets it,
// the thumb laid along a gun's frame or round a handle: sh3vr_body.cpp thumb_rest).
extern float thumb_spread[2];
// Session 43 (owner 207's brief, section 5, "thumb opposition"; notes/agent-thumb-refs-0.1.12.md and its cross-check):
// her thumb's joints all bent about one axis, the fingers' kind (across its first segment in the palm's plane), so its
// middle and last joints lifted it out of the palm like a fifth finger. A real thumb is turned about a quarter turn from
// the fingers: those two joints bend it across the palm toward the little finger, about an axis near the palm's normal
// (godot-xr-tools' fist: 3 degrees from it, 88 from ours). Each hand's `lane` as drawn (0 .. 1; body_fingers sets it,
// the thumb round a gun's grip, thumb_wrap): joint j's bend axis turned from the old one toward the across one
// (FingerGeo::across, sk.thumb_n) by kThumbAcross[j] of it, as ROCK's thumb lanes blend theirs; 0 is the thumb before.
extern float thumb_lane[2];
constexpr float kThumbAcross[3] = {0.0f, 0.5f, 1.0f};
// Session 44: the lanes a gun's thumb is searched in (thumb_wrap; its best then refined by 0.15 either way): 0 the thumb
// before; 0.8 the references' pistol wrap (godot-xr-tools' "Pistol": its middle joint's axis 0.39 of the way across,
// its last 0.82); 1 the farthest across (its middle joint 0.5, its last 1: their fist's last, not its middle joint's 1,
// which no gun's grip asks; the cross-check's D2). Across the palm its two outer joints close no farther than
// kThumbAcrossMost (60 and 52.5 degrees: godot's fist 45 and 58, FRIK's closed 21 and 64, SHF's 37 and 53);
// kThumbMost (72, 63) stays the lift's alone, the thumb before.
constexpr int kThumbLanes = 4;
constexpr float kThumbLane[kThumbLanes] = {0.0f, 0.4f, 0.8f, 1.0f};
constexpr float kThumbAcrossMost = 1.5f;
// Joint j's bend axis at `lane` from the old one (`bend`) and the across one (both unit, in any one frame), unit.
Vec3 thumb_joint_axis(Vec3 bend, Vec3 across, int j, float lane);
// Session 36 (owner message 169: "shape the fucking hand around them with no clipping"): each joint's curl over its
// finger's as drawn (0: every joint at the finger's curl; body_fingers sets it, a finger round a weapon's grip closed
// joint by joint; sh3vr_ik.cpp pose_fingers draws it, sh3vr_body.cpp finger_points3 bends the same).
extern float finger_joint_off[2][5][3];
// A finger bent back (a curl below 0: pressed flat on a surface, or poked at a wall, as Jak's and Ratchet's fingers
// are): each joint by this share of its fist bend per unit of curl, most at the knuckle, down to kFingerBackMost.
// sh3vr_body.cpp's finger_points and sh3vr_ik.cpp's pose_fingers bend them alike. Her model's open hand is a relaxed
// one, its fingers curled toward the palm (30 degrees at the knuckle, 55 past the middle joint: vr125's hand
// geometry), so -0.4 with these shares lays them flat (within 10 degrees each), not past it: a hand pressed flat on a
// table or a wall lies flat on it (vr125: at -0.3 the fingertips held the palm 2.5 cm off the floor). The thumb's own
// fist bend is small (25 degrees at its root) and it rests 26 to 31 degrees toward the palm: three times its share at
// the root spreads it 30 degrees back, beside the palm as a hand laid flat has it (vr126: it held the palm 1.8 cm off
// the floor). [0] the thumb, [1] the fingers.
constexpr float kFingerBackMost = -0.40f;
constexpr float kFingerBack[2][3] = {{3.0f, 0.5f, 0.5f}, {1.0f, 0.45f, 0.6f}};
// Session 42 (owners 202, 203: "thumb should wrap around the pistol, you know, like every other fuckjing vr game ever",
// "refine ALL guns with this in mind"): a gun's thumb closes each joint past a fist's (curl 1: 25, 40 and 35 degrees,
// her thumb's model limits) to wrap the grip, as far as kThumbMost (45, 72 and 63 degrees: a real thumb's root, middle
// and last joints close about that far round a handle); every other finger, and a thumb anywhere else, stop at 1.
constexpr float kThumbMost = 1.8f;
inline float curl_most(int f) { return f == kThumb ? kThumbMost : 1.0f; }
// Session 57c (owner 244-245: "Stop treating the thumb as an ordinary curling finger ... anatomically correct thumb
// opposition, adduction, and flexion across the CMC, MCP, and IP joints"): her thumb as its own joint chain. Each joint
// turns about its own axes as the joints before it carry them (a skeleton's local axes), from her model's rest thumb:
//   CMC (its root, the trapeziometacarpal joint): `abd` about her thumb's bend axis (sk.bend, FingerGeo::axis: + lifts
//     the metacarpal toward the palm's side, palmar abduction), `flex` about the axis across her palm (sk.thumb_n,
//     FingerGeo::across: + sweeps it across the palm toward her little finger), `twist` about the metacarpal's own line
//     (sk.thumb_t, FingerGeo::twist: + pronation, the pad turned to face her palm and fingers: opposition);
//   MCP: `mcp_flex` about the across axis as carried (+ flexion), `mcp_abd` about the bend axis as carried;
//   IP: `ip_flex` about the across axis as carried (+ flexion); `ip_abd` about the bend axis as carried, only the free
//     hand's curl (thumb_pose_of_curl: the one-axis thumb before, drawn exactly as it was).
// Degrees. The signs are anatomical on either hand: each axis is signed by what it does on that hand (ik.cpp setup).
// Fitted to godot-xr-tools' thumbs within 1 degree a segment (scratchpad fit_chain.py): their Grip (a fist round a
// handle) CMC 1 -15 -5, MCP 40 1, IP 58; their Pistol CMC -14 -9 8, MCP 19 22, IP 41.
struct ThumbPose {
    float abd = 0, flex = 0, twist = 0;
    float mcp_flex = 0, mcp_abd = 0;
    float ip_flex = 0, ip_abd = 0;
};
// The thumb's joints as drawn (body_fingers sets them each frame her hand is read; sh3vr_ik.cpp pose_fingers draws
// them, sh3vr_body.cpp finger_points3 and finger_frames lay the probes alike). thumb_posed[h]: the chain is drawn
// (thumb_lane[h] is then kThumbPosedLane, so every caller that lays the thumb as drawn gets the chain).
extern ThumbPose thumb_pose[2];
extern bool thumb_posed[2];
constexpr float kThumbPosedLane = -2.0f;
// Each joint's turn from rest (q[j] turns segment j as drawn), the rest axes L (bend), N (across), T (twist) given in
// any one frame, unit.
void thumb_chain(const ThumbPose& t, Vec3 L, Vec3 N, Vec3 T, Quat q[3]);
// The free hand's one-axis curl, each joint's c3[j] (0.1.11's thumb, curl_most's range), as a chain pose.
ThumbPose thumb_pose_of_curl(const float c3[3]);
// A real thumb's joint ranges (degrees), so no pose hyperextends or twists past one: thumb_pose_clamp.
ThumbPose thumb_pose_clamp(const ThumbPose& t);
struct Capsule {
    Vec3 a, b;                 // world
    float r;                   // game units
};

int ik_heather_bones(float* bones, int n, const Sh3VrModel* m);
void ik_scene_head(const float* bones);  // LIST 48: her head as a scene poses her model away from her place
// The game's own pose of her hand bone h (world: its local axes, unit, and origin; the frame it came in), before VR moved
// it: the weapon's place against it is the game's grip (sh3vr_combat.cpp's native grips).
bool ik_game_hand(int h, Vec3 axes[3], Vec3& origin, int& frame);
// Her hand bone for a controller grip pose (tracking: the bone's local axes, unit; its origin, metres), and back.
bool ik_hand_bone_for_pose(int h, const Pose& pose, Vec3 axes[3], Vec3& origin);
bool ik_pose_for_hand_bone(int h, const Vec3 axes[3], Vec3 origin, Pose& out);
// Her shoulder (tracking, metres) and her arm's reach from it to the hand bone (metres), as the arm was last solved.
bool ik_arm_reach(int h, Vec3& shoulder, float& reach);
// Session 52: a weapon's second grip for hand h this frame (a controller grip pose, tracking), before the weapon is held
// back toward her; past her reach, her collar turns forward toward it (VRArmIK's limit, 33 degrees)
void ik_reach_want(int h, const Pose& pose);
// 0.1.12 (session 49): her wrist's bend toward the palm and to the side (degrees) for her hand at a controller grip pose,
// her arm as last solved, its elbow at its least straining place round its circle clear of her eyes, over her shoulder
// and (build 351) her trunk, as the wrist's limit leaves them out (session 50; the other hand's turn on its grip weighs it).
bool ik_wrist_for_pose(int h, const Pose& pose, float& flex, float& dev);
// 0.1.12 (session 50, build 349): the wrist's strain at that bend (the joint-limit cost against the American Academy of
// Orthopaedic Surgeons' wrist range, sh3vr_ik.cpp wrist_strain: 0 at the range's middle), -1 past its range; `share`, if
// given: its share of the range (1 at its edge)
float ik_wrist_strain(int h, float flex, float dev, float* share = nullptr);
// 0.1.12 (session 50): the other hand's turn on its grip as drawn (degrees: round the handle, across the palm) and the
// fingers closing round the grip at the fitted hold (bit f for finger f; -1 not tried yet), for the pictures' log
void combat_second_turn_now(float& rod, float& palm, int& held);
// 0.1.12 (session 49, build 348): which of hand h's four fingers, closing at `pose` (tracking), meet the weapon in hand
// (bit f for finger f; sh3vr_body.cpp): the other hand's turn on its grip keeps every finger that closes round the grip
// at the fitted hold closing round it; `curls` (session 50), if given, each finger's curl where it meets it (-1: none)
int body_grip_fingers_meeting(int h, const Pose& pose, float* curls = nullptr);
// 0.1.12 (session 50, build 352): the nearest of hand h's palm and blended skin to the weapon at `pose` (the fit's
// reading; its fingers closed to curls[f], below 0 or none 0.3; metres, below 0 in it): the turn on the grip keeps her
// palm out of the weapon
float body_grip_palm_clear(int h, const Pose& pose, const float* curls);
// 0.1.12 (session 52): hand h on the second grip at `pose` as body_fingers draws it there (each finger wrapped, the
// thumb at its rest), its whole skin against the weapon and her main hand as drawn (body_grip_mesh's reading; metres,
// below 0 in either; 1e9 before her hand's skin is taken): the turn on the grip judged as it will be drawn
float body_grip_hand_clear(int h, const Pose& pose);
// Session 59: hand h at `pose` with its fingers and thumb as drawn last frame (its thumb as the grasp laid it), all its
// skin but her wrist's against the weapon (metres, below 0 in it; 1e9 before her hand's skin is taken): a take's eased
// pose judged as it will be drawn
float body_drawn_hand_clear(int h, const Pose& pose);
// Session 59: the other hand as drawn the last frame it eased onto its grip (body_fingers; 1e9 on any other frame)
float body_easing_drawn_clear(int h);
// Session 58: hand h's palm points (palm_points: each knuckle, the heel of the hand 7.5 cm behind it, both faces; the
// thumb's root) at `pose` (tracking): where her hand reaches along a grip as it is turned there
int body_palm_points(int h, const Pose& pose, Vec3 out[18]);
extern int arms_ik_frame;   // the frame her arms were last put at the controllers
extern Vec3 game_head;         // LIST 48: the middle of her head as the game's animation posed it (before VR), world ...
extern int game_head_frame;    // ... in this frame
extern Vec3 game_head_fwd;     // 0.1.5: where her face points as the game posed her head (world, unit) ...
extern int game_head_fwd_frame;// ... in this frame (Dynamic cutscenes face it on the switch to her eyes)
extern Vec3 heather_head;      // world: the middle of her head (her head bone, as posed) ...
extern int heather_head_frame; // ... in this frame (the first-person cut's sphere; -1 never)
bool own_hands_now();          // her own finger hands are posed this frame (sh3vr_own_hands)
int ghost_bones(float* out, int n);
void ghost_pass(bool on);
void item_pass(bool on);  // the flashlight drawn in the hand (sh3.c)
bool ik_plain_pass();      // 0.1.10: neither of those two passes is being drawn
int body_cut(const float vsc[96][4], uint32_t stride, int main_cam, int ffp, int pal_count, Sh3VrCut* out);
// Her arms, hands and fingers this frame (world): the probes leave out what they see of her.
int own_capsules(Capsule* out, int max);
bool ik_forearm(int h, Vec3& elbow, Vec3& wrist, Vec3* watch_out = nullptr);  // LIST 50: her forearm as drawn this
// frame (world); `watch_out`: out of the back of her wrist as its twist bone turns it (LIST 49; zero when not solved)
bool ik_hand_drawn(int h, Vec3& wrist, Vec3 knuckle[4], Vec3 thumb[3]);  // 0.1.10: her hand's bones as last drawn
float ik_wrist_bend(int h);  // session 38: hand h's wrist bend as last drawn (degrees; -1 before her arms are solved)
// session 49: hand h's wrist as last drawn, toward the palm and to the side (degrees), and its share of the wrist's range
bool ik_wrist_split(int h, float& flex, float& dev, float& share);
// Session 38 (owner 178): how far hand h drawn at `pose` turns its wrist-to-knuckles line from the controller's, her real
// hand's (degrees): the bend her drawn wrist takes there, her arm following the controller's forearm (sh3vr_body.cpp).
float body_wrist_swing(int h, const Pose& pose);
bool body_trigger_on(int h, float* curl);  // (session 57: the trigger finger on this gun's trigger, anchor_check)
float body_aim_swing(int h, const Pose& pose);  // (session 54: her hand off the controller's aim ray, degrees)
bool ik_fingers_drawn(int h, Vec3 joint[5][3]);  // ... and each finger's joints (its segments' bones' origins)
// 0.1.10: which hand of hers a palette bone (its origin; `axes`, its axes, when given, must match too: a forearm bone
// shares her wrist's origin) is, -1 neither; `own`: the hand's own bone; `seg`: the finger segment it is or rides on
// (finger * 3 + segment), else -1
int ik_hand_of_bone(Vec3 o, bool* own = nullptr, int* seg = nullptr, const Vec3* axes = nullptr);
// Session 38 (vr549: the maul's end through her left forearm): which forearm of hers a palette bone is (its origin on
// her forearm's line as drawn, elbow to wrist, and not a bone of her hand's: ik_hand_of_bone), -1 neither
int ik_forearm_of_bone(Vec3 o, const Vec3* axes = nullptr);
void ik_crash_info(FILE* f);
Vec3 tracking_dir(Vec3 world_dir);

// The frame camera's clip space back to the world (16 floats, column-major); false before the camera is known.
bool clip_to_world(float out[16]);

// ---------------------------------------------------------------- combat (sh3vr_combat.cpp)

void combat_frame();           // begin_next_frame after body_frame
void combat_pad(Sh3VrPad& p, uint16_t& add_buttons, bool& block_attack);  // map_pad in play (first person)
bool weapon_shown_in_hand();   // a weapon is drawn at the main hand (first person)
bool combat_gun_in_hand();
bool weapon_two_handed();     // 0.1.6: the other hand on the weapon's second grip (her body keeps facing the head)
float combat_two_hand_ease();  // 0.1.11: the other hand's ease onto the second grip (0 off it .. 1 on it)
bool combat_second_turning();  // 0.1.12 (session 49): the other hand turning on its grip (its fingers wait, as easing)
bool combat_two_at_once();     // 0.1.12 (session 57): the other hand went onto its grip at once this take (its thumb too)
bool combat_support_curls(int h, float out[4]);  // session 65: the other hand's authored curls (index..little) there
// Owner 61 (session 14): the beam saber in the VR hand with physical melee on: the main trigger is the game's ready alone
// (its beam lit, action 7), the attack the swings' own (vr202: the attack held with the ready gave action 37, no beam).
bool combat_trigger_readies();
// For a while after a shot, a world point (game units) of one of the game's screen-space effects that is the gun's own
// (within half a metre of the game's gun): the map that puts it at the gun in the hand (column form: R p + t), and for
// the log its distance from the game's gun, that gun's place and where the flash's middle goes (sh3vr_effect_map).
bool combat_effect_rel(const float point[3], int tex_w, float r[3][3], float t[3], float info[7]);     // a gun or the stun gun is in the main hand (first person)
// Owner 61 (session 15): the beam saber's line (game units, world), palm to the hold's tip, as the game's animated hand
// holds it (where the game draws its beam's sprites) and as the VR hand holds it; false unless the saber is in the VR
// hand in first person with both places live (sh3vr.cpp sh3vr_beam_sprite).
bool combat_beam_line(float game_a[3], float game_b[3], float vr_a[3], float vr_b[3]);
// ... and the map (column form: R p + t, game world) that moves what the game places at its saber to the VR hand's.
bool combat_beam_map(float r[3][3], float t[3]);
bool combat_weapon_world(float m[16], const float base[16]);  // the game's weapon (D3D 4x4 in her space, base her world) moved to the hand (sh3.c 0x495360)
// The gun's muzzle and pointing (tracking) for the guide dot and the shots; false: no gun in hand.
bool gun_ray(Vec3& from, Vec3& dir);
// The game's weapon (in her animated hand) to the weapon drawn in the hand, a world point and a direction (its shots,
// muzzle flash, light and effects: sh3vr_weapon_to_hand); false when no weapon was drawn in the hand last frame.
// from_hand: the place was read from her animated hand bone, not from the weapon's own (already moved) matrix.
bool combat_weapon_map(Vec3& point, Vec3& dir, bool from_hand);
bool weapon_guide_dot();     // the weapon in hand shows the guide dot (its ShowGuideDot)
bool melee_hold_still();
const char* weapon_name(int slot);
// 0.1.11 (owner 194): the VR menu's "Weapon in hand" rows for the weapon drawn, else the one equipped (sh3vr_combat.cpp):
// row k 0 left/right, 1 down/up, 2 back/forward (it moves in her hand, her hand kept still), 3 its angle (it tilts with
// her hand); its name (false: no weapon), a row's value, a step (each written to sh3quest_weapons.ini), and putting the
// weapon (or every weapon) back at its fitted place (the weapons put back; 0 with none to put back).
bool weapon_adjust_name(std::string& name);
std::string weapon_adjust_text(int k);
bool weapon_adjust_step(int k, int dir);
int weapon_adjust_reset(bool all);
void combat_crash_info(FILE* f);
int combat_weapon_draw(uint32_t nv, uint32_t np, uint32_t stride, int pal_count, const int* pal_bone, float vsc[96][4]);
// 0.1.8: a draw of the weapon just made in the hand (its vertices, faces and constants as drawn): its own shape's faces
void combat_weapon_mesh(const uint8_t* v48, int nv, const uint16_t* tris, int nt, const float* c, uint32_t key);
// 0.1.10 (owner 172): each skinned draw of hers or of the weapon in her hand (her hands as drawn, against the weapon)
void combat_hand_mesh(const uint8_t* v48, int nv, const uint16_t* tris, int ntris, const float* c, int kind);
// ... hand h's drawn palm, fingers and thumb against the weapon, for the rig's picture lines (0: nothing to say)
int combat_hand_mesh_report(int h, char* out, int n);
// Session 38 (vr555/556: the left-handed maul's end 10 mm into her left forearm, the right-handed flamethrower's body
// 6.4 mm into her right, the left-handed beam saber's hilt 5.1 mm into her right): hand h's forearm as last drawn, turned
// about her elbow to where hand h drawn at `pose` (tracking) puts her wrist, against the weapon as drawn: its nearest
// (metres, below 0 in it); 1e9 when not known (the rig only: her forearm is taken there alone)
float combat_forearm_clear(int h, const Pose& pose);
// ... hand h's vertices on one finger's segment alone as last drawn (world; `seg`: finger * 3 + segment), with its bones
// as drawn then: how many (0: none caught in the last two frames)
int combat_hand_finger_mesh(int h, const Vec3** v, const uint8_t** seg, Vec3 joint[5][3], Vec3& wrist, Vec3 knuckle[4],
                            Vec3 thumb[3]);
// ... hand h as last drawn, whole: every vertex (world); each one's bones as skinned, 4 a vertex (`it`: the finger's
// segment it is or rides on, finger * 3 + segment, -1 the hand's own bone, -2 another, her forearm's; `iw` its weight,
// 0 none; `iq` where that bone alone puts it, world); its triangles (3 a triangle, indices into v); its bones as drawn
// then. False: none caught in the last two frames.
struct HandDrawn {
    int n = 0, ntri = 0, frame = -1;
    const Vec3* v = nullptr;
    const int8_t* it = nullptr;
    const float* iw = nullptr;
    const Vec3* iq = nullptr;
    const int* tri = nullptr;
    Vec3 wrist, knuckle[4], thumb[3], joint[5][3];
};
bool combat_hand_drawn(int h, HandDrawn& out);
int combat_weapon_bones(float* bones, int n);  // LIST 24: the extras carried to her IK hand (sh3.c 0x45EC00 wrapper)
// The weapon in the main hand (first person, drawn there): a point of its model (model units, the held bone's) in
// tracking space, through the same frame the draw uses. false: no weapon placed in the hand.
bool weapon_point(Vec3 model, Vec3& tracking);
// ... and a direction of its model (unit, tracking).
bool weapon_dir(Vec3 model, Vec3& tracking);
// ... a tracking point in its model (model units).
bool weapon_model_point(Vec3 tracking, Vec3& model);
// ... its palm point (tracking) and its barrel's or blade's pointing (unit, tracking).
bool weapon_forward(Vec3& base, Vec3& fwd);
// (nv, np) is the weapon in the hand's mesh (first person).
bool weapon_signature(uint32_t nv, uint32_t np);
// The weapon's line as the controller holds it (tracking: the palm to the tip), for its probes against the world.
bool weapon_reach(Vec3& from, Vec3& to);
// The drawn weapon's shape (world capsules): the probes take it for the weapon, not the world.
int weapon_capsules(Capsule* out, int max, bool with_flash = true);  // with_flash: the muzzle flash just after a shot (not for shadows)
int her_shadow_tris(const float view[16], const float proj[16], float* out, int max_tris, int counts[5]);  // LIST 56 (session 12)
// 0.1.7 (owner 123): her shadow from a room lamp in place of the game's own (her mesh as drawn; -1 not caught)
bool her_room_shadow_ready();
int her_room_shadow_tris(const float view[16], const float proj[16], Vec3 lamp, float* out, int max_tris, int counts[5]);
// LIST 56 (session 14): a skinned draw of hers in the eyes (kind 1: the weapon or a part in her hand) for her shadow
void shadow_part(const uint8_t* v48, int nv, const uint16_t* tris, int nt, const float* c, uint32_t key, int kind);
bool ik_chest_carry(Vec3 p, Vec3& out);  // a point on her chest as the game posed it, where VR's pose puts it (the chest lamp)
bool ik_hand_carry(int h, float* m, bool on_hand);  // LIST 24: a bone on her animated hand carried to her IK hand (the extras)
int ik_mirror_bones(float* bones, int n);  // 0.1.9: a reflected draw of her model (a mirror) given her VR pose
bool ik_mirror_map(float x[16]);           // ... its map of this frame or the last (row-vector)
bool ik_mirror_carry(int h, float* bones, int n, bool in_hand);  // ... an extra weapon in its hand, through it
bool ik_scene_eyes();                    // 0.1.9 (owner 166): a scene draws her away from her place, the eyes in her head
int ik_scene_bones(Vec3* out, int max);  // ... her bones' places as it draws her (0: no such scene)
// The distance (metres) from a tracking segment to the weapon's surface (negative inside): its capsules, and for the
// other hand the main hand's fist round the grip. 1e9: no weapon placed.
float weapon_clearance(int hand, Vec3 a, Vec3 b);
// How a hand holds the weapon: 0 not, 1 the main hand round its grip, 2 the other hand on its second grip, 3 the other
// hand on the slide or the cocking knob. Its fingers' curl round that grip when nothing stops them (the measured one).
int weapon_hand_role(int hand);
int weapon_shape_key();  // session 36: the profile held and whether its own shape is ready (-1: none placed)
bool weapon_shape_standin();  // session 56: the weapon held is placed and its own shape not yet built (held back)
float weapon_two_share(int hand);  // the other hand's share of the second grip, eased (0 .. 1)
float weapon_hold_curl(int hand);
float weapon_hold_thumb(int hand);  // 0.1.7: the second hand's thumb curl on its grip (-1: as its fingers)
// The game's own gripping hand shown for hand h on the weapon held (its group in Heather's model), -1 her finger hand.
int native_hand_group(int hand);
bool weapon_is_gun();
// Session 42 (owners 202, 203): whether the weapon in hand is one whose thumb wraps its grip (the guns and the stun gun;
// the melee weapons keep session 31's thumb, thumb_rest)
bool weapon_thumb_wraps();
// 0.1.8 (owner message 146: "the fuckin finger isnt even on the trigger and two hand grip hand is still a bit off"):
// how hand h would hold the weapon at `pose` (tracking), sh3vr_body.cpp: each finger closing until it meets the weapon
// (the other hand: the main hand's fingers too), her palm against it, and a gun's main hand with its trigger finger's
// pad on the trigger. score -1: it cannot hold there (why: 1 a knuckle in it, 2 the palm in it, 3 a finger starting in
// it, 4 a finger's curl out of range, 5 her hand as drawn in it (body_grip_mesh), 6 the trigger out of reach, 7 the
// palm off it).
struct GripTrigger {
    bool on = false;
    Vec3 a, b;   // the trigger's blade (tracking, metres)
    float r = 0;
    float pad = 0;  // 0.1.10: how far (metres) her finger's pad stops off the blade it presses (kTriggerPad)
    Vec3 up;     // session 31: the gun's top (tracking, unit): the trigger finger runs along it to the trigger
};
struct GripFit {
    float score = -1, curl[5]{}, palm = 0, wrap = 0, trig_curl = -1, trig_err = 0;
    float opened = 0;  // the fingers' curls (summed) where each, straight in the weapon, comes out of it
    float thumb_in = 0;  // how far past resting the thumb goes into it at its least (metres; thumb_rest)
    float thumb_swing = 0;  // session 31: the thumb's swing at its root resting (degrees; thumb_rest)
    float trig_spread = 0;  // session 31: the trigger finger's sideways spread on the trigger (degrees)
    float trig_rise = 0;    // session 31: how steeply it rises from its knuckle to the trigger (degrees, + up the gun)
    float trig_push = 0;    // session 31: the pad's way closing against the trigger's way pulled (cosine; 1 the same)
    bool trig_whole = false;  // session 31: its pad on the trigger the whole pull (body_trigger_pull_curls)
    float skin = 1;         // 0.1.10: her palm as drawn (body_palm_skin) off the weapon at its nearest (m, below 0 in it)
    // 0.1.10 (owner 172): her whole hand as drawn there (body_grip_mesh): its nearest (m), the part (0 her palm, 1 the
    // skin blended between bones, 2 + f finger f, 7 her main hand as drawn: the other hand against it, session 38), and
    // her palm's and the blended skin's nearest
    float mesh = 1e9f, mesh_palm = 1e9f;
    int mesh_part = -1;
    float pads = 0;         // session 31: the fingers' pads off the weapon past 3 mm, summed (metres)
    float wrist = 0;        // session 38 (owner 178): her wrist's bend there from her real hand (body_wrist_swing)
    float aim = 0;          // session 54 (owner 232): her hand's way there (wrist to middle knuckle) off the controller's
                            // aim ray, the way the real hand points (degrees; body_aim_swing)
    float strain = -1;      // session 54 (owner 232): her wrist's share of its range there, her arm solved to it as drawn
    float strain_fl = 0, strain_dv = 0;  // (ik_wrist_for_pose, wrist_strain; -1 unread) and its bend (degrees)
    float arm = 1e9f;      // session 38 (vr555/556): her forearm as drawn there off the weapon (combat_forearm_clear, m)
    int why = 0;            // (8, session 38: the other hand's wrist bent past fit_wrist_most; 9, her forearm in the
                            // weapon there, SH3_FIT_ARM=1)
    int finger = -1;   // the finger turned away for (why 3, 4)
    // 0.1.10: why 4: 1 the finger never meets the weapon, 2 it meets it under a third of its curl, 3 over 0.95; why 6:
    // 1 the trigger finger's pad not on the trigger (or its curl there out of 0.12..0.85), 2 no rest for it off the
    // trigger, 3 rising or falling too steeply to it, 4 its skin in the gun on it or resting, 5 not pulling the way the
    // trigger goes
    int sub = 0;
    // (session 39, the rig, SH3_FIT_REF: her main hand as drawn there against the game's own hand on the weapon, mm: the
    // two ways' mean, hers to the game's, the game's to hers; -1 none)
    float ref = -1, ref_ours = -1, ref_theirs = -1;
    // (session 53, the rig, SH3_FIT_THUMB: a gun's main hand's thumb wrapped round its grip there, thumb_wrap: its root's
    // curl, its two outer joints', its lane across her palm, its pad off her middle finger's middle segment and off her
    // middle or ring finger's skin (m); `thumb_wrapped` false: none clear and resting there)
    bool thumb_wrapped = false;
    float thumb_c0 = 0, thumb_c1 = 0, thumb_lane = 0, thumb_mid = 0, thumb_fing = 0;
};
void body_grip_fit(int h, const Pose& pose, bool main, const GripTrigger& trig, GripFit& out);
// (session 39, the rig: SH3_FIT_REF, sh3vr_combat.cpp) her hand's points (tracking) against the game's own hand on the
// weapon in her hand: the mean nearest each way (mm); false with no reference read.
bool combat_ref_mm(const Vec3* tracking, int n, float& ours, float& theirs);
// 0.1.10 (owner 172): a place body_grip_fit took, with her whole hand as drawn there (her fingers as body_fingers draws
// them on the weapon at rest, the main hand's trigger finger on the trigger and off it) against the weapon: why 5 when
// any of it lies less than 0.2 mm out of it; the score weighs her palm's skin off it. Nothing before her hand is taken.
// `any`: measured at a place turned away too (the rig's records), its score left as it is.
void body_grip_mesh(int h, const Pose& pose, bool main, GripFit& out, bool any = false);
// ... her hand as drawn, taken once for each hand (its vertices with their bones, in its grip space: body_grip_mesh, and
// her fingers closing on the weapon to their own skin)
void body_hand_skin(int h, const HandDrawn& d);
bool body_hand_skin_ready(int h);
void body_hand_skin_forget(int h);  // session 38: another model of her drawn (a costume): taken again
// The trigger finger's curl that lays its pad on the trigger, hand h drawn at `pose` (-1: it cannot reach it); err: how
// far the pad lies from it there (metres); spread: how far the finger is spread sideways for it (degrees, session 31).
float body_trigger_curl(int h, const Pose& pose, const GripTrigger& trig, float* err = nullptr, float* spread = nullptr);
// Session 31: the trigger finger's curl off the trigger (beside the frame, else lifted off the guard), -1: none clear;
// unspread first, then at `prefer` (its spread on the trigger); spread: the one taken.
float body_trigger_rest(int h, const Pose& pose, float prefer = 0.0f, float* spread = nullptr);
GripTrigger weapon_trigger();  // the gun in the main hand's trigger this frame (on false: none, or no gun)
// Session 31 (owner message 151): the trigger seen pulled. Its blade turned about its pin by `pull` (0 at rest .. 1 all
// the way); how far it is turned as drawn (degrees: as far as her trigger finger, drawn, has pushed it; 0 in the
// third-person view); its faces' turn for the trigger's pass of the gun drawn (nv, np: its signature), a row-major 3x4
// in the held bone's model units (false: identity, the gun in her hand not drawn or its trigger at rest).
GripTrigger weapon_trigger_at(float pull);
float weapon_trigger_turn();
bool weapon_trigger_place(uint32_t nv, uint32_t np, float m[12]);
// Session 31: the trigger finger's curls with the trigger pulled 0, 1/4, 1/2, 3/4 and all the way, its pad kept on the
// blade turned back (spread sp; out[0] = ct, its curl on the trigger at rest); false where the pad loses the blade along
// the pull (the curls from there then rise 0.1 over the pull). How far the trigger is pushed (0..1) by hand h's trigger
// finger as drawn this frame (0: off it, or not the main hand on a gun).
bool body_trigger_pull_curls(int h, const Pose& pose, float ct, float sp, float out[5]);
float body_trigger_shown(int h);
bool grip_fit_mode_on();      // 0.1.8's fitted hands (SH3_GRIP_FIT=0 on the rig: 0.1.7's, for comparisons)
void body_grip_report(int h, const Pose& pose, char* out, int size,
                      bool fit_thumb = true);  // the rig's record of a hand's place (the fit; session 58: fit_thumb)
Vec3 body_finger_joint(int h, const Pose& pose, int f, float c, int j);  // finger f's joint j (0 root .. 3 tip), tracking
// 0.1.8 (owner messages 146-148): each weapon's own shape from its mesh as drawn in the hand (sh3vr_shape.cpp): its faces
// taken once (model units of the held bone, wound outward; `sig` the weapon's draw, of `sigs`), made into a signed
// distance field on a thread of its own; her fingers, palm and knuckles stop on it (weapon_clearance).
int shape_wanted(int profile);  // the frames in the hand its faces wait for (0: none wanted; session 56: 1 the first
                                // take, 36 the one that checks it)
void shape_add(int profile, int sig, int sigs, uint32_t key, const float* tri9, int ntris);
int shape_frame(const char* const* names);  // each frame: a shape whose faces are all taken starts building; the
                                            // profile whose field just became ready (-1 none)
bool shape_ready(int profile);
int shape_generation();  // session 56: how many weapons' fields have become ready (one replacing another too)
void shape_hand_frames(int frames);  // session 56: the frames the weapon has been in her hand (place_weapon)
bool shape_withheld();               // session 56, the rig (SH3_SHAPE_WITHHOLD=N): its shape read as not built now
void shape_truth(bool on);           // session 56, the rig: read the weapon's shape though withheld (the log's measure)
float shape_point(int profile, Vec3 p);            // model units: its signed distance (negative: inside); 1e9 not ready
float shape_segment(int profile, Vec3 a, Vec3 b);  // ... the least along a segment
// Hand h's palm and fingers as drawn (tracking capsules, metres): the other hand's fingers stop on them.
int body_hand_capsules(int h, Vec3* a, Vec3* b, float* r, int max);
// session 38: hand h's skin as drawn, posed where it is drawn now (tracking, metres), and its box; 0 before it is taken
int body_hand_skin_points(int h, const Vec3** out, Vec3* lo, Vec3* hi);
// Hand h at `pose` against the weapon (and the main hand): how near her palm's skin comes to it (metres), and whether a
// knuckle or her palm is in it.
void body_palm_touch(int h, const Pose& pose, float& palm_clear, bool& inside);
// 0.1.10 (owner 172): her palm as drawn (world vertices on hand h's own bone, `of` such vertices before the palm's were
// picked, with its bones as drawn), kept in its grip space for the grips' fit (body_grip_fit); once per hand
void body_palm_skin(int h, const Vec3* world, int n, int of, Vec3 wrist, const Vec3 knuckle[4], const Vec3 thumb[3]);
bool body_palm_skin_ready(int h);
// ... its nearest to the weapon with hand h at `pose` (metres, below 0 in it; 1e9 before it is taken), and the way out
// of her palm's back in tracking space (`back`, unit)
float body_palm_skin_clear(int h, const Pose& pose, Vec3* back = nullptr);
// A hand's pose (OpenXR's grip pose, tracking) round a grip: its fist's centre at `at`, its rod (little finger to
// thumb) along `rod`, its palm facing `palm` (unit).
Pose hand_pose_round(int hand, Vec3 at, Vec3 rod, Vec3 palm);
// The rotation whose columns are the unit axes x, y, z (a right-handed frame).
Quat quat_from_axes(Vec3 x, Vec3 y, Vec3 z);
// LIST 49: her watch on the back of hand h's wrist (sh3vr_body.cpp; grip space, from her forearm as drawn): its
// middle, along her forearm to the hand, out of the back of the wrist.
bool watch_place(int h, Vec3& at, Vec3& along, Vec3& back);  // false until her forearm is first known
// The rest of combat_frame once the hands are posed (sh3vr_body.cpp: the fingers on the weapon and the parts).
void body_fingers();
// One of hand h's fingertips at curl c, in its grip space (metres).
bool hand_finger_tip(int h, int f, float c, Vec3& tip);
bool body_light_place(int h, Vec3& centre, Vec3& lens);  // the flashlight box's middle and where its beam leaves
                                                         // (the lens' clear part) in hand h's grip space
// The weapon against the world (its probes, sh3vr_body.cpp): the free part of its line (1: free).
float weapon_wall_free();
const char* weapon_wall_line();  // 0.1.7: what the weapon's line probes said when its last contact started
int combat_flashlight_place(float* pos, float* dir, float* pos2, float* dir2);
int combat_flashlight_bone(float m[16]);
int combat_light_hand();  // the hand holding the flashlight, -1 on her chest
bool combat_light_held();  // the beam leaves a hand's flashlight this frame (else her chest's, or the game's)
void combat_flashlight_level(float level);  // the light's level this frame (0 off .. 1 on; sh3.c, 0x457AC0)
bool combat_beam(Vec3& pos, Vec3& dir, float& level);  // the beam as last placed (world) while the light is on
int body_light(float vsc[96][4], int pal_count, Sh3VrBeam* beam);  // her own draw lit by her flashlight (sh3vr_ik.cpp)
bool last_draw_was_weapon();
int combat_melee_volume(int weapon_slot, Sh3VrHit* hit);
int combat_extra_hit(Sh3VrHit* out);
int combat_test_sweep(const float* pg, const float* pt, const float* cg, const float* ct, float radius);
void combat_melee_landed(const float way[3], const float point[3], uint32_t character, int battle_id);
float combat_hit_given(uint32_t character, const float way[3], const float point[3], float damage, int reaction);
// LIST 50: what a monster's hit on her keeps of its damage (0..1) as her raised weapon or arm guards it (world: the
// hit's point and way, the attacker's place if has_from).
float combat_block(const float at[3], const float way[3], const float from[3], int has_from, float damage, int kind);
void combat_actions(Sh3VrActions* out);
void combat_shot();

// ---------------------------------------------------------------- manual reload (sh3vr_reload.cpp, LIST 46)

void reload_frame();                    // combat_frame, after the weapon is known, before the holsters
bool reload_pouch_on();                 // the ammo pouch (sh3vr_combat.cpp's kAmmo) gives the off hand a part now
bool reload_take_from_pouch(int hand);  // the off hand closed at the ammo pouch: true when the reload took the grip
bool reload_needs_part();               // 0.1.18: the magazine (battery) is out, a new one wanted (Grab magazines anywhere)
bool reload_owns_hand(int hand);        // a part held or the slide worked: no two-hand grip, no grabbing with it
bool reload_blocks_fire();              // the magazine out, or the slide / pump still to work
bool reload_blocks_game();              // sh3vr_block_game_reload
void reload_game_event(int weapon, int event_index);
bool reload_fingers(int hand, float out[5]);  // the off hand's shape round a magazine, a shell, the slide
void reload_actions(Sh3VrActions* out);
unsigned reload_hint_texture(int& w, int& h, int& box_w);  // the hint (top row first; its box box_w wide, centred), 0 none shown
void reload_shot();                     // Heather fired: the handgun's slide cycles
float reload_part_back(int item);       // how far the gun's slide, knob or pump is back now (m)
float reload_pump_back();               // the shotgun's pump drawn back by the other hand (m), 0 none
bool reload_second_is_pump();            // the gun in hand is worked by a pump (its second grip is the pump)
bool reload_magazine_out(int item);     // the gun's magazine is out of it (dropped, the new one not yet seated)
int reload_held_part(int hand);         // the part (PartKind) the hand holds, -1 none
// The other hand on the slide or the cocking knob: where it is shown (it stays on the part as the part moves).
bool reload_hand_spot(int hand, Pose& shown);
void reload_crash_info(FILE* f);

// ---------------------------------------------------------------- hints (sh3vr_tips.cpp, owner messages 143, 144)

enum TipKind { kTipStart, kTipFlashlight, kTipUse, kTipItem, kTipHeld, kTipGun, kTipMelee, kTipHealth, kTipPuzzle, kTipDoor,
               kTipLadder,  // 0.1.12 (the ladder report): on a ladder, the stick climbs
               kTipCount };
void tip_event(int kind);       // something a hint is about came up (a grab: kTipHeld; within reach: kTipUse, kTipItem)
void tip_moment_over(int kind); // ... and is over (she is free): its line ends, its waiting lines go
bool tip_wants_use();           // sh3.c asks whether to look for a door or an item within reach this frame
void tips_frame();              // each frame, after combat_frame: what starts a hint, the line up now
const char* tip_text();         // the line for the hint label now (reload_hint_texture, when no reload step is due), or null
bool hint_label_up();           // the hint label is up in full showing a first-time hint (sh3vr.cpp ui)
bool tip_on_screen();           // 0.1.9 (owner 168): the puzzles' hint is on the game's screen now (the label at its top)
bool game_screen_up();          // 0.1.9: a game screen to choose on is up, pointer on or not (sh3vr.cpp update_pointer)
extern bool hint_is_tip;        // the hint label drawn this frame is a first-time hint (sh3vr_reload.cpp)
bool tip_reload_due(int gun_item);   // the reload's steps still to show for this gun (its item: 9 stun gun ... 12)
void tip_reload_done(int gun_item);  // ... a reload of it done with them: not again
void tip_reset_all();                // the VR menu's "Show every hint again"
void tip_lines(std::vector<std::string>& out);  // every hint, for the VR menu's Hints page (the options as they are)
void tips_crash_info(FILE* f);

// ---------------------------------------------------------------- the weapon's passes, the parts (sh3vr_parts.cpp)

enum PartKind { kPartNone = -1, kPartHandgunMag = 0, kPartSmgMag, kPartShell, kPartBattery, kPartCount };
// A pass's placement: 0 the gun's own palette; 1 every palette bone times `m` (model units: a moving part); 2 every
// bone `m` (world: VR's own mesh); 3 as 1, the trigger turned about its pin (session 31). m: a row-major 3x4.
struct PassPlace {
    int kind = 0;
    float m[12]{};
};
int parts_passes(uint32_t nv, uint32_t np, const uint8_t* verts48, const uint16_t* tris, int ntris, Sh3VrWeaponPass* out,
                 int max);
void parts_set_pass(int pass);
int parts_pass();                      // the pass being drawn (0: the gun's body)
bool parts_pass_place(int pass, PassPlace& out);
// The part a hand holds as capsules in that hand's grip space (metres): her fingers close on it.
struct PartCaps {
    int n = 0;
    Vec3 a[3], b[3];
    float r[3]{};
};
bool parts_hand_caps(int hand, PartCaps& out);
bool parts_held_tip(int hand, Vec3& tip, Vec3& axis);  // tracking: the end that goes into the gun, and its way
bool parts_held_ends(int hand, Vec3& bottom, Vec3& top, Vec3& front);  // tracking: its ends and its front's way
bool parts_in_hand(int hand, int kind, Vec3& c, Quat& q);  // the part's frame in the hand's grip space (m)
float parts_top(int kind);             // its top's local y (model units)
float parts_length(int kind);          // bottom to top (m)
void parts_drop(int kind, Vec3 bottom, Vec3 axis, Vec3 front, Vec3 vel);  // tracking: a magazine falls from the gun
void parts_frame();
void parts_crash_info(FILE* f);

// ---------------------------------------------------------------- the hands' sounds (sh3vr_sounds.cpp)

enum HandSound {
    kSoundMagRelease = 0,   // the magazine let go from the gun
    kSoundPartTaken,        // a magazine, shell or battery taken from the pouch
    kSoundMagSeated,        // a magazine (battery) pushed home
    kSoundShellIn,          // a shell pushed into the tube
    kSoundSlideBack,        // the slide or the knob pulled back
    kSoundSlideForward,     // ... let go forward
    kSoundPumpBack,
    kSoundPumpForward,
    kSoundHolsterDraw,
    kSoundHolsterPut,
    kSoundPouch,            // the supplies pouch
    kSoundLightPocket,      // the flashlight's pocket
    kSoundTake,             // an item taken by hand
    kSoundDryClick,         // the trigger on a gun that cannot fire
    kSoundPartFloor,        // a dropped part hits the floor
    kSoundWeaponWall,       // a weapon knocked against a wall
    kSoundGrabWeapon,       // the other hand takes the weapon's second grip
    kSoundHandSurface,      // a hand laid on a wall, a table or the floor (session 8)
    kSoundStruggle,         // a shake of a controller counted toward breaking free of a hold (owner message 38)
    kSoundMenu,             // the VR menu opened (detail 1) or closed (0) (owner 80, session 16: held left menu button)
    kSoundUse,              // 0.1.7: the action button (or a hand) used something: a door, an item, a thing examined
    kSoundSwing,            // 0.1.18: a heavy weapon's swing through the air (no game attack plays its own then)
    kSoundCount
};
// A hand action's sound at a place (world), heard from there (session 9: mixed over the game's sound, src/win32/dsound.c
// ds_vr_play); `detail`: the part or weapon kind, or a speed (cm a second) for a touch; kSoundByGame + it when the
// game's own sound for it plays (the reload's): logged, not played twice.
constexpr int kSoundByGame = 1000;
void hand_sound(int what, Vec3 world, int detail = -1);
void sounds_frame();
void sounds_crash_info(FILE* f);
// Owner message 38 (sh3vr_combat.cpp): shake to break free. struggle_frame once a frame; struggle_presses from the game's
// struggle step (the presses it is given, 0..4); struggle_done after it (1: she is free; the buttons the game counted).
void struggle_frame();
int struggle_presses(float left);
void struggle_done(int freed, int buttons);
void struggle_crash_info(FILE* f);
// 0.1.7 (owner message 128): the break-free bar's state (sh3vr.cpp show_hold_bar). `held` while she is held or down,
// `start` the game's time to get free as the hold began and `left` what is left of it, `presses` every press counted
// this hold (shakes given and buttons), `freed` the holds she got free from and `holds` all holds so far.
struct StruggleBar {
    bool held = false;
    float start = 0, left = 0;
    int presses = 0, freed = 0, holds = 0;
};
StruggleBar struggle_bar();

// ---------------------------------------------------------------- the VR menu (sh3vr_menu.cpp)

void menu_open(const char* why);
void menu_close();
// One frame of the controllers while the menu is up (the game gets none of them meanwhile).
void menu_update(const Controls& c, bool point_valid, float u, float v, bool press);
// The menu's picture (panel-sized, RGBA), redrawn when it changed; 0 while closed.
unsigned menu_texture();

}  // namespace sh3q

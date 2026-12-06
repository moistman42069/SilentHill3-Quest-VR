// SPDX-License-Identifier: GPL-3.0-or-later
// SH3 Quest VR: Heather's whole body in first person, on her own 73 bones (LIST 19, 41, 42, 43; footsteps for 44).
//
// The game poses a skinned model's bones into one array before drawing it (0x45EC00 fills [0x6B4540] with each bone's
// skeleton matrix times the model's world matrix: a D3D row-vector 4x4 a bone, rows 0-2 its axes in the world, row 3
// its origin; docs/GAME_FACTS.md, Bones). src/game/sh3.c hands that array here between the game's pose and anything
// that reads it (0x45EC90's blends, the parts' palettes), so her parts, her shadow and any reflection show one body.
// Each frame in first person, on a copy of the game's pose:
//
//   1. lean: her spine (bone 2 and all above it) turned so her neck goes to the player's neck (rig.h neck_of: the eyes
//      15 cm ahead of it, so looking down never takes the eyes into her; 35 degrees at most,
//      eased; not while she walks);
//   2. crouch: what the player's neck is lower than hers lowers her whole body (0.55 m at most, eased, a 2 cm dead zone,
//      never raised; not seated); a controller past her arm's reach bends her at the waist toward it (20 degrees at
//      most standing, 85 deeply crouched; the least that brings the shoulder within reach; not walking);
//   3. her head and neck turned as the headset (40% neck, 60% head, 70 degrees at most): her shadow and mirrors;
//   4. legs: each hip -> knee -> ankle solved to its foot's target, the knee to the side the animation bends it, the
//      foot turned back to its target. Standing, the feet stay planted in the world and step (0.25 s, a 5 cm lift, one
//      at a time) once the body has turned or moved 12 cm / 25 degrees from them; walking, the animation's feet;
//   5. arms (Jak's, refined): the collar lifts the shoulder with a raised hand and reaches with a far one (6 cm at
//      most); shoulder -> elbow -> wrist solved to her hand's place, the elbow toward where the controller's forearm
//      points (eased in her chest's axes), the arm never stretched (kArmStretch 1, session 45); past its reach her
//      hand stays at the arm's end, turned as the controller (no ghost there: owner message 45, the ghost only for a
//      hand pushed into a surface);
//      the hand's twist shared half with the forearm's twist bone;
//   6. hands: her own hand turned as the controller is (her wrist-to-knuckles and palm on the grip's), her middle
//      knuckle at the grip's middle knuckle; each finger's three joints closed by the curls the controls ask, stopped by
//      the world (sh3vr_body.cpp), on the joints and lengths of her own fingers (her model's rest pose; the probes use
//      the same shapes);
//   7. the fades (Jak's): her trunk when the eyes are inside it or her chest bone comes within 21 cm of them (looking
//      down far; 55 degrees keeps her whole), or the
//      game holds her turned over (knocked down, grabbed), a leg when its knee or ankle comes to the eyes
//      or above its hip: out in 0.08 s, held 0.35 s, back in 0.28 s, dithered in the draw (d3d8_shader.c through
//      body_cut); her head alone (her hair) fades whole; what is left of her 7-16 cm from the eyes fades too; her
//      hands never.
//
// The finger-skinned hands are her model's own (groups 3 and 4, shown in scenes): sh3.c's part draw (0x45ED40) shows
// them in first person in place of the rigid hands play swaps in. A hand pushed through a wall stays at the wall
// (sh3vr_body.cpp's probes) and a faint ghost of her own hand shows where the controller is (a hand past her reach
// stays on her arm with no ghost: owner message 45, session 11); the ghost is
// a second solve on a copy (ghost_bones), drawn by sh3.c as a second pass of that hand alone.

#include "sh3vr_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace sh3q {

int arms_ik_frame = -1;
Vec3 heather_head;
int heather_head_frame = -1;
Vec3 game_head;          // LIST 48: her head as the game posed it (no VR turn or IK), world
int game_head_frame = -1;
Vec3 game_head_fwd{0.0f, 0.0f, 1.0f};  // 0.1.5: where her face points as the game posed her head (world, unit) ...
int game_head_fwd_frame = -1;           // ... in this frame (-1: not known, her rest pose not read yet)
HerHand her_hands[2];
float index_spread[2];  // session 31: the trigger finger's sideways spread as drawn (degrees; body_fingers)
float thumb_spread[2];  // session 31: the thumb's sideways swing at its root as drawn (degrees; body_fingers)
float thumb_lane[2];    // session 43: its middle and last joints' bend turned across the palm (0 .. 1; body_fingers)
Vec3 thumb_joint_axis(Vec3 bend, Vec3 across, int j, float lane) {
    const float b = std::clamp(lane, 0.0f, 1.0f) * kThumbAcross[std::clamp(j, 0, 2)];
    if (b <= 0.0f) return bend;
    const Vec3 a = bend * (1.0f - b) + across * b;
    return length(a) > 1e-4f ? normalized(a) : bend;
}
float finger_joint_off[2][5][3];  // session 36: each joint's curl over its finger's as drawn (body_fingers' wrap)
ThumbPose thumb_pose[2];  // session 57c: the thumb's joints as drawn (sh3vr_internal.h ThumbPose)
bool thumb_posed[2];
void thumb_chain(const ThumbPose& t, Vec3 L, Vec3 N, Vec3 T, Quat q[3]) {
    auto about = [](Vec3 a, float deg) {
        const float half = deg * kPi / 360.0f, s = std::sin(half);
        return Quat{a.x * s, a.y * s, a.z * s, std::cos(half)};
    };
    // (each turn about an axis at rest, taken after the turns before it: the same turn about that axis as they carry it)
    q[0] = about(L, t.abd) * about(N, t.flex) * about(T, t.twist);
    q[1] = q[0] * about(N, t.mcp_flex) * about(L, t.mcp_abd);
    q[2] = q[1] * about(N, t.ip_flex) * about(L, t.ip_abd);
}
ThumbPose thumb_pose_clamp(const ThumbPose& t) {
    // Kapandji's and the hand-surgery ranges, a little inside them (degrees): the CMC's palmar abduction to 50 and
    // flexion across the palm to 50, its pronation to 40 (opposition) and supination to 15; the MCP flexed to 65,
    // hyperextended 10 at most, 20 either side; the IP flexed to 80, hyperextended 10 at most. ip_abd is the free hand's
    // one-axis curl alone (thumb_pose_of_curl), as before.
    ThumbPose c = t;
    c.abd = std::clamp(t.abd, -30.0f, 50.0f);
    c.flex = std::clamp(t.flex, -30.0f, 50.0f);
    c.twist = std::clamp(t.twist, -15.0f, 40.0f);
    c.mcp_flex = std::clamp(t.mcp_flex, -10.0f, 65.0f);
    c.mcp_abd = std::clamp(t.mcp_abd, -20.0f, 30.0f);
    c.ip_flex = std::clamp(t.ip_flex, -10.0f, 80.0f);
    c.ip_abd = std::clamp(t.ip_abd, -30.0f, 65.0f);
    return c;
}

namespace {

constexpr int kN = 73;
constexpr int kUpperRoot = 0, kPelvis = 1, kSpine = 2, kChest = 4, kNeck = 6, kHead = 9;
// How much longer than her bones an arm may grow before her hand falls short of the controller (her hand then stays
// at the arm's end; the weapon is pulled back to it, sh3vr_combat.cpp main_pull and reach_pull). Session 43 (owner
// 207's brief: "no arbitrary arm stretching"; the pipeline review's D2): 1.04, was 1.12 (Jak's): a 12% longer arm
// pulled her skin apart at her shoulder and elbow by up to 7 cm in all; 4% (about 2 cm) took up where the player's
// shoulder is guessed. Session 45 (the review: a smaller stretch is still one): 1, none. Her collar's reach (up to
// 6 cm, collar_off) is the body's own way to reach further; a hand past that is out of her reach, and is told as such
// (st.beyond: the log's "past her arm's reach" line, counted by tools/ik_check.py), never met by a longer arm.
constexpr float kArmStretch = 1.0f;
constexpr float kU = kUnitsPerMetre;
const float kJointDeg[3] = {80.0f, 95.0f, 65.0f};   // a finger's three joints at a full fist
const float kThumbDeg[3] = {25.0f, 40.0f, 35.0f};

// ---------------------------------------------------------------- bones (D3D row-vector: rows = axes, o = origin)

struct Bone {
    Vec3 r[3];
    Vec3 o;
};

Bone load(const float* m) {
    return {{{m[0], m[1], m[2]}, {m[4], m[5], m[6]}, {m[8], m[9], m[10]}}, {m[12], m[13], m[14]}};
}
// A matrix stored the other way round (columns as rows; the origin in the fourth column).
Bone load_transposed(const float* m) {
    return {{{m[0], m[4], m[8]}, {m[1], m[5], m[9]}, {m[2], m[6], m[10]}}, {m[3], m[7], m[11]}};
}
void store(float* m, const Bone& b) {
    for (int i = 0; i < 3; i++) m[i * 4] = b.r[i].x, m[i * 4 + 1] = b.r[i].y, m[i * 4 + 2] = b.r[i].z, m[i * 4 + 3] = 0;
    m[12] = b.o.x, m[13] = b.o.y, m[14] = b.o.z, m[15] = 1;
}
Vec3 apply_dir(const Bone& b, Vec3 l) { return b.r[0] * l.x + b.r[1] * l.y + b.r[2] * l.z; }
Vec3 apply(const Bone& b, Vec3 l) { return apply_dir(b, l) + b.o; }
Vec3 local_dir(const Bone& b, Vec3 w) { return {dot(w, b.r[0]), dot(w, b.r[1]), dot(w, b.r[2])}; }
// rel * parent: a bone given in its parent's axes, in the world.
Bone compose(const Bone& rel, const Bone& parent) {
    return {{apply_dir(parent, rel.r[0]), apply_dir(parent, rel.r[1]), apply_dir(parent, rel.r[2])}, apply(parent, rel.o)};
}
// child * inverse(parent), for an orthonormal parent: the child in its parent's axes.
Bone relative(const Bone& child, const Bone& parent) {
    return {{local_dir(parent, child.r[0]), local_dir(parent, child.r[1]), local_dir(parent, child.r[2])},
            local_dir(parent, child.o - parent.o)};
}
Bone rigid_inverse(const Bone& b) {
    Bone r;
    r.r[0] = {b.r[0].x, b.r[1].x, b.r[2].x};
    r.r[1] = {b.r[0].y, b.r[1].y, b.r[2].y};
    r.r[2] = {b.r[0].z, b.r[1].z, b.r[2].z};
    r.o = Vec3{dot(b.o, b.r[0]), dot(b.o, b.r[1]), dot(b.o, b.r[2])} * -1.0f;
    return r;
}
const Bone kIdentity{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {0, 0, 0}};

// ---------------------------------------------------------------- turns

Quat qnorm(Quat q) {
    const float n = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return n > 1e-9f ? Quat{q.x / n, q.y / n, q.z / n, q.w / n} : Quat{};
}
Quat axis_angle(Vec3 axis, float a) {
    axis = normalized(axis);
    const float s = std::sin(a * 0.5f);
    return {axis.x * s, axis.y * s, axis.z * s, std::cos(a * 0.5f)};
}
float quat_angle(Quat q) { return 2.0f * std::acos(std::clamp(std::fabs(q.w), 0.0f, 1.0f)); }
Quat slerp(Quat a, Quat b, float t) {
    float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (d < 0) b = {-b.x, -b.y, -b.z, -b.w}, d = -d;
    if (d > 0.9995f) return qnorm({a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t});
    const float th = std::acos(d), s = std::sin(th);
    const float wa = std::sin((1 - t) * th) / s, wb = std::sin(t * th) / s;
    return {a.x * wa + b.x * wb, a.y * wa + b.y * wb, a.z * wa + b.z * wb, a.w * wa + b.w * wb};
}
Quat limit_turn(Quat q, float max_angle) {
    const float a = quat_angle(q);
    return a > max_angle && a > 1e-6f ? slerp(Quat{}, q, max_angle / a) : q;
}
// The shortest turn taking direction a onto b.
Quat arc(Vec3 a, Vec3 b) {
    a = normalized(a);
    b = normalized(b);
    const float d = dot(a, b);
    if (d < -0.9999f) {
        Vec3 axis = cross(a, Vec3{1, 0, 0});
        if (length(axis) < 1e-3f) axis = cross(a, Vec3{0, 1, 0});
        axis = normalized(axis);
        return Quat{axis.x, axis.y, axis.z, 0.0f};
    }
    const Vec3 c = cross(a, b);
    return qnorm(Quat{c.x, c.y, c.z, 1.0f + d});
}
// The turn whose matrix has columns x, y, z (orthonormal).
Quat quat_of_columns(Vec3 x, Vec3 y, Vec3 z) {
    const float m00 = x.x, m01 = y.x, m02 = z.x, m10 = x.y, m11 = y.y, m12 = z.y, m20 = x.z, m21 = y.z, m22 = z.z;
    const float tr = m00 + m11 + m22;
    Quat q;
    if (tr > 0) {
        const float s = std::sqrt(tr + 1.0f) * 2.0f;
        q = {(m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s, 0.25f * s};
    } else if (m00 > m11 && m00 > m22) {
        const float s = std::sqrt(1.0f + m00 - m11 - m22) * 2.0f;
        q = {0.25f * s, (m01 + m10) / s, (m02 + m20) / s, (m21 - m12) / s};
    } else if (m11 > m22) {
        const float s = std::sqrt(1.0f + m11 - m00 - m22) * 2.0f;
        q = {(m01 + m10) / s, 0.25f * s, (m12 + m21) / s, (m02 - m20) / s};
    } else {
        const float s = std::sqrt(1.0f + m22 - m00 - m11) * 2.0f;
        q = {(m02 + m20) / s, (m12 + m21) / s, 0.25f * s, (m10 - m01) / s};
    }
    return qnorm(q);
}
Quat quat_of(const Bone& b) { return quat_of_columns(normalized(b.r[0]), normalized(b.r[1]), normalized(b.r[2])); }
void set_turn(Bone& b, Quat q) {
    b.r[0] = rotate(q, {1, 0, 0});
    b.r[1] = rotate(q, {0, 1, 0});
    b.r[2] = rotate(q, {0, 0, 1});
}
// A frame from its forward and up (the same construction on both sides of a comparison).
Quat frame_quat(Vec3 fwd, Vec3 up) {
    const Vec3 z = normalized(fwd);
    Vec3 x = normalized(cross(up, z));
    if (length(x) < 0.5f) x = normalized(cross(Vec3{0, 0, 1}, z));
    const Vec3 y = cross(z, x);
    return quat_of_columns(x, y, z);
}
float ease(float rate) { return 1.0f - std::exp(-rate * frame_dt()); }
float smooth01(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// ---------------------------------------------------------------- her skeleton (checked once a model)

enum PartClass : uint8_t { kTrunkC = 0, kHeadC, kLegLeftC, kLegRightC, kArmC, kHandC, kFingerC };

struct Skel {
    const float* rest_from = nullptr;  // the rest matrices it was read from (a new model: looked at again)
    int state = -1;                    // -1 not looked at, 0 not usable (logged), 1 ready
    bool fingers = false;              // her finger chains and rest pose read: her own hands can be shown
    int parent[kN];
    uint8_t sub[kN][kN];               // sub[top][b]: b is top or one of its descendants
    int collar[2], shoulder[2], elbow[2], forearm[2], twin[2], hand[2];  // [kLeft], [kRight]
    int hip[2], knee[2], ankle[2];
    int finger[2][5][3];               // each hand's thumb, index, middle, ring, pinky: base, middle, last joint
    Bone rel[kN];                      // each bone in its parent's axes at rest
    // Her hand in its own bone's axes: wrist to knuckles, out of the palm, their cross; her middle knuckle; each finger's
    // joints and tip at rest, and the way each one closes.
    Vec3 along[2], palm[2], across[2], knuckle[2];
    Vec3 joint[2][5][4];
    Vec3 bend[2][5];
    Vec3 thumb_n[2];                   // session 43: the thumb's bend across the palm (thumb_joint_axis), its axes
    Vec3 thumb_t[2];                   // session 57c: its metacarpal's line, signed for pronation (ThumbPose::twist)
    // 0.1.12 (owners 216-217, VRArmIK's arm): her chest's right and up in the chest bone's own axes, from her rest pose
    // (the line between her shoulders; her pelvis to her neck): the arm's axes each frame (chest_axes)
    Vec3 chest_r, chest_u;
    bool chest_known = false;
    // Session 59 (hinge_dir): the other upper arm's axes, mirrored across her body (the plane square to the line
    // between her shoulders) and turned over as an axis is (a cross of two lines), in arm h's upper arm's axes, at rest
    Vec3 arm_mirror[2][3];
    bool arm_mirror_known = false;
    uint8_t cls[kN];
    const char* rest_kind = "";
} sk;

struct Arm {
    int collar, shoulder, elbow, forearm, twin, hand;
};
const Arm kArmA{11, 26, 34, 37, 40, 39}, kArmB{15, 32, 36, 38, 42, 41};  // A her left, B her right (checked below)
struct Leg {
    int hip, knee, twin, ankle;
};
const Leg kLegA{3, 7, 10, 21}, kLegB{5, 8, 14, 27};

bool chain_ok(const int8_t* p) {
    for (const Arm& a : {kArmA, kArmB})
        if (p[a.collar] != kChest || p[a.shoulder] != a.collar || p[a.elbow] != a.shoulder || p[a.forearm] != a.elbow ||
            p[a.hand] != a.forearm || p[a.twin] != a.forearm)
            return false;
    for (const Leg& l : {kLegA, kLegB})
        if (p[l.hip] != kPelvis || p[l.knee] != l.hip || p[l.twin] != l.knee || p[l.ankle] != l.twin) return false;
    return p[kSpine] == kUpperRoot && p[kChest] == kSpine && p[kNeck] == kChest && p[kHead] == kNeck;
}

Vec3 her_right(float yaw) { return {std::cos(yaw), 0.0f, -std::sin(yaw)}; }
Vec3 her_forward(float yaw) { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }

// The rest pose: which way round the model keeps it (in each bone's parent's axes, in the model's space, or the model
// space's inverse; rows or columns), told by how well each reading gives the bone offsets the game's own animated
// arms, legs and spine show (a bone's place in its parent's axes does not change with the pose).
void read_rest(const float* rest, const Bone* anim) {
    static const int kTest[][2] = {{34, 26}, {37, 34}, {39, 37}, {36, 32}, {38, 36}, {41, 38}, {7, 3},
                                   {21, 10}, {8, 5},   {27, 14}, {4, 2},   {6, 4},   {9, 6}};
    static const char* const kKinds[6] = {"each bone in its parent's axes", "the model's space", "the model's space inverted",
                                          "each bone in its parent's axes (columns)", "the model's space (columns)",
                                          "the model's space inverted (columns)"};
    float best_err = 1e30f;
    int best = 0;
    static Bone cand[kN];
    for (int k = 0; k < 6; k++) {
        for (int b = 0; b < kN; b++) {
            const Bone m = k >= 3 ? load_transposed(rest + 16 * b) : load(rest + 16 * b);
            const int p = sk.parent[b];
            if (k % 3 == 0 || p < 0) cand[b] = k % 3 == 2 ? rigid_inverse(m) : m;
            else if (k % 3 == 1) cand[b] = relative(m, k >= 3 ? load_transposed(rest + 16 * p) : load(rest + 16 * p));
            else cand[b] = relative(rigid_inverse(m), rigid_inverse(k >= 3 ? load_transposed(rest + 16 * p) : load(rest + 16 * p)));
        }
        float err = 0;
        for (const auto& t : kTest) err += length(cand[t[0]].o - relative(anim[t[0]], anim[t[1]]).o);
        err /= (float)(sizeof kTest / sizeof *kTest);
        rt_log("VR body: rest pose read as %s: bone offsets %.2f units off the game's animation on average", kKinds[k],
               err);
        if (err < best_err) best_err = err, best = k;
    }
    for (int b = 0; b < kN; b++) {
        const Bone m = best >= 3 ? load_transposed(rest + 16 * b) : load(rest + 16 * b);
        const int p = sk.parent[b];
        if (best % 3 == 0 || p < 0) sk.rel[b] = best % 3 == 2 ? rigid_inverse(m) : m;
        else if (best % 3 == 1) sk.rel[b] = relative(m, best >= 3 ? load_transposed(rest + 16 * p) : load(rest + 16 * p));
        else sk.rel[b] = relative(rigid_inverse(m), rigid_inverse(best >= 3 ? load_transposed(rest + 16 * p) : load(rest + 16 * p)));
    }
    sk.rest_kind = kKinds[best];
    float worst_axis = 0;
    for (int b = 0; b < kN; b++)
        for (int i = 0; i < 3; i++) worst_axis = std::max(worst_axis, std::fabs(length(sk.rel[b].r[i]) - 1.0f));
    rt_log("VR body: the rest pose is %s (%.2f units off; axes within %.3f of unit length)%s", sk.rest_kind, best_err,
           worst_axis, best_err > 6.0f ? ": TOO FAR, her own fingers are not shown" : "");
    sk.fingers = best_err <= 6.0f && worst_axis < 0.05f;
}

// Her hands' fingers from the rest pose: the chains, which finger is which, her hand's own axes.
bool read_hand(int h) {
    const int hand = sk.hand[h];
    int bases[8], nb = 0;
    for (int b = 0; b < kN; b++)
        if (sk.parent[b] == hand && nb < 8) bases[nb++] = b;
    if (nb != 5) {
        rt_log("VR body: hand bone %d has %d children, not five fingers", hand, nb);
        return false;
    }
    struct F {
        int c[3];
        Vec3 p[4];
    } f[5];
    for (int i = 0; i < 5; i++) {
        f[i].c[0] = bases[i];
        for (int j = 1; j < 3; j++) {
            int child = -1, count = 0;
            for (int b = 0; b < kN; b++)
                if (sk.parent[b] == f[i].c[j - 1]) child = b, count++;
            if (count != 1) {
                rt_log("VR body: finger bone %d has %d children", f[i].c[j - 1], count);
                return false;
            }
            f[i].c[j] = child;
        }
        Bone w = compose(sk.rel[f[i].c[0]], kIdentity);
        f[i].p[0] = w.o;
        for (int j = 1; j < 3; j++) {
            w = compose(sk.rel[f[i].c[j]], w);
            f[i].p[j] = w.o;
        }
        f[i].p[3] = f[i].p[2] + (f[i].p[2] - f[i].p[1]) * 0.8f;  // the fingertip past the last joint
    }
    // The thumb's base is nearest the wrist. The other four go across the hand: each base's place sideways from the
    // line out to their knuckles (the along offsets differ more than the gaps between fingers: by plain distance her
    // ring finger came before the middle one, run vr20), the index finger's nearest the thumb's, then middle, ring,
    // pinky by their distance from the index finger's.
    int order[5], used = 0, thumb = 0;
    for (int i = 1; i < 5; i++)
        if (length(f[i].p[0]) < length(f[thumb].p[0])) thumb = i;
    order[used++] = thumb;
    Vec3 out{};
    for (int i = 0; i < 5; i++)
        if (i != thumb) out = out + f[i].p[0];
    out = normalized(out);
    auto side = [&](int i) { return f[i].p[0] - out * dot(f[i].p[0], out); };
    bool taken[5]{};
    taken[thumb] = true;
    int index = -1;
    for (int i = 0; i < 5; i++)
        if (!taken[i] && (index < 0 || length(side(i) - side(thumb)) < length(side(index) - side(thumb)))) index = i;
    taken[index] = true;
    order[used++] = index;
    for (int k = 2; k < 5; k++) {
        int pick = -1;
        for (int i = 0; i < 5; i++)
            if (!taken[i] && (pick < 0 || length(side(i) - side(index)) < length(side(pick) - side(index)))) pick = i;
        taken[pick] = true;
        order[used++] = pick;
    }
    for (int k = 0; k < 5; k++)
        for (int j = 0; j < 3; j++) sk.finger[h][k][j] = f[order[k]].c[j];
    const Vec3 along = normalized(f[order[kMiddle]].p[0]);
    const Vec3 p2i = f[order[kIndex]].p[0] - f[order[kPinky]].p[0];
    Vec3 palm = normalized(cross(along, p2i) * (h == kRight ? -1.0f : 1.0f));
    palm = normalized(palm - along * dot(palm, along));
    if (length(along) < 0.5f || length(palm) < 0.5f) {
        rt_log("VR body: hand %d's axes could not be found from its fingers", hand);
        return false;
    }
    sk.along[h] = along;
    sk.palm[h] = palm;
    sk.across[h] = cross(along, palm);
    sk.knuckle[h] = f[order[kMiddle]].p[0];
    for (int k = 0; k < 5; k++) {
        for (int j = 0; j < 4; j++) sk.joint[h][k][j] = f[order[k]].p[j];
        const Vec3 dir = normalized(f[order[k]].p[1] - f[order[k]].p[0]);
        Vec3 axis = normalized(cross(dir, palm));
        if (length(axis) < 0.5f) axis = sk.across[h];
        // Closing moves the finger toward the palm's side.
        if (dot(rotate(axis_angle(axis, 0.3f), dir), palm) < dot(dir, palm)) axis = axis * -1.0f;
        sk.bend[h][k] = axis;
    }
    // Session 43: the thumb's bend across the palm (thumb_joint_axis): about the axis across its own bend and its first
    // segment (its root's swing's, finger_points3), turned so that closing takes its tip toward her little finger.
    {
        const Vec3 d0 = normalized(sk.joint[h][kThumb][1] - sk.joint[h][kThumb][0]);
        Vec3 n = normalized(cross(sk.bend[h][kThumb], d0));
        if (length(n) < 0.5f) n = palm;
        const Vec3 tip = normalized(sk.joint[h][kThumb][3] - sk.joint[h][kThumb][1]);
        const Vec3 to_little = normalized(sk.joint[h][kPinky][0] - sk.joint[h][kIndex][0]);
        if (dot(rotate(axis_angle(n, 0.3f), tip), to_little) < dot(tip, to_little)) n = n * -1.0f;
        sk.thumb_n[h] = n;
        rt_log("VR body: %s hand's thumb bends across her palm about %.3f %.3f %.3f (its own bend %.3f %.3f %.3f, the "
               "palm's normal %.3f %.3f %.3f: %.0f degrees from it)", h == kLeft ? "left" : "right", n.x, n.y, n.z,
               sk.bend[h][kThumb].x, sk.bend[h][kThumb].y, sk.bend[h][kThumb].z, palm.x, palm.y, palm.z,
               std::acos(std::clamp(std::fabs(dot(n, palm)), 0.0f, 1.0f)) * 180.0f / kPi);
        // Session 57c: the metacarpal's line, signed so that a turn about it turns the pad (the way flexion about
        // thumb_n moves the tip) toward the palm's side (the way abduction about its bend moves it): pronation, the
        // opposition twist (ThumbPose::twist), on either hand
        const Vec3 L = sk.bend[h][kThumb];
        Vec3 T = d0;
        const Vec3 pad = normalized(cross(n, T)), side = normalized(cross(L, T));
        if (dot(cross(T, pad), side) < 0.0f) T = T * -1.0f;
        sk.thumb_t[h] = T;
        rt_log("VR body: %s hand's thumb: its opposition twist about %.3f %.3f %.3f (its pad %.3f %.3f %.3f turned toward "
               "the palm's side %.3f %.3f %.3f)", h == kLeft ? "left" : "right", T.x, T.y, T.z, pad.x, pad.y, pad.z,
               side.x, side.y, side.z);
    }
    static const char* const kNames[5] = {"thumb", "index", "middle", "ring", "pinky"};
    for (int k = 0; k < 5; k++)
        rt_log("VR body: %s hand's %s: bones %d %d %d, base %.1f %.1f %.1f, segments %.1f %.1f units",
               h == kLeft ? "left" : "right", kNames[k], sk.finger[h][k][0], sk.finger[h][k][1], sk.finger[h][k][2],
               sk.joint[h][k][0].x, sk.joint[h][k][0].y, sk.joint[h][k][0].z,
               length(sk.joint[h][k][1] - sk.joint[h][k][0]), length(sk.joint[h][k][2] - sk.joint[h][k][1]));
    rt_log("VR body: %s hand (bone %d): wrist to middle knuckle %.1f units (%.1f cm)", h == kLeft ? "left" : "right", hand,
           length(sk.knuckle[h]), length(sk.knuckle[h]) / kU * 100.0f);
    return true;
}

// Her finger shapes in each controller's grip space (metres, that hand's own: not mirrored), for the probes: her hand
// is placed so its axes are the grip's and its middle knuckle the grip's (sh3vr_body.cpp kFingers' middle knuckle).
Vec3 grip_knuckle(int h) { return {0.031f * (h == kLeft ? -1.0f : 1.0f), -0.048f, -0.008f}; }
Vec3 to_grip_dir(int h, Vec3 v) {
    const float mx = h == kLeft ? -1.0f : 1.0f;
    const float a = dot(v, sk.along[h]), p = dot(v, sk.palm[h]), c = dot(v, sk.across[h]);
    // along -Y, out of the palm -mx X, across their cross (0, 0, -mx)
    return Vec3{-mx * p, -a, -mx * c} * (1.0f / kU);
}
void fill_her_hand(int h) {
    HerHand& hh = her_hands[h];
    for (int f = 0; f < 5; f++) {
        FingerGeo& g = hh.f[f];
        g.knuckle = grip_knuckle(h) + to_grip_dir(h, sk.joint[h][f][0] - sk.knuckle[h]);
        for (int j = 0; j < 3; j++) g.seg[j] = to_grip_dir(h, sk.joint[h][f][j + 1] - sk.joint[h][f][j]);
        g.axis = normalized(to_grip_dir(h, sk.bend[h][f]));
        g.across = f == kThumb ? normalized(to_grip_dir(h, sk.thumb_n[h])) : g.axis;
        g.twist = f == kThumb ? normalized(to_grip_dir(h, sk.thumb_t[h])) : g.axis;
        for (int j = 0; j < 3; j++) g.joint[j] = (f == kThumb ? kThumbDeg[j] : kJointDeg[j]) * kPi / 180.0f;
        // For tools/grip_fit.py (her fingers on the weapons' grips, fitted offline): the finger in the grip space (m).
        rt_log("VR hand geometry: %s %d: knuckle %.4f %.4f %.4f seg %.4f %.4f %.4f | %.4f %.4f %.4f | %.4f %.4f %.4f "
               "axis %.4f %.4f %.4f", h == kLeft ? "left" : "right", f, g.knuckle.x, g.knuckle.y, g.knuckle.z,
               g.seg[0].x, g.seg[0].y, g.seg[0].z, g.seg[1].x, g.seg[1].y, g.seg[1].z, g.seg[2].x, g.seg[2].y,
               g.seg[2].z, g.axis.x, g.axis.y, g.axis.z);
    }
    rt_log("VR hand geometry: %s bone axes: along %.4f %.4f %.4f palm %.4f %.4f %.4f across %.4f %.4f %.4f knuckle "
           "%.2f %.2f %.2f (units)", h == kLeft ? "left" : "right", sk.along[h].x, sk.along[h].y, sk.along[h].z,
           sk.palm[h].x, sk.palm[h].y, sk.palm[h].z, sk.across[h].x, sk.across[h].y, sk.across[h].z, sk.knuckle[h].x,
           sk.knuckle[h].y, sk.knuckle[h].z);
    hh.valid = true;
}

bool setup(const int8_t* parents, const float* rest, const Bone* anim) {
    sk.rest_from = rest;
    sk.fingers = false;
    for (HerHand& hh : her_hands) hh.valid = false;
    int8_t p[kN];
    for (int b = 0; b < kN; b++) p[b] = parents[b], sk.parent[b] = parents[b];
    if (!chain_ok(p)) {
        rt_log("VR body: Heather's model has other bone chains than expected: her body keeps the game's pose");
        return false;
    }
    for (int t = 0; t < kN; t++)
        for (int b = 0; b < kN; b++) {
            int x = b, guard = 0;
            while (x >= 0 && x != t && guard++ < 64) x = sk.parent[x];
            sk.sub[t][b] = x == t;
        }
    // Which arm and leg is her left: by where the game's pose has them against her facing.
    const Vec3 right = her_right(game.yaw);
    const bool a_left = dot(anim[kArmA.hand].o - anim[kArmB.hand].o, right) < 0 ||
                        dot(anim[kArmA.shoulder].o - anim[kArmB.shoulder].o, right) < 0;
    const Arm& L = a_left ? kArmA : kArmB;
    const Arm& R = a_left ? kArmB : kArmA;
    sk.collar[kLeft] = L.collar, sk.shoulder[kLeft] = L.shoulder, sk.elbow[kLeft] = L.elbow;
    sk.forearm[kLeft] = L.forearm, sk.twin[kLeft] = L.twin, sk.hand[kLeft] = L.hand;
    sk.collar[kRight] = R.collar, sk.shoulder[kRight] = R.shoulder, sk.elbow[kRight] = R.elbow;
    sk.forearm[kRight] = R.forearm, sk.twin[kRight] = R.twin, sk.hand[kRight] = R.hand;
    const bool la_left = dot(anim[kLegA.hip].o - anim[kLegB.hip].o, right) < 0;
    const Leg& LL = la_left ? kLegA : kLegB;
    const Leg& RL = la_left ? kLegB : kLegA;
    sk.hip[kLeft] = LL.hip, sk.knee[kLeft] = LL.knee, sk.ankle[kLeft] = LL.ankle;
    sk.hip[kRight] = RL.hip, sk.knee[kRight] = RL.knee, sk.ankle[kRight] = RL.ankle;
    rt_log("VR body: Heather's model found (73 bones): left arm %d-%d-%d-%d hand %d, right arm %d-%d-%d-%d hand %d, left "
           "leg %d-%d-%d, right leg %d-%d-%d", L.collar, L.shoulder, L.elbow, L.forearm, L.hand, R.collar, R.shoulder,
           R.elbow, R.forearm, R.hand, LL.hip, LL.knee, LL.ankle, RL.hip, RL.knee, RL.ankle);
    // Each bone's part of her (the draws are matched to these: body_cut).
    for (int b = 0; b < kN; b++) {
        uint8_t c = kTrunkC;
        if (sk.sub[kHead][b]) c = kHeadC;
        else if (sk.sub[sk.hip[kLeft]][b]) c = kLegLeftC;
        else if (sk.sub[sk.hip[kRight]][b]) c = kLegRightC;
        else if (b == sk.hand[kLeft] || b == sk.hand[kRight]) c = kHandC;
        else if (sk.sub[sk.hand[kLeft]][b] || sk.sub[sk.hand[kRight]][b]) c = kFingerC;
        else if (sk.sub[sk.collar[kLeft]][b] || sk.sub[sk.collar[kRight]][b]) c = kArmC;
        sk.cls[b] = c;
    }
    if (rest) {
        read_rest(rest, anim);
        if (sk.fingers) sk.fingers = read_hand(kLeft) && read_hand(kRight);
        if (sk.fingers) {
            fill_her_hand(kLeft);
            fill_her_hand(kRight);
            // 0.1.12 (owners 216-217, VRArmIK's arm): her chest's right (her left shoulder to her right) and up (her
            // pelvis to her neck, square to that) in the chest bone's own axes, from her rest pose in the model's
            // space (each bone from its parent's, a parent's number below its children's)
            {
                static Bone W[kN];
                for (int b = 0; b < kN; b++) W[b] = sk.parent[b] < 0 ? sk.rel[b] : compose(sk.rel[b], W[sk.parent[b]]);
                const Vec3 r = W[sk.shoulder[kRight]].o - W[sk.shoulder[kLeft]].o;
                Vec3 u = W[kNeck].o - W[kPelvis].o;
                sk.chest_known = length(r) > 1.0f && length(u) > 1.0f;
                if (sk.chest_known) {
                    const Vec3 rn = normalized(r);
                    u = u - rn * dot(u, rn);
                    sk.chest_known = length(u) > 1.0f;
                    if (sk.chest_known) {
                        sk.chest_r = normalized(local_dir(W[kChest], rn));
                        sk.chest_u = normalized(local_dir(W[kChest], normalized(u)));
                    }
                }
                sk.arm_mirror_known = length(r) > 1.0f;
                if (sk.arm_mirror_known) {
                    const Vec3 n = normalized(r);
                    for (int h = 0; h < 2; h++)
                        for (int i = 0; i < 3; i++) {
                            const Vec3 d = W[sk.shoulder[1 - h]].r[i];
                            sk.arm_mirror[h][i] = local_dir(W[sk.shoulder[h]], (d - n * (2.0f * dot(n, d))) * -1.0f);
                        }
                    // (each mirrored back again should be itself: how far off, and how far her shoulders are off
                    // each other's mirror at rest, square to the line between them)
                    float back = 0.0f;
                    for (int i = 0; i < 3; i++) {
                        const Vec3 a = sk.arm_mirror[0][i];
                        const Vec3 b = sk.arm_mirror[1][0] * a.x + sk.arm_mirror[1][1] * a.y + sk.arm_mirror[1][2] * a.z;
                        back = std::max(back, length(b - Vec3{i == 0 ? 1.0f : 0.0f, i == 1 ? 1.0f : 0.0f, i == 2 ? 1.0f : 0.0f}));
                    }
                    rt_log("VR body: her upper arms' axes mirrored for a left-handed player's arms (hinge_dir, twist_mid): "
                           "the mirror mirrored back %.4f off; her left upper arm's axes, mirrored, in her right's: "
                           "%.3f %.3f %.3f / %.3f %.3f %.3f / %.3f %.3f %.3f", back, sk.arm_mirror[1][0].x,
                           sk.arm_mirror[1][0].y, sk.arm_mirror[1][0].z, sk.arm_mirror[1][1].x, sk.arm_mirror[1][1].y,
                           sk.arm_mirror[1][1].z, sk.arm_mirror[1][2].x, sk.arm_mirror[1][2].y, sk.arm_mirror[1][2].z);
                }
                rt_log("VR body: her chest's axes for the arms (VRArmIK's): %s; right %.3f %.3f %.3f, up %.3f %.3f %.3f in "
                       "the chest bone's axes (shoulders %.1f cm apart, pelvis to neck %.1f cm)",
                       sk.chest_known ? "read from her rest pose" : "not read: her facing is used", sk.chest_r.x,
                       sk.chest_r.y, sk.chest_r.z, sk.chest_u.x, sk.chest_u.y, sk.chest_u.z, length(r) / kU * 100.0f,
                       length(W[kNeck].o - W[kPelvis].o) / kU * 100.0f);
            }
            // session 14 (owner 60): her rest pose's arms (the forearm starts from it): how far each elbow is bent
            for (int h = 0; h < 2; h++) {
                const Bone e = sk.rel[sk.elbow[h]], f = compose(sk.rel[sk.forearm[h]], e);
                const Vec3 w = compose(sk.rel[sk.hand[h]], f).o, t = compose(sk.rel[sk.twin[h]], f).o;
                const Vec3 up = normalized(e.o), fo = normalized(w - e.o);
                rt_log("VR body: her %s arm at rest: elbow bent %.1f degrees, upper arm %.1f units, forearm %.1f, the "
                       "forearm bone %.1f units from the elbow, the twist bone %.1f (%.1f off the forearm's line)",
                       h ? "right" : "left", std::acos(std::clamp(dot(up, fo), -1.0f, 1.0f)) * 180.0f / kPi,
                       length(e.o), length(w - e.o), length(f.o - e.o), length(t - e.o),
                       length((t - e.o) - fo * dot(t - e.o, fo)));
            }
        }
    }
    rt_log("VR body: %s", sk.fingers ? "her own finger hands are shown at the controllers" :
                                       "her own fingers could not be read: the game's hands are shown at the controllers");
    return true;
}

// ---------------------------------------------------------------- the pose being built

Bone P[kN];      // this frame's pose (the game's, then ours)
Bone anim[kN];   // the game's pose as it came
int anim_frame = -1;  // the frame it came in (combat reads her hands from it: the game's own grips)

void turn_sub(Bone* B, int top, Quat q, Vec3 pivot) {
    for (int b = 0; b < kN; b++) {
        if (!sk.sub[top][b]) continue;
        for (int i = 0; i < 3; i++) B[b].r[i] = rotate(q, B[b].r[i]);
        B[b].o = pivot + rotate(q, B[b].o - pivot);
    }
}
void move_sub(Bone* B, int top, Vec3 d) {
    for (int b = 0; b < kN; b++)
        if (sk.sub[top][b]) B[b].o = B[b].o + d;
}
// The chain a -> b -> c (each one below the one before): c's origin to `target`, b bent toward `hint`. `stretch`: how
// much longer than its bones the chain may grow before the end falls short.
// `hinge` (an arm, session 14): the elbow's hinge axis in a's own axes; a is then turned about its own length, before
// b bends, so that axis lies across the bend (b bends about its hinge as an elbow does, never sideways), by up to 120
// degrees and fully only once the bend is over 30 degrees (`roll_out`: the turn, radians).
// Session 45 (vr728's arm checks: her upper arm turned 114 degrees and her forearm 126 in a frame, her hand all but
// still): the turn asked crossed half a turn, and the 120 degrees most then took it from +120 to -120 at once. `keep`
// (the drawn arm, last frame's): where its hinge then lay (her bones' space); this frame's turn goes from there toward
// the one asked by at most 15 degrees a frame as at 72 a second, the shorter way round. `kept`: where it lies now.
// Session 45 (vr749: her right upper arm turned 83 degrees in a frame, the arm straight at full reach in a hit
// reaction): an arm bent under 10 degrees asks no turn onto its hinge, so its roll was the game's animated arm's,
// swung onto this frame's line, as the reaction threw it about. With `keep` the same limit holds at any bend: a
// straight arm's roll (any roll fits it) follows that at most 15 degrees a frame from last frame's.
// Session 46 (the release set's arm checks, vr764-vr766: her upper arm turned 68, 78 and 35 degrees in a frame, her hand
// still, each on the frame her elbow's hinge, learned from the game's quick raise, came to its tenth frame and was
// first used): `ease_first`, an arm drawn last frame with no hinge kept from it yet: its first turn onto the hinge goes
// at most the same 15 degrees a frame from the arm as it is (the roll it had without one), not all at once.
void solve_two(Bone* B, int a, int b, int c, Vec3 target, Vec3 hint, float stretch, const Vec3* hinge = nullptr,
               float* roll_out = nullptr, const Vec3* keep = nullptr, Vec3* kept = nullptr, bool ease_first = false) {
    const Vec3 A = B[a].o, Bo = B[b].o, C = B[c].o;
    const float l1 = length(Bo - A), l2 = length(C - Bo);
    if (!(l1 > 1.0f && l2 > 1.0f)) return;
    const Vec3 to = target - A;
    float d = length(to);
    if (d < 1e-3f) return;
    const Vec3 dir = to * (1.0f / d);
    const float s = std::clamp(d / (0.999f * (l1 + l2)), 1.0f, std::max(1.0f, stretch));
    const float L1 = l1 * s, L2 = l2 * s;
    d = std::clamp(d, 0.15f * (L1 + L2), 0.999f * (L1 + L2));
    const Vec3 T = A + dir * d;
    const float along = (L1 * L1 - L2 * L2 + d * d) / (2.0f * d);
    const float h = std::sqrt(std::max(0.0f, L1 * L1 - along * along));
    Vec3 side = hint - dir * dot(hint, dir);
    if (length(side) < 1e-4f) side = (Bo - A) - dir * dot(Bo - A, dir);
    if (length(side) < 1e-4f) side = cross(dir, Vec3{1, 0, 0});
    const Vec3 E = A + dir * along + normalized(side) * h;
    turn_sub(B, a, arc(Bo - A, E - A), A);
    if (s > 1.0f) move_sub(B, b, E - B[b].o);
    if (roll_out) *roll_out = 0.0f;
    if (hinge) {
        const Vec3 u = normalized(E - A), n = cross(E - A, T - E);
        const float nl = length(n);
        const float bend = std::acos(std::clamp(dot(u, normalized(T - E)), -1.0f, 1.0f));
        const float w = smooth01(std::clamp((bend - 10.0f * kPi / 180.0f) / (20.0f * kPi / 180.0f), 0.0f, 1.0f));
        Vec3 now = apply_dir(B[a], *hinge);
        now = now - u * dot(now, u);
        const bool asks = nl > 1e-3f && w > 0.0f;
        if ((asks || keep) && length(now) > 1e-3f) {
            now = normalized(now);
            float ang = 0.0f;
            if (asks) {
                const Vec3 nn = n * (1.0f / nl);
                ang = std::clamp(std::atan2(dot(cross(now, nn), u), dot(now, nn)) * w, -kPi * 2.0f / 3.0f,
                                 kPi * 2.0f / 3.0f);
            }
            const float fr = std::clamp(frame_dt() * 72.0f, 0.5f, 3.0f), most = 15.0f * kPi / 180.0f * fr;
            bool eased = false;
            if (keep) {
                Vec3 was = *keep - u * dot(*keep, u);
                if (length(was) > 1e-3f) {
                    was = normalized(was);
                    const float at = std::atan2(dot(cross(now, was), u), dot(now, was));  // last frame's, from here
                    ang = at + std::clamp(wrap_angle(ang - at), -most, most);
                    eased = true;
                }
            }
            if (!eased && ease_first) ang = std::clamp(ang, -most, most);
            turn_sub(B, a, axis_angle(u, ang), A);
            if (roll_out) *roll_out = ang;
        }
        if (kept) *kept = apply_dir(B[a], *hinge);
    }
    turn_sub(B, b, arc(B[c].o - E, T - E), E);
    if (s > 1.0f) move_sub(B, c, T - B[c].o);
}
// Where solve_two puts the middle joint for `hint` (the chain from A, bones l1 and l2, its end to `target`), as it
// computes it: for checking an elbow before it is placed.
bool joint_for(Vec3 A, Vec3 target, float l1, float l2, float stretch, Vec3 hint, Vec3& E) {
    if (!(l1 > 1.0f && l2 > 1.0f)) return false;
    const Vec3 to = target - A;
    float d = length(to);
    if (d < 1e-3f) return false;
    const Vec3 dir = to * (1.0f / d);
    const float s = std::clamp(d / (0.999f * (l1 + l2)), 1.0f, std::max(1.0f, stretch));
    const float L1 = l1 * s, L2 = l2 * s;
    d = std::clamp(d, 0.15f * (L1 + L2), 0.999f * (L1 + L2));
    const float along = (L1 * L1 - L2 * L2 + d * d) / (2.0f * d);
    const float h = std::sqrt(std::max(0.0f, L1 * L1 - along * along));
    const Vec3 side = hint - dir * dot(hint, dir);
    if (length(side) < 1e-4f) return false;
    E = A + dir * along + normalized(side) * h;
    return true;
}

// The bones under `top` (not top) put back to their rest relations, each from its parent (a parent's number is always
// below its children's in her skeleton).
void rest_sub(Bone* B, int top) {
    for (int b = top + 1; b < kN; b++)
        if (sk.sub[top][b] && sk.parent[b] >= 0) B[b] = compose(sk.rel[b], B[sk.parent[b]]);
}

// ---------------------------------------------------------------- state from frame to frame

// 0.1.16: each arm's share of a two-handed hold's elbow (the other arm's is the take's ease, combat_two_hand_ease;
// the main arm's eased on its own over about a quarter of a second, so a take does not jerk the elbow of a still hand)
float two_hang_w[2] = {0.0f, 0.0f};
int two_hang_frame[2] = {-1, -1};
// (and, for the wrist's limit on a two-handed hold, each arm's elbow round its circle measured from straight down,
// last frame's, and where the hold's reference began: see the wrist's limit)
float two_abs_last[2] = {0.0f, 0.0f}, two_ref_start[2] = {0.0f, 0.0f}, two_wh_last[2] = {0.0f, 0.0f};
bool two_abs_known[2] = {false, false};
// (and how long each arm's place has been kept a little past the wrist's range with no place within it near: seconds)
float two_past_t[2] = {0.0f, 0.0f};
// (and how long each arm has been on a two-handed hold, seconds: the swing past range weighed less once it settles)
float two_hold_t[2] = {0.0f, 0.0f};
// 0.1.16 (owner 265, the pistol picture of build 448: "why are the elbows so close together"; vr1954 frame 7810, the
// handgun in both hands, her elbows 6 cm apart under the gun: the other elbow hung 19 degrees out from straight down,
// down + 0.35 out, 0.1.15's 42, and the main one 57 in toward her body, where her wrist is within its range): a
// two-handed hold's elbows hang down and out, as a shooter's do from the shoulders to the grip (an isosceles stance's
// triangle), down + 0.8 out, 39 degrees from straight down; the other arm's is put there, the main arm's weighed from
// there, as far out as its wrist's range lets it.
constexpr float kTwoHangOut = 0.8f;
static float two_hang_share(int h) {
    if (two_hang_frame[h] != rt_frame) {
        two_hang_frame[h] = rt_frame;
        const float want = combat_two_hand_ease();
        if (h == off_hand())
            two_hang_w[h] = want;
        else {
            two_hang_w[h] += (want - two_hang_w[h]) * (1.0f - std::exp(-12.0f * frame_dt()));
            if (std::fabs(want - two_hang_w[h]) < 0.002f) two_hang_w[h] = want;
        }
    }
    return two_hang_w[h];
}

struct Fade {
    float f = 0, hold = 0;
    void update(bool want) {
        const float dt = frame_dt();
        if (want) {
            f = std::min(1.0f, f + dt / 0.08f);
            hold = 0.35f;
        } else if (hold > 0) hold -= dt;
        else f = std::max(0.0f, f - dt / 0.28f);
    }
    float faded() const { return smooth01(f); }  // 0 shown, 1 gone
};

struct Foot {
    Vec3 pos;           // the plant (world): the ankle's origin and turn
    Quat rot;
    bool stepping = false;
    float t = 0;
    Vec3 from_pos;
    Quat from_rot;
    float lowest = 1e9f;  // the ankle's height over the floor at its lowest lately (footsteps)
    float last_h = 0;
    float since_step = 1;
};

struct State {
    int frame = -1;
    Vec3 anim_root;              // the game's root this frame (a second draw of the same pose reuses the result)
    Bone out[kN];
    Bone ghost[kN];
    int ghost_bits = 0;
    int ghost_frame = -1;
    bool beyond[2] = {};         // the controller out of her arm's reach this frame (her hand stays on the arm)
    Vec3 shoulder_w[2];          // session 13: her shoulder as the arm was last solved (world, the collar's lift in) ...
    float reach_u[2] = {};       // ... and how far the arm reaches from it (units, its stretch in) ...
    int reach_frame[2] = {-1, -1};  // ... in this frame
    bool beyond_logged[2] = {};
    Vec3 drawn[kN];
    Vec3 blend_o[128];
    Vec3 blend_r[128][3];        // 0.1.10: ... and its axes (world)
    uint8_t blend_cls[128];
    int16_t blend_of[128];       // 0.1.10: the bone each blend rides on
    int blends = 0;
    int bones_frame = -1;        // the frame `drawn` and `blend_o` are of
    int fingers_frame = -1;      // the frame her fingers were posed (her own hands can be shown)
    Vec3 root_prev;
    bool root_valid = false;
    float speed = 0;             // her root's horizontal speed, m/s (smoothed)
    float walk = 0;              // 0 standing .. 1 walking
    Foot feet[2];
    bool feet_valid = false;
    Quat lean;
    float drop = 0;              // units her body is lowered (crouch)
    Vec3 hang;                   // units her whole body is moved (x, z) to hang from the player's neck past the lean
    float hang_k = 1.0f;         // 0 while the game holds her down (knocked down, grabbed) .. 1 standing
    float lift = 0;              // units her body is raised to the player's neck (the game's stoops, lunges)
    Quat bend;                  // her spine bent toward a hand past her reach
    Vec3 hint_local[2];
    bool hint_valid[2]{};
    int hint_frame[2] = {-100, -100};  // session 45: the frame the pole was last eased in (a gap: set anew)
    Vec3 hinge_w[2];                   // session 45: the drawn upper arm's hinge last frame (solve_two's keep) ...
    int hinge_w_frame[2] = {-100, -100};  // ... and its frame
    int solved_frame[2] = {-100, -100};  // session 46: the frame the drawn arm was last solved (solve_two's ease_first)
    Vec3 jump_p[2], jump_a[2], jump_b[2];  // session 46: her hand on her chest last frame (a jump: the arm set anew)
    int jump_frame[2] = {-100, -100};
    Vec3 learn_p[2], learn_a[2], learn_b[2];  // session 45: her hand on her chest as the arm last learned from the game
    int learn_frame[2] = {-100, -100};        // ... and the frame the arm was last drawn (a gap: learns anew)
    Vec3 collar_off[2];
    float twist_deg[2]{};        // the hand's twist about the forearm last solved (half on the twist bone), for the log
    // Session 14 (owner 60, the wrists in the two-hand holds): each elbow's hinge in its upper arm's axes as the game's
    // own animation bends it (learned while the game's elbow is bent), how many frames it was learned from; the hand's
    // twist from her rest pose last frame (unwrapped, so turning on past half a turn never flips it), the elbow's swing
    // about the shoulder-to-wrist line that takes what a forearm cannot (eased) and, for the log, the upper arm's turn
    // onto its hinge and the wrist's bend.
    Vec3 hinge_local[2];
    int hinge_frames[2]{};
    float twist_prev[2]{};
    // Session 45 (vr722's arm checks: her forearm bone turned 137-158 degrees in a frame, 40% of the hand's twist
    // taken a whole turn back where it passes 200 degrees from the middle, a hit turning her chest under a still hand):
    // the twist as her forearm and twist bones are drawn, after the hand's by at most 20 degrees a frame (as at 72 a
    // second; the hand itself always turned as the controller), and the frame it was last drawn in
    float twist_drawn[2]{};
    int twist_drawn_frame[2] = {-100, -100};
    // Session 60 (build 416): the untwisted forearm's palm side (twist_now's p0) on her chest last frame, and that
    // frame: how far her forearm itself rolled about its line this frame, the twist's drawn step weighed with it
    Vec3 twist_p0_local[2];
    int twist_p0_frame[2] = {-100, -100};
    float swivel[2]{};
    float hinge_roll_deg[2]{};
    float wrist_bend_deg[2]{};
    float swivel_deg[2]{};
    // 0.1.12 (owner 199, elbow_pick): the elbow last picked (in her chest's axes, from its origin), what the pick
    // weighed for it (the wrist's bend toward the palm or back and to the side, the forearm's twist, degrees), the
    // wrist's bend share on the twist bone (degrees), and the play log's window of the wrist's bend (wrist_watch)
    Vec3 elbow_local[2];
    bool elbow_valid[2]{};
    // (session 43, the IK review's D4: the frame it was picked in and her hand then, in her chest's axes: the last pick
    // weighs only from the frame before and with the hand within 15 cm of it, so no pick from before a cutscene, a
    // menu, lost tracking or another costume holds the elbow in its old place)
    int elbow_frame[2] = {-100, -100};
    Vec3 elbow_hand[2];
    float pick_flex[2]{}, pick_dev[2]{}, pick_twist[2]{}, pick_cost[2]{};
    // (session 49, build 349) the wrist's bend on the arm drawn, toward the palm (+) or back and to the side (degrees),
    // with any elbow; `drawn_split_ok` false until measured
    float drawn_flex[2]{}, drawn_dev[2]{};
    bool drawn_split_ok[2]{};
    // (session 54) her forearm's line (elbow to wrist) in her rest pose's hand's own axes under it, as wrist_of reads
    // her wrist against (ik_wrist_for_pose); `wrist_axl_ok` false until her arm is drawn
    Vec3 wrist_axl[2];
    float wrist_axl_sign[2] = {1, 1};  // (its axes right-handed 1, mirrored -1)
    bool wrist_axl_ok[2]{};
    bool pick_prev[2]{}; // (session 46, the arm log) the pick weighed last frame's elbow
    // (session 47, the arm log) the pick's weights term by term (ElbowTry::terms) and its elbow's and forearm's nearest
    // to the eyes (cm)
    float pick_terms[2][9]{}, pick_eye_cm[2]{}, pick_fore_cm[2]{};
    // (session 47, SH2_UEVR's swing: elbow_pick) the wrist's own place for the elbow last frame, round its circle from
    // the natural place, and the swing taken from it (0.35 of it, eased), radians; and for the arm log the wrist's own,
    // the swing and the elbow picked, round from the natural place (degrees)
    float wrist_off[2]{}, swing_off[2]{};
    bool swing_valid[2]{};
    float pick_wrist_deg[2]{}, pick_swing_deg[2]{}, pick_off_deg[2]{};
    float bend_share_deg[2]{};
    // 0.1.12 (owners 216-217, VRArmIK's arm, vrarmik_elbow): its two turns of the elbow for the hand, eased over 80 ms
    // (interpolatedDeltaElbow and interpolatedDeltaElbowForward, degrees) and the frame they were eased in (a gap or
    // a jump: set anew); its collar's turn (the shoulder anchor's) and angles; and for the arm log and the debug view
    // its place before the hand's turns (her chest's axes, from the shoulder), each step's angle and the elbow's last
    // place round its circle, from straight down toward the outside (degrees)
    float vk_right[2]{}, vk_fwd[2]{};
    int vk_frame[2] = {-100, -100};
    Quat vk_qa[2];
    float vk_cl_y[2]{}, vk_cl_z[2]{};
    float vk_base[2]{}, vk_near[2]{}, vk_dr[2]{}, vk_df[2]{}, vk_kept[2]{}, vk_swivel[2]{};
    int vk_halved[2]{};
    float vk_turn_u[2]{};  // (build 352) VRArmIK's two turns for the hand together, followed across +-180 (degrees)
    Vec3 vk_elbow0[2];        // (world) VRArmIK's elbow before the hand's turns, for the debug view
    Vec3 shoulder_t[2];       // (tracking, from the head) her shoulder as the arm was last solved (ik_arm_reach)
    Vec3 vk_off[2];           // (0.1.12) VRArmIK's collar's input: the hand from her rest shoulder, chest axes (log)
    float vk_L[2]{};          //   and the arm's length (game units)
    // (session 52) a weapon's second grip for this hand, where the hand would hold it before the weapon is held back
    // toward her (a controller grip pose, tracking; place_weapon's ik_reach_want) and its frame; her collar's turn
    // forward toward it past VRArmIK's own (degrees, eased), and the log's count
    Pose reach_want[2];
    int reach_want_frame[2] = {-100, -100};
    float collar_reach[2]{};
    int collar_reach_told = 0, collar_reach_last = -100;
    int wl_tier[2]{};    // (0.1.12) the wrist's limit: 0 VRArmIK's place kept, else moved, the wrist and forearm there 1
                         //   within their range, 3 past it (build 350; build 349: the wrist alone; builds 344-348: 1
                         //   within its ease, 2 its most)
    float wl_deg[2]{};   //   how far round (degrees; session 49: also the place kept while about as good)
    // (session 49) her elbow as last solved (tracking, from the head), her arm's lengths (metres) and its frame: the other
    // hand's turn on its grip weighs its wrist on them (ik_wrist_for_pose)
    Vec3 elbow_t[2];
    Vec3 pelvis_t[2], neck_t[2];  // (build 351) her trunk's line as that arm was last solved (the wrist's limit's)
    float arm_l1_m[2]{}, arm_l2_m[2]{};
    int elbow_t_frame[2] = {-100, -100};
    float bend_most[2]{}, bend_sum[2]{};
    int bend_n[2]{};
    bool wrist_past[2]{};        // session 45: the wrist past its range on the elbow picked (told, counted: past_n)
    int past_n[2]{};
    // (0.1.12, owner 199's brief: "pose capture and replay") the controller's aim pose at the most bent, from the head
    // (its yaw only), in the PC rig's own terms: rh/lh x y z (metres past the rig's resting hand), yaw, pitch, roll
    float most_at[2][3]{}, most_turn[2][3]{};
    int most_weapon[2]{};
    // ... and the middle of a forearm's turn as the game's own animation keeps her hand (measured as the twist is, from
    // her rest pose's hand: vr199 showed her rest hand a half turn from a palm-up grip, so a range about the rest let
    // the twist run on to 270 degrees), averaged as a direction; the game's own shares of it on the forearm and twist
    // bones (for the log)
    float center_c[2]{}, center_s[2]{};
    float twist_center[2]{};
    int center_frames[2]{};
    // (session 59, build 414) the other arm's middle and hinge, mirrored, as a left-handed player's arm takes them
    // (twist_mid, hinge_dir), taken on only while this arm's own hand moves, as its own are learned (borrow_take)
    float borrow_mid[2]{};
    Vec3 borrow_hinge[2];
    bool borrow_mid_ok[2]{}, borrow_hinge_ok[2]{};
    float game_share_fa[2]{}, game_share_tw[2]{};
    Vec3 watch_out[2];           // LIST 49: out of the back of her wrist as the twist bone turns it (world, unit)
    int watch_frame[2] = {-1, -1};
    float chest_d = 1.0f;        // her chest bone from the eyes (m), for the trunk's fade and the log
    bool chest_close = false;
    Fade trunk, leg[2];
    Fade over;                   // her whole body, knocked down or grabbed (the legs go with the trunk then)
    bool turned_over = false;
    float fall_speed = 0;        // units/s down
    float falling_for = 0;
    float eye_dist_chest = 0;
} st;

// The middle of hand h's forearm turn (radians, measured from her rest pose's hand as the twist is): the game's own
// animation of that arm, averaged. Session 59 (vr1528-vr1532: left-handed, her left arm holding each weapon read its
// middle from the game's left arm, her off hand in the game's animation, -76 to -115 degrees on the guns where the
// mirror of the game's weapon arm's is -25 to -42; with her hand held exactly as the right-handed one, mirrored, the
// submachine gun's wrist was past its range in 21 of 22 poses, 0 right-handed): for a left-handed player each arm takes
// the other's middle, mirrored (the twist reads the mirrored way on the left arm: the handgun's hold -58 degrees
// right-handed, +62 left-handed), as the hands themselves are the right-handed ones mirrored.
float twist_mid(int h) {
    const int g = main_hand() == kLeft ? 1 - h : h;
    if (g != h && st.borrow_mid_ok[h]) return st.borrow_mid[h];
    if (st.center_frames[g] <= 0) return 0.0f;
    return g == h ? st.twist_center[h] : -st.twist_center[g];
}

// The hinge hand h's elbow bends on (its upper arm's axes), or none while not yet learned: learned from the game's own
// bend of that arm. Session 59 (build 411; vr1537/vr1538: the left-handed melee hands held exactly as the right-handed
// ones mirrored, each the same angle off the controller, yet the knife's wrist 118 to 127% of its range against 85%,
// the katana's 110 against 84, the beam saber's 118 against 75; on the knife her left upper arm turned +9 degrees onto
// a hinge learned from the game's off arm, her right -26, her left elbow 11 cm lower than the right's mirror): for a
// left-handed player each arm takes the other's hinge, mirrored, as twist_mid does the middle.
const Vec3* hinge_dir(int h) {
    static Vec3 m[2];
    const int g = main_hand() == kLeft && sk.arm_mirror_known ? 1 - h : h;
    if (g != h && st.borrow_hinge_ok[h]) return &st.borrow_hinge[h];
    if (st.hinge_frames[g] < 10) return nullptr;
    if (g == h) return &st.hinge_local[h];
    const Vec3 l = st.hinge_local[g];
    m[h] = normalized(sk.arm_mirror[h][0] * l.x + sk.arm_mirror[h][1] * l.y + sk.arm_mirror[h][2] * l.z);
    return &m[h];
}

// Session 59 (build 414; build 413's release set, vr1557 frame 7987: the left-handed shotgun's main hand, eyes and pelvis
// still 27 frames, her left elbow moved 10.1 mm and her forearm 2.3 degrees, the wrist's limit going round its circle
// from -102 to -99 degrees as the forearm's middle moved -0.9: the middle it took, the right arm's mirrored (build 410),
// went on being learned from the game's animation while her right hand moved on the pump, where session 45's rule
// learns an arm's own middle and hinge only while that arm's own hand moves): the other arm's middle and hinge a
// left-handed player's arm takes are taken on only on the frames this arm's own would be learned (its hand moving on
// her chest, the game's animation read this frame), eased onto them a tenth a frame so that a hand moving again after
// a stillness does not jump its elbow onto all the other arm learned meanwhile. A right-handed player's arms take
// their own (nothing here changes them).
static void borrow_take(int h) {
    const int g = 1 - h;
    if (main_hand() != kLeft) {
        st.borrow_mid_ok[h] = st.borrow_hinge_ok[h] = false;
        return;
    }
    if (st.center_frames[g] > 0) {
        const float to = -st.twist_center[g];
        st.borrow_mid[h] = st.borrow_mid_ok[h] ? wrap_angle(st.borrow_mid[h] + 0.1f * wrap_angle(to - st.borrow_mid[h])) : to;
        st.borrow_mid_ok[h] = true;
    }
    if (sk.arm_mirror_known && st.hinge_frames[g] >= 10) {
        const Vec3 l = st.hinge_local[g];
        const Vec3 to = normalized(sk.arm_mirror[h][0] * l.x + sk.arm_mirror[h][1] * l.y + sk.arm_mirror[h][2] * l.z);
        st.borrow_hinge[h] = st.borrow_hinge_ok[h] ? normalized(lerp(st.borrow_hinge[h], to, 0.1f)) : to;
        st.borrow_hinge_ok[h] = true;
    }
}

// Her hand where the controller (pose: tracking) puts it: her axes on the grip's, her middle knuckle at the grip's.
Bone hand_at(int h, const Pose& pose) {
    const float mx = h == kLeft ? -1.0f : 1.0f;
    const Quat q = pose.orientation;
    const Vec3 along = world_dir(rotate(q, {0, -1, 0}));
    const Vec3 palm = world_dir(rotate(q, {-mx, 0, 0}));
    const Vec3 across = cross(along, palm);
    Bone b;
    const Vec3 la = sk.along[h], lp = sk.palm[h], lc = sk.across[h];
    b.r[0] = along * la.x + palm * lp.x + across * lc.x;
    b.r[1] = along * la.y + palm * lp.y + across * lc.y;
    b.r[2] = along * la.z + palm * lp.z + across * lc.z;
    const Vec3 K = world_point(pose.position + rotate(q, grip_knuckle(h)));
    b.o = K - apply_dir(b, sk.knuckle[h]);
    return b;
}

// Her fingers below her hand, closed by `curl` (0 open .. 1 fist; thumb, index, middle, ring, pinky; below 0 bent back
// against a surface, kFingerBack's share at each joint, as sh3vr_body.cpp's finger_points has them).
// Session 31: the index spread sideways at its knuckle by `index_deg` (finger_points' spread): about the axis across its
// bend (the bend axis crossed with its first segment, both as drawn: the same axis finger_points takes in the grip's
// space), its bend about the spread axis from there on. The thumb swung at its root by `thumb_deg` alike (session 31:
// laid along a gun's frame, thumb_rest).
// Session 36 (owner message 169): `off`, each joint's curl over its finger's (a finger round a weapon's grip closed
// joint by joint, sh3vr_body.cpp finger_wrap; finger_points3 bends them alike); none: every joint at its finger's curl.
// Session 43: the thumb's middle and last joints bent across her palm by `thumb_lane` (thumb_joint_axis): each joint's
// axis rides on the segment before it (turned by the joints before and the root's swing), as finger_points3 and
// finger_frames lay them; at 0 every joint bends about the one axis, as before.
// Session 57c: `tpose`, the thumb as its own joint chain (ThumbPose; body_fingers sets it): each joint's bone turned from
// her rest thumb by thumb_chain's turns about her thumb's axes as drawn (the hand bone's), each bone carrying the turns
// before it, as finger_points3 and finger_frames lay the probes; none: the thumb by its curl as before.
void pose_fingers(Bone* B, int h, const float curl[5], float index_deg = 0.0f, float thumb_deg = 0.0f,
                  const float (*off)[3] = nullptr, float thumb_lane = 0.0f, const ThumbPose* tpose = nullptr) {
    const Bone& H = B[sk.hand[h]];
    for (int f = 0; f < 5; f++) {
        if (f == kThumb && tpose) {
            const Vec3 L = normalized(apply_dir(H, sk.bend[h][kThumb]));
            const Vec3 N = normalized(apply_dir(H, sk.thumb_n[h]));
            const Vec3 T = normalized(apply_dir(H, sk.thumb_t[h]));
            Quat Q[3];
            thumb_chain(*tpose, L, N, T, Q);
            Quat prev{0, 0, 0, 1};
            Bone parent = H;
            for (int j = 0; j < 3; j++) {
                const int b = sk.finger[h][kThumb][j];
                Bone w = compose(sk.rel[b], parent);
                const Quat d = Q[j] * conjugate(prev);  // (this joint's own turn: the turns before it already carried)
                for (int i = 0; i < 3; i++) w.r[i] = rotate(d, w.r[i]);
                prev = Q[j];
                B[b] = w;
                parent = w;
            }
            continue;
        }
        Vec3 axis = normalized(apply_dir(H, sk.bend[h][f]));
        const bool lanes = f == kThumb && std::isfinite(thumb_lane) && thumb_lane > 1e-4f;
        const Vec3 bend_w = axis, across_w = lanes ? normalized(apply_dir(H, sk.thumb_n[h])) : axis;
        Quat acc{0, 0, 0, 1};  // (the turns of its joints so far, the root's swing in)
        const float* deg = f == kThumb ? kThumbDeg : kJointDeg;
        const float c = std::isfinite(curl[f]) ? std::clamp(curl[f], kFingerBackMost, curl_most(f)) : 0.0f;
        const float sd = f == kIndex ? index_deg : f == kThumb ? thumb_deg : 0.0f;
        const float lim = f == kThumb ? 50.0f : 20.0f;
        const float sr = std::isfinite(sd) ? std::clamp(sd, -lim, lim) * kPi / 180.0f : 0.0f;
        Quat qs{0, 0, 0, 1};
        if (std::fabs(sr) > 1e-4f) {
            const Vec3 n = cross(axis, normalized(apply_dir(H, sk.joint[h][f][1] - sk.joint[h][f][0])));
            if (length(n) > 1e-3f) qs = axis_angle(normalized(n), sr);  // (as finger_points: any tilt of the axis)
        }
        Bone parent = H;
        for (int j = 0; j < 3; j++) {
            const int b = sk.finger[h][f][j];
            Bone w = compose(sk.rel[b], parent);
            const float o = off && std::isfinite(off[f][j]) ? off[f][j] : 0.0f;
            const float cj = o != 0.0f ? std::clamp(c + o, kFingerBackMost, curl_most(f)) : c;
            const float a = cj * (cj < 0 ? kFingerBack[f == kThumb ? 0 : 1][j] : 1.0f) * deg[j] * kPi / 180.0f;
            const Vec3 ax = lanes ? normalized(rotate(acc, thumb_joint_axis(bend_w, across_w, j, thumb_lane))) : axis;
            if (std::fabs(a) > 1e-4f) {
                const Quat q = axis_angle(ax, a);
                for (int i = 0; i < 3; i++) w.r[i] = rotate(q, w.r[i]);
                if (lanes) acc = q * acc;
            }
            if (j == 0 && qs.w < 1.0f) {
                for (int i = 0; i < 3; i++) w.r[i] = rotate(qs, w.r[i]);
                axis = rotate(qs, axis);  // (the joints past the knuckle bend in the spread finger's own plane)
                if (lanes) acc = qs * acc;
            }
            B[b] = w;
            parent = w;
        }
    }
}

// Testing (the PC rig, session 7): SH3_IK_OFF="frame:mask,frame:mask,..." leaves IK steps out from each frame on (1 lean,
// 2 crouch and lift, 4 hang, 8 reach bend, 16 head turn, 32 legs, 64 collar, 128 arms, 256 forearm twist, 512 fingers,
// 1024 her own finger hands: the game's rigid ones drawn, 2048 her head's cut, 4096 the near cut; session 14: 8192 the
// forearm from her rest pose, 16384 the upper arm turned onto its hinge, 32768 the elbow swung for the hand's twist;
// session 42: 65536 the elbow picked for the least wrist bend, elbow_pick: 0.1.11's elbow; 131072 the wrist's bend
// share on the twist bone, none by default since session 43; 0.1.12, owners 216-217: 262144 VRArmIK's arm left out,
// build 343's picked elbow in its place (65536 with or without it: 0.1.11's), 524288 VRArmIK's collar from the game's
// animated collar, not her rest pose's, 1048576 VRArmIK's hand frame from its demo's controllers (y the thumb's side)
// in place of its drawn hand's (y out of the back of the hand)),
// to find which one draws a fault.
bool ik_off(int bit) {
    static int n = -1, at[32], mask[32], told = -1;
    if (n < 0) {
        n = 0;
        if (const char* e = getenv("SH3_IK_OFF"))
            while (*e && n < 32) {
                at[n] = atoi(e);
                const char* c = std::strchr(e, ':');
                if (!c) break;
                mask[n++] = (int)std::strtol(c + 1, nullptr, 0);
                e = std::strchr(c, ',');
                if (!e) break;
                e++;
            }
    }
    int m = 0, k = -1;
    for (int i = 0; i < n; i++)
        if (rt_frame >= at[i]) m = mask[i], k = i;
    if (k != told) {
        told = k;
        rt_log("VR body: testing: frame %d: IK steps left out %#x", rt_frame, m);
    }
    return (m & bit) != 0;
}

// 0.1.12 (owner 199: "THE GRIPS STILL DONT LOOK NATURAL AND GOOD", a player's 0.1.11 headset video: with the handgun
// tipped up near the face, the back of her hand stretched into a flat sheet down to the wrist). Her wrist's skin is
// blended between her hand and her forearm's bones (her hand as drawn: "her wrist on her forearm too"), so a hand bent
// far on its forearm pulls that skin into a sheet; vr700 (build 329, the players' poses, SH3_ARM_LOG) measured her
// wrist bent 40 degrees with the muzzle 45 degrees up, 71 at 80 up, 54 tipped down 40, 48 held close: the elbow came
// from a fixed hint (the controller's forearm line, down and out mixed in, the eyes' push, a swing for the twist past
// 90 degrees), never from how far that left the wrist bent. None of the arms studied for this (FRIK, ROCK, VRArmIK,
// the Silent Hill f and 2 UEVR mods, the PC VR mod, our Jak, Ratchet and Halo ports) limits the wrist's bend; the
// closest is VRArmIK's (MIT) elbow swung by the wrist's flexion. Here the place on the circle where the elbow can lie
// (the shoulder and the wrist fixed) where her wrist bends least as a wrist does (toward the palm or back up to about
// 70 and 60 degrees, to the side only about 25), weighed with the forearm's twist range, is found first (the wrist's
// own pick), and the elbow is swung toward it from its natural place by SH2_UEVR's share (session 47: elbow_pick),
// her trunk and the eyes kept clear, and last frame's elbow (no jumps). Each place is tried by solving the arm's chain
// as solve_two does (its upper arm onto the learned hinge), so the pick is the arm that is then drawn.
struct ElbowTry {
    float cost = 1e30f, flex = 0, dev = 0, twist = 0, bend = 0, roll_over = 0;
    Vec3 E;
    // (session 47, for the arm log) the cost term by term: 0 the wrist's bend, 1 its range's wall, 2 the forearm's twist,
    // 3 the elbow off its hinge, 4 the natural place, 5 her trunk, 6 the eyes, 7 raised over the shoulder, 8 last
    // frame's elbow; and the elbow's and the forearm's nearest to the eyes (cm)
    float terms[9] = {};
    float eye_cm = 0, fore_cm = 0;
};
// The arm's chain alone (0 shoulder, 1 elbow, 2 forearm, 3 hand), solved as solve_two(B, sh, el, hd, ...) solves it.
void chain_turn(Bone* ch, int from, Quat q, Vec3 pivot) {
    for (int b = from; b < 4; b++) {
        for (int i = 0; i < 3; i++) ch[b].r[i] = rotate(q, ch[b].r[i]);
        ch[b].o = pivot + rotate(q, ch[b].o - pivot);
    }
}
// `over` (session 43, the IK review's R6): how far the upper arm's turn onto its hinge was held back by the 120 degrees
// most (radians): her elbow then bends off its hinge, as no elbow bends.
void chain_solve(Bone* ch, Vec3 target, Vec3 hint, float stretch, const Vec3* hinge, float* over = nullptr) {
    if (over) *over = 0.0f;
    const Vec3 A = ch[0].o, Bo = ch[1].o, C = ch[3].o;
    const float l1 = length(Bo - A), l2 = length(C - Bo);
    if (!(l1 > 1.0f && l2 > 1.0f)) return;
    const Vec3 to = target - A;
    float d = length(to);
    if (d < 1e-3f) return;
    const Vec3 dir = to * (1.0f / d);
    const float s = std::clamp(d / (0.999f * (l1 + l2)), 1.0f, std::max(1.0f, stretch));
    const float L1 = l1 * s, L2 = l2 * s;
    d = std::clamp(d, 0.15f * (L1 + L2), 0.999f * (L1 + L2));
    const Vec3 T = A + dir * d;
    const float along = (L1 * L1 - L2 * L2 + d * d) / (2.0f * d);
    const float hh = std::sqrt(std::max(0.0f, L1 * L1 - along * along));
    Vec3 side = hint - dir * dot(hint, dir);
    if (length(side) < 1e-4f) side = (Bo - A) - dir * dot(Bo - A, dir);
    if (length(side) < 1e-4f) side = cross(dir, Vec3{1, 0, 0});
    const Vec3 E = A + dir * along + normalized(side) * hh;
    chain_turn(ch, 0, arc(Bo - A, E - A), A);
    if (s > 1.0f) {
        const Vec3 mv = E - ch[1].o;
        for (int b = 1; b < 4; b++) ch[b].o = ch[b].o + mv;
    }
    if (hinge) {
        const Vec3 u = normalized(E - A), n = cross(E - A, T - E);
        const float nl = length(n);
        const float bend = std::acos(std::clamp(dot(u, normalized(T - E)), -1.0f, 1.0f));
        const float w = smooth01(std::clamp((bend - 10.0f * kPi / 180.0f) / (20.0f * kPi / 180.0f), 0.0f, 1.0f));
        Vec3 now = apply_dir(ch[0], *hinge);
        now = now - u * dot(now, u);
        if (nl > 1e-3f && w > 0.0f && length(now) > 1e-3f) {
            const Vec3 nn = n * (1.0f / nl);
            now = normalized(now);
            const float raw = std::atan2(dot(cross(now, nn), u), dot(now, nn)) * w;
            const float ang = std::clamp(raw, -kPi * 2.0f / 3.0f, kPi * 2.0f / 3.0f);
            if (over) *over = std::fabs(raw - ang);
            chain_turn(ch, 0, axis_angle(u, ang), A);
        }
    }
    chain_turn(ch, 1, arc(ch[3].o - E, T - E), E);
    if (s > 1.0f) ch[3].o = T;
}
// The point of the segment a-b nearest p.
Vec3 nearest_on(Vec3 a, Vec3 b, Vec3 p) {
    const Vec3 ab = b - a;
    const float l2 = dot(ab, ab);
    return l2 < 1e-6f ? a : a + ab * std::clamp(dot(p - a, ab) / l2, 0.0f, 1.0f);
}
// 0.1.12 (session 49, build 349): the wrist's range, the American Academy of Orthopaedic Surgeons' norms (Greene and
// Heckman, "The Clinical Measurement of Joint Motion", 1994): toward the palm 80 degrees, back 70, toward the thumb 20,
// toward the little finger 30. (Builds 344-348 took 70 toward the palm and 60 back, elbow_try's, with the side's from
// these norms, and weighed the wrist against an ease of 50, 15 and 22 inside them, numbers of our own.)
constexpr float kWristFlexMost = 80.0f, kWristExtMost = 70.0f, kWristRadMost = 20.0f, kWristUlnMost = 30.0f;
// The wrist's strain at a bend toward the palm (+) or back, `dev` to the side (+ toward the index finger on the right
// hand, the little finger on the left; degrees): each of its two axes weighed by the joint-limit cost of Zghal, Dubey and
// Euler ("Efficient gradient projection optimization for manipulators with multiple degrees of redundancy", IEEE ICRA
// 1990; the standard joint-limit term of redundant IK), (most - least)^2 / (4 (most - q)(q - least)): 1 at the middle of
// the joint's range, growing without bound toward either end; less 1 each, so the middle weighs nothing. `share`: its
// share of the range, the ellipse through the four ends (1 at its edge: a wrist bent both ways at once reaches less of
// each than either alone), how far past it is. -1 when past its range, outside that ellipse (inside it each axis is
// inside its own range, so the cost is finite there).
float wrist_strain(int h, float flex, float dev, float* share) {
    const float rad = h == kRight ? dev : -dev;  // + toward the thumb
    const float lf = flex > 0.0f ? kWristFlexMost : kWristExtMost, ld = rad > 0.0f ? kWristRadMost : kWristUlnMost;
    const float sh = std::sqrt((flex / lf) * (flex / lf) + (rad / ld) * (rad / ld));
    if (share) *share = sh;
    if (sh > 1.0f) return -1.0f;
    auto cost = [](float q, float lo, float hi) {
        if (q <= lo || q >= hi) return -1.0f;
        return (hi - lo) * (hi - lo) / (4.0f * (hi - q) * (q - lo)) - 1.0f;
    };
    const float a = cost(flex, -kWristExtMost, kWristFlexMost), b = cost(rad, -kWristUlnMost, kWristRadMost);
    return a < 0.0f || b < 0.0f ? -1.0f : a + b;
}
// The wrist's bend for the arm `ch` as solved, against her hand at `want`: toward the palm (+) or back (-), to the
// side, all of it, and the forearm's twist from the middle of the game's range (degrees); false: not measurable.
// Session 43 (the IK review's D1): the twist as the drawn arm takes it (twist_now in arm_to): on from last frame's
// `prev` (radians, no flip past half a turn), never more than 200 degrees from `mid`. Wrapped at a half turn alone (as
// it was), a palm-up hand near half a turn weighed alike on both sides of the circle and the elbow could jump across.
// `wrapped` (session 49): set when the twist went past 200 degrees from `mid` and was taken the other way round (the
// forearm's skin would flip over to draw it).
bool wrist_of(const Bone* ch, int h, const Bone& want, float mid, float prev, float& flex, float& dev, float& bend,
              float& twist, bool* wrapped = nullptr) {
    const Bone untw = compose(sk.rel[sk.hand[h]], ch[2]);
    const Vec3 axis = normalized(ch[3].o - ch[1].o);
    Vec3 p0 = apply_dir(untw, sk.palm[h]), p1 = apply_dir(want, sk.palm[h]);
    p0 = p0 - axis * dot(p0, axis);
    p1 = p1 - axis * dot(p1, axis);
    if (length(p0) < 1e-3f || length(p1) < 1e-3f) return false;
    p0 = normalized(p0), p1 = normalized(p1);
    const float raw = std::atan2(dot(cross(p0, p1), axis), dot(p0, p1));
    const Quat q = axis_angle(axis, raw);
    const Vec3 s_al = normalized(rotate(q, apply_dir(untw, sk.along[h])));
    const Vec3 s_pa = normalized(rotate(q, apply_dir(untw, sk.palm[h])));
    const Vec3 s_ac = normalized(cross(s_al, s_pa));
    const Vec3 a = normalized(apply_dir(want, sk.along[h]));
    const float deg = 180.0f / kPi;
    flex = std::atan2(dot(a, s_pa), dot(a, s_al)) * deg;
    dev = std::atan2(dot(a, s_ac), dot(a, s_al)) * deg;
    bend = std::acos(std::clamp(dot(a, s_al), -1.0f, 1.0f)) * deg;
    float t = prev + wrap_angle(raw - prev);
    const float far_most = 200.0f * kPi / 180.0f;
    const float t0 = t;
    if (t - mid > far_most) t -= 2.0f * kPi;
    if (t - mid < -far_most) t += 2.0f * kPi;
    if (wrapped) *wrapped = t != t0;
    twist = (t - mid) * deg;
    return true;
}
// `prev_twist`: last frame's twist as drawn (radians, twist_now's); `prev`: last frame's elbow and `dth` how far round
// the circle this try is from it (radians), none: no last pick to keep to.
// `mode` (session 47): 1 the wrist's own pick (its bend, its range, the forearm's twist weighed; no place kept to), 2
// the swung pick (the elbow kept to `prefer`, the wrist's three not weighed: elbow_pick).
ElbowTry elbow_try(const Bone* B, int h, const Bone& want, Vec3 E, float stretch, const Vec3* hinge, float mid,
                   float prev_twist, Vec3 eyes, Vec3 prefer, const Vec3* prev, float dth, int mode) {
    ElbowTry t;
    t.E = E;
    Bone ch[4] = {B[sk.shoulder[h]], B[sk.elbow[h]], B[sk.forearm[h]], B[sk.hand[h]]};
    const Vec3 S = ch[0].o;
    chain_solve(ch, want.o, E - S, stretch, hinge, &t.roll_over);
    if (!wrist_of(ch, h, want, mid, prev_twist, t.flex, t.dev, t.bend, t.twist)) return t;
    const Vec3 Ed = ch[1].o;
    // the wrist as a wrist bends: toward the palm or back about 50 degrees at ease (70 / 60 the most), to the side 22
    // (30 the most). Session 43 (the IK review's R4): free within 10 degrees toward the palm or back and 5 to the side,
    // as a wrist is (weighed from 0, the elbow had followed every small turn of the hand: about 1.4 degrees round its
    // circle for each degree of the wrist's bend to the side; VRArmIK, MIT, leaves the wrist's first 54 degrees alone,
    // FRIK eases its elbow within a window), the same weight as before at 60 and 22.
    const float lim_f = t.flex > 0 ? 70.0f : 60.0f;
    const float ef = std::max(0.0f, std::fabs(t.flex) - 10.0f), ed = std::max(0.0f, std::fabs(t.dev) - 5.0f);
    t.terms[0] = (ef / 41.7f) * (ef / 41.7f) + (ed / 17.0f) * (ed / 17.0f);
    const float xf = std::max(0.0f, std::fabs(t.flex) - lim_f), xd = std::max(0.0f, std::fabs(t.dev) - 30.0f);
    t.terms[1] = 6.0f * ((xf / 15.0f) * (xf / 15.0f) + (xd / 15.0f) * (xd / 15.0f));
    // the forearm turns about 80 degrees each way from the middle of the game's range at ease; past that the shoulder
    // turns (the elbow swings), but (session 43, the IK review's R8) the weight levels off at 4, as 0.1.11's swing
    // stopped at 60 degrees: unbounded, a palm-up hand weighed 10 to 16 and could swing the elbow up and out a half
    // turn (a chicken wing), outweighing every other term
    {
        const float xt = std::max(0.0f, std::fabs(t.twist) - 80.0f), q = (xt / 25.0f) * (xt / 25.0f);
        t.terms[2] = q / (1.0f + q / 4.0f);
    }
    // (session 47) the wrist's three weigh only in the wrist's own pick (mode 1); the swung pick (mode 2) has them in its
    // target already, a share of them (elbow_pick), and weighs them again only as logged
    float c = mode == 2 ? 0.0f : t.terms[0] + t.terms[1] + t.terms[2];
    // her elbow bent off its hinge (the upper arm's turn onto it held at 120 degrees, R6): as no elbow bends
    {
        const float o = t.roll_over / (20.0f * kPi / 180.0f);
        c += t.terms[3] = 2.0f * o * o;
    }
    // The swung pick (mode 2): the elbow at `prefer`, its place round the shoulder-hand line (0.1.11's elbow swung by
    // 0.35 of the wrist's own: elbow_pick), 15 degrees off it weighing 1 and 30 off 4, so only the eyes' and her
    // trunk's walls, her elbow's hinge or a raised elbow move it off (session 47; the wrist's own pick, mode 1, has no
    // place to keep to).
    if (mode == 2) {
        const Vec3 dir = normalized(want.o - S);
        Vec3 w = Ed - (S + dir * dot(Ed - S, dir)), p = prefer - dir * dot(prefer, dir);
        if (length(w) > 1e-3f && length(p) > 1e-3f) {
            const float phi = std::acos(std::clamp(dot(normalized(w), normalized(p)), -1.0f, 1.0f)) * 180.0f / kPi;
            c += t.terms[4] = (phi / 15.0f) * (phi / 15.0f);
        }
    }
    // her trunk kept clear (a 13 cm capsule from her pelvis to her neck), and the eyes
    {
        const float c0 = c;
        const float r = 0.13f * kU, dd = length(Ed - nearest_on(B[kPelvis].o, B[kNeck].o, Ed));
        if (dd < r) c += 3.0f * ((r - dd) / (0.04f * kU)) * ((r - dd) / (0.04f * kU));
        // (session 43, R7: her forearm too, its middle and its elbow's 70%, 12 cm: a forearm through her chest)
        for (const float k : {0.35f, 0.7f}) {
            const Vec3 P = Ed + (ch[3].o - Ed) * k;
            const float dp = length(P - nearest_on(B[kPelvis].o, B[kNeck].o, P)), rp = 0.12f * kU;
            if (dp < rp) c += 2.0f * ((rp - dp) / (0.04f * kU)) * ((rp - dp) / (0.04f * kU));
        }
        t.terms[5] = c - c0;
        // The eyes. Session 43 (video 201: two-handed, her forearm across the face, filling the view; vr708/vr709) kept
        // her elbow 18 cm and her forearm's elbow 70% 14 cm from them, weighed 4 and 2 a 4 cm step in: an elbow 8 cm
        // from the eyes then weighed as a wrist 30 degrees past its range, and the wrist won (session 47, vr797: her
        // forearm into the eyes, cut and faded, the handgun held level and the other hand on its second grip). Her arm
        // fades from 16 cm of the eyes (7 cm gone) and the skin round her elbow stands 3 cm off its joint, so now a wall,
        // as 0.1.7's elbow had it (pushed round until 18 cm clear, or as far as it went): her elbow 20 cm and her
        // forearm to its 85% (the hand's end lies where the controller puts it, alike at every elbow) 19 cm, weighed
        // 30 and 20 a 4 cm step in (an elbow 12 cm off weighs 120, a forearm 12 cm off 61): no wrist's bend is worth a
        // forearm before the eyes; held close, the farthest it can be.
        const float re = 0.20f * kU, de = length(Ed - eyes);
        if (de < re) c += 30.0f * ((re - de) / (0.04f * kU)) * ((re - de) / (0.04f * kU));
        const Vec3 Wd = ch[3].o, fe = nearest_on(Ed, Ed + (Wd - Ed) * 0.85f, eyes);
        const float rf = 0.19f * kU, dfe = length(fe - eyes);
        if (dfe < rf) c += 20.0f * ((rf - dfe) / (0.04f * kU)) * ((rf - dfe) / (0.04f * kU));
        t.terms[6] = c - c0 - t.terms[5];
        t.eye_cm = de / kU * 100.0f, t.fore_cm = dfe / kU * 100.0f;
    }
    // an elbow raised over the shoulder only as the wrist needs it (y down). Session 47 (vr797's shotgun, its elbow
    // over the hand): 0.5 a 10 cm step up, 2 now (20 cm up weighs 8, a wrist 17 degrees past its range).
    {
        const float up = S.y - 0.05f * kU - Ed.y;
        if (up > 0) c += t.terms[7] = 2.0f * (up / (0.10f * kU)) * (up / (0.10f * kU));
    }
    // last frame's elbow (no jumps between two places alike). Session 43: by how far it moves (10 cm weighs 0.25) or how
    // far round its circle (45 degrees), the larger (R1: with the arm near straight its circle is small, the distance
    // tiny, and the elbow could spin round it; FRIK keeps a straight arm's elbow from spinning so); and per frame as at
    // 72 a second (R2: a 36 fps frame moves the hand twice as far, so each frame's allowance is twice as large).
    if (prev) {
        const float fr = std::clamp(frame_dt() * 72.0f, 0.5f, 3.0f);
        const float m = std::max(length(Ed - *prev) / (0.10f * kU * fr), dth / (0.25f * kPi * fr));
        c += t.terms[8] = 0.25f * m * m;
    }
    t.cost = c;
    return t;
}
// The elbow's place for her hand at `want` (the hint solve_two then takes: from the shoulder toward it).
bool elbow_pick(const Bone* B, int h, const Bone& want, float stretch, const Vec3* hinge, Vec3 eyes, Vec3 natural,
                bool ghost, Vec3& hint) {
    const int sh = sk.shoulder[h], el = sk.elbow[h], hd = sk.hand[h];
    const Vec3 S = B[sh].o;
    const float l1 = length(B[el].o - S), l2 = length(B[hd].o - B[el].o);
    if (!(l1 > 1.0f && l2 > 1.0f)) return false;
    const Vec3 to = want.o - S;
    float d = length(to);
    if (d < 1e-3f) return false;
    const Vec3 dir = to * (1.0f / d);
    const float s = std::clamp(d / (0.999f * (l1 + l2)), 1.0f, std::max(1.0f, stretch));
    const float L1 = l1 * s, L2 = l2 * s;
    d = std::clamp(d, 0.15f * (L1 + L2), 0.999f * (L1 + L2));
    const float along = (L1 * L1 - L2 * L2 + d * d) / (2.0f * d);
    const float hh = std::sqrt(std::max(0.0f, L1 * L1 - along * along));
    const Vec3 C = S + dir * along;
    Vec3 u = cross(dir, Vec3{0, 1, 0});
    if (length(u) < 1e-3f) u = cross(dir, Vec3{1, 0, 0});
    u = normalized(u);
    const Vec3 v = cross(dir, u);
    const Bone& chest = B[kChest];
    // (session 47: 0.1.11's elbow from the shoulder, its natural place; was down and out, 0.85 and 0.5)
    const Vec3 prefer = natural;
    // last frame's pick (D4: only from the frame before, the hand within 15 cm of where it was then), and where round
    // this frame's circle it lies
    Vec3 prevE;
    bool has_prev = st.elbow_valid[h] && rt_frame - st.elbow_frame[h] <= 2 && rt_frame >= st.elbow_frame[h] &&
                    length(want.o - (chest.o + apply_dir(chest, st.elbow_hand[h]))) < 0.15f * kU;
    float th_prev = 0.0f;
    bool has_th = false;
    if (has_prev) {
        prevE = chest.o + apply_dir(chest, st.elbow_local[h]);
        const Vec3 w = (prevE - C) - dir * dot(prevE - C, dir);
        if (length(w) > 0.002f * kU) th_prev = std::atan2(dot(w, v), dot(w, u)), has_th = true;
    }
    const float mid = twist_mid(h);
    auto at = [&](float th) { return C + (u * std::cos(th) + v * std::sin(th)) * std::max(hh, 0.01f * kU); };
    // Session 47 (the owner, after vr797's chicken wing and forearm across the face: "use the previous reference
    // points"): SH2_UEVR's elbow (MIT, jbusfield; scripts/libs/ik.lua, getMeshOutward) as it is written. Its elbow
    // keeps a natural place (its first pose's, held in the body's axes, square to the shoulder-hand line); the
    // controller's roll round that line off it, held to 75 degrees, swings the elbow by 0.35 of it (26 degrees at
    // most), and the result is eased (0.72 of last frame's a frame). Here the natural place is 0.1.11's elbow (kept
    // clear of the eyes, `natural`), what the wrist asks is where round the circle it bends least (the wrist's own pick,
    // within 90 degrees of the natural place), and the elbow is swung 0.35 of the way there, eased over 35 ms; then it
    // is picked within 45 degrees of the natural place, kept to that swung place unless the eyes' or her trunk's walls,
    // her elbow's hinge or an elbow raised over the shoulder move it. Build 341 weighed the wrist against the natural
    // place itself: the wrist won, the elbow went to the 45 degree edge in every hold close to the face, her forearm
    // level along the shotgun's stock and faded (vr836, where 0.1.11's hangs down, vr668). Build 339 tried the whole
    // circle (the handgun's other forearm across the view, vr826) and build 340 the whole circle while the natural place
    // lay within 0.25 of the line (the pick leapt as a hold crossed it, vr831). Only where the natural place lies on the
    // shoulder-hand line itself (no side at all, under a degree): the wrist's own pick on the whole circle.
    auto try_at = [&](float th, int mode, Vec3 pref, const Vec3* keepE, float keep_th, bool has_keep) {
        const float dth = has_keep ? std::fabs(wrap_angle(th - keep_th)) : 0.0f;
        return elbow_try(B, h, want, at(th), stretch, hinge, mid, st.twist_prev[h], eyes, pref, keepE, dth, mode);
    };
    // One search round the circle: within `half` of `centre` (the whole circle at half turn), last frame's place
    // (`keepE`, `keep_th`) weighed and tried itself
    auto search = [&](int mode, float centre, float half, Vec3 pref, const Vec3* keepE, float keep_th, bool has_keep,
                      float& best_th) {
        const bool whole = half >= kPi - 1e-4f;
        auto to_window = [&](float th) {
            return whole ? th : centre + std::clamp(wrap_angle(th - centre), -half, half);
        };
        ElbowTry best;
        best_th = centre;
        const int kCoarse = 24;
        for (int i = 0; i < kCoarse; i++) {
            const float th = whole ? 2.0f * kPi * i / kCoarse : centre - half + 2.0f * half * i / (kCoarse - 1);
            const ElbowTry t = try_at(th, mode, pref, keepE, keep_th, has_keep);
            if (t.cost < best.cost) best = t, best_th = th;
        }
        if (has_keep && (whole || std::fabs(wrap_angle(keep_th - centre)) <= half + 1e-4f)) {
            const ElbowTry t = try_at(keep_th, mode, pref, keepE, keep_th, has_keep);
            if (t.cost < best.cost) best = t, best_th = keep_th;
        }
        for (float step : {5.0f, 2.5f, 1.25f}) {
            const float base = best_th;
            for (float k : {-1.0f, 1.0f}) {
                const float th = to_window(base + k * step * kPi / 180.0f);
                const ElbowTry t = try_at(th, mode, pref, keepE, keep_th, has_keep);
                if (t.cost < best.cost) best = t, best_th = th;
            }
        }
        return best;
    };
    const float deg = kPi / 180.0f;
    const Vec3 pn = prefer - dir * dot(prefer, dir);
    const bool windowed = length(pn) > 0.02f;
    float th_nat = windowed ? std::atan2(dot(pn, v), dot(pn, u)) : 0.0f;
    // 0.1.11's elbow whole is its hint swung round the shoulder-hand line for the hand's twist too (arm_to's swing,
    // session 14: what the hand turns past a quarter turn from the forearm's middle, over the forearm's slant to the
    // line, 60 degrees at most, eased at 8 a second, halved until it brings the elbow no nearer the eyes within 18 cm),
    // so the natural place takes that swing as well. Session 47 (vr842, build 342): without it, the shotgun held close
    // in one hand kept its forearm pointing back at the eyes and faded, where 0.1.11's hangs down (vr668).
    if (windowed) {
        const ElbowTry t0 = try_at(th_nat, 1, prefer, nullptr, 0.0f, false);
        if (t0.cost < 1e29f) {
            const float kRange = 0.5f * kPi, kSwingMost = kPi / 3.0f;
            const float tw = t0.twist * deg;
            const float over = tw - std::clamp(tw, -kRange, kRange);
            const float c = std::max(0.35f, dot(normalized(want.o - t0.E), dir));
            const float want0 = std::clamp(over / c, -kSwingMost, kSwingMost);
            if (!ghost) st.swivel[h] = has_prev ? st.swivel[h] + (want0 - st.swivel[h]) * ease(8.0f) : want0;
            float s = std::clamp(st.swivel[h], -kSwingMost, kSwingMost);
            const float d0 = length(at(th_nat) - eyes);
            for (int i = 0; i < 5 && std::fabs(s) > 1e-4f; i++) {
                const float d = length(at(th_nat + s) - eyes);
                if (d >= 0.18f * kU || d >= d0) break;
                s = i == 4 ? 0.0f : s * 0.5f;
            }
            if (!ghost) st.swivel_deg[h] = s / deg;
            th_nat += s;
        }
    }
    ElbowTry best;
    float best_th = 0, off_w = 0, swing = 0;
    const bool keep_swing = has_prev && st.swing_valid[h];
    if (!windowed) {
        best = search(1, 0.0f, kPi, prefer, has_prev ? &prevE : nullptr, th_prev, has_th, best_th);
    } else {
        // the wrist's own pick (last frame's own place weighed: it does not leap between two places alike)
        const float keep_w = th_nat + (keep_swing ? st.wrist_off[h] : 0.0f);
        const Vec3 keepE_w = at(keep_w);
        float th_w = th_nat;
        const ElbowTry bw = search(1, th_nat, 90.0f * deg, prefer, keep_swing ? &keepE_w : nullptr, keep_w, keep_swing,
                                   th_w);
        if (bw.cost >= 1e29f) return false;
        off_w = wrap_angle(th_w - th_nat);
        // SH2_UEVR's swing: 0.35 of it, held to 75 degrees; eased as SH2_UEVR's 0.72 a frame (about 35 ms)
        const float want_swing = std::clamp(off_w, -75.0f * deg, 75.0f * deg) * 0.35f;
        swing = want_swing;
        if (keep_swing) {
            const float a = std::exp(-frame_dt() / 0.035f);
            swing = st.swing_off[h] + (want_swing - st.swing_off[h]) * (1.0f - a);
        }
        const float th_t = th_nat + swing;
        best = search(2, th_nat, 45.0f * deg, u * std::cos(th_t) + v * std::sin(th_t), has_prev ? &prevE : nullptr,
                      th_prev, has_th, best_th);
    }
    if (best.cost >= 1e29f) return false;
    hint = normalized(at(best_th) - S);
    if (!ghost) {
        st.elbow_local[h] = local_dir(chest, at(best_th) - chest.o);
        st.elbow_hand[h] = local_dir(chest, want.o - chest.o);
        st.elbow_frame[h] = rt_frame;
        st.elbow_valid[h] = true;
        st.pick_flex[h] = best.flex, st.pick_dev[h] = best.dev, st.pick_twist[h] = best.twist;
        st.pick_cost[h] = best.cost;
        st.pick_prev[h] = has_prev;
        for (int k = 0; k < 9; k++) st.pick_terms[h][k] = best.terms[k];
        st.pick_eye_cm[h] = best.eye_cm, st.pick_fore_cm[h] = best.fore_cm;
        st.wrist_off[h] = off_w, st.swing_off[h] = swing, st.swing_valid[h] = windowed;
        st.pick_wrist_deg[h] = off_w / deg, st.pick_swing_deg[h] = swing / deg;
        st.pick_off_deg[h] = windowed ? wrap_angle(best_th - th_nat) / deg : 0.0f;
    }
    return true;
}

// One arm to the controller `pose`; `ghost`: on the ghost copy (the eased state is used, not moved on).
// ---------------------------------------------------------------- VRArmIK's arm (0.1.12, owners 216-217)
// Owners 216 and 217: "Stop attempting to fix two-handed weapon grips through arbitrary offsets and trial-and-error
// adjustments ... If the underlying grip architecture is flawed, replace it with a proven solution", "Research actual,
// proven VR implementations and adapt their techniques to our engine. Do not reinvent established solutions". Her arm
// is now VRArmIK's (MIT, github.com/dabeschte/VRArmIK; Parger, Mueller, Schmalstieg and Steinberger, "Human Upper-Body
// Inverse Kinematics for Increased Embodiment in Consumer-Grade Virtual Reality", VRST 2018, whose user study found
// it the most natural of the arms tried), its steps as VRArmIK.cs runs them each frame (LateUpdate:
// calcElbowInnerAngle, rotateShoulder, correctElbowRotation, positionElbow, correctElbowAfterPositioning,
// rotateElbowWithHandRight, rotateElbowWithHandFoward) with its own settings (its prefab's are its class's), and its
// collar as ShoulderPoser.rotateShoulderUp turns it, in place of session 42-47's weighed search for the elbow
// (elbow_pick, its nine weights), 0.1.11's hint, its eyes' push and its swing for the twist. None of the arms read for
// this (VRArmIK, FRIK, ROCK, ozz, godot-xr-tools, Doom3Quest, SH2_UEVR) works the elbow out from first principles:
// each places it by its author's settings; VRArmIK's are the ones tested on people, and they are taken as they are.
// The sums run in Unity's axes, as VRArmIK's do: x right, y up, z forward of her chest. The game's world is
// right-handed with y down, so those three are a left-handed set in it, as Unity's are in Unity: a vector is written
// as its three parts along them, and Unity's quaternion sums (the same Hamilton sums on those numbers) make the same
// turns as in Unity. Its length unit is the metre, used once (correctElbowAfterPositioning's 10 cm).
namespace vk {
constexpr float kDeg = 180.0f / kPi;
const Vec3 kUp{0, 1, 0}, kFwd{0, 0, 1}, kRgt{1, 0, 0};
Quat angle_axis(float deg, Vec3 axis) { return length(axis) > 1e-9f ? axis_angle(axis, deg / kDeg) : Quat{}; }
// Vector3.Angle
float angle(Vec3 a, Vec3 b) {
    const float d = std::sqrt(dot(a, a) * dot(b, b));
    if (d < 1e-15f) return 0.0f;
    return std::acos(std::clamp(dot(a, b) / d, -1.0f, 1.0f)) * kDeg;
}
// Quaternion.FromToRotation as Unity builds it (Moller and Hughes 1999): the shortest arc; for two all but opposite,
// half a turn about the line across `a` and the world axis `a` lies least along (z on a tie), as Unity picks it
Quat from_to(Vec3 a, Vec3 b) {
    a = normalized(a), b = normalized(b);
    const float d = dot(a, b);
    if (d < -1.0f + 1e-6f) {
        const float mx = std::fabs(a.x), my = std::fabs(a.y), mz = std::fabs(a.z);
        const Vec3 w = mx < my ? (mx < mz ? kRgt : kFwd) : (my < mz ? kUp : kFwd);
        return angle_axis(180.0f, normalized(cross(a, w)));
    }
    const Vec3 c = cross(a, b);
    return qnorm(Quat{c.x, c.y, c.z, 1.0f + d});
}
float sign(float v) { return v >= 0.0f ? 1.0f : -1.0f; }  // Mathf.Sign (0: 1)
float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
float repeat(float t, float len) { return std::clamp(t - std::floor(t / len) * len, 0.0f, len); }  // Mathf.Repeat
float delta_angle(float a, float b) {                                                            // Mathf.DeltaAngle
    float d = repeat(b - a, 360.0f);
    if (d > 180.0f) d -= 360.0f;
    return d;
}
float lerp_angle(float a, float b, float t) { return a + delta_angle(a, b) * clamp01(t); }  // Mathf.LerpAngle
float signed_euler(float v) {  // VRArmIK's toSignedEulerAngle
    const float r = std::fmod(std::fmod(v, 360.0f) + 360.0f, 360.0f);
    return r > 180.0f ? r - 360.0f : r;
}
// VectorHelpers.axisAngle and getAngleBetween
float axis_angle_of(Vec3 v, Vec3 forward, Vec3 axis) {
    const Vec3 right = cross(axis, forward);
    forward = cross(right, axis);
    return std::atan2(dot(v, right), dot(v, forward)) * kDeg;
}
float angle_between(Vec3 a, Vec3 b, Vec3 forward, Vec3 axis) {
    return delta_angle(axis_angle_of(a, forward, axis), axis_angle_of(b, forward, axis));
}
}  // namespace vk

// Her chest's axes for VRArmIK's sums (the game's world): right, up and forward (up x right in a right-handed world,
// y down), from her chest bone as drawn now (her lean and turn in), or her facing with her rest pose unread.
struct UAxes {
    Vec3 R, U, F;
    Vec3 to(Vec3 v) const { return {dot(v, R), dot(v, U), dot(v, F)}; }
    Vec3 from(Vec3 c) const { return R * c.x + U * c.y + F * c.z; }
};
UAxes chest_axes(const Bone* B) {
    UAxes a;
    if (sk.chest_known) {
        a.R = normalized(apply_dir(B[kChest], sk.chest_r));
        const Vec3 u = apply_dir(B[kChest], sk.chest_u);
        a.U = normalized(u - a.R * dot(u, a.R));
    } else {
        a.R = her_right(game.yaw);
        a.U = Vec3{0, -1, 0};
    }
    a.F = cross(a.U, a.R);
    return a;
}

// VRArmIK's arm, its steps in its order (VRArmIK.cs LateUpdate), in Unity's axes of her chest, from her shoulder.
// `t`: the target hand from the shoulder (game units); `qh`: the target's turn from her T pose's hand (target.rotation:
// x along the arm, out to the fingers on her right hand and back to the elbow on her left; y out of the back of the
// hand; z the thumb's side); `qa`: the shoulder anchor's turn (her collar's, rotateShoulderUp); `u`, `l`: her upper arm
// and forearm (game units). `ir`, `iff`: its two eased turns for the hand (degrees), eased on here over `dt`, or set
// anew (`reset`). Out: the elbow from the shoulder; its place before the hand's turns, the turns' axis and their sum
// (the hand stays where it is under each turn, so all of them are about the one line: 0.1.11's guard halves their sum,
// arm_to); and each step's angle for the log.
struct VkOut {
    Vec3 elbow, elbow0, axis;
    float turn = 0, base = 0, near_w = 0, dr = 0, df = 0, inner = 0;
};
VkOut vrarmik_elbow(Vec3 t, Quat qh, Quat qa, float u, float l, bool left, float& ir, float& iff, float dt, bool reset) {
    using namespace vk;
    VkOut o;
    const Vec3 arm_dir = left ? Vec3{-1, 0, 0} : Vec3{1, 0, 0};
    const float L = u + l;
    const float d = length(t);
    // calcElbowInnerAngle
    float inner;
    if (d > L) inner = 0.0f;
    else {
        inner = std::acos(std::clamp((u * u + l * l - d * d) / (2.0f * u * l), -1.0f, 1.0f)) * kDeg;
        inner = left ? 180.0f - inner : 180.0f + inner;
        if (inner != inner) inner = 180.0f;
    }
    const Quat r = angle_axis(inner, kUp);  // the forearm in the upper arm (setLowerArmLocalRotation)
    o.inner = inner;
    // rotateShoulder (ofxIKArm's): the upper arm onto the hand, then turned about its up by the shoulder's angle
    const Vec3 D = d > 1e-6f ? t * (1.0f / d) : arm_dir;
    float ey = (left ? -1.0f : 1.0f) *
               std::acos(std::clamp((d * d + u * u - l * l) / (2.0f * std::max(d, 1e-6f) * u), -1.0f, 1.0f)) * kDeg;
    if (ey != ey) ey = 0.0f;
    Quat qu = from_to(arm_dir, D);
    qu = angle_axis(ey, rotate(qu, kUp)) * qu;
    // the hand as this arm holds it (arm.hand.position) and the turn about the shoulder-to-hand line (rotateElbow)
    auto hand_pos = [&]() { return rotate(qu, arm_dir * u) + rotate(qu * r, arm_dir * l); };
    auto line = [&]() { return normalized(Vec3{} - hand_pos()); };  // upperArmPos - handPos
    auto rotate_elbow = [&](float angle) { qu = angle_axis(angle, line()) * qu; };
    const Vec3 lt = rotate(conjugate(qa), t) * (1.0f / L);  // localTargetPos (the shoulder anchor's)
    // correctElbowRotation (beforePositioningSettings: correctElbowOutside, weight -0.5, startBelowZ 0.4,
    // startAboveY 0.1): the elbow up, a little out with a raised hand near the chest
    {
        const float f = clamp01(clamp01((0.4f - lt.z) / 0.4f * 0.5f) * clamp01((lt.y - 0.1f) / 0.1f) *
                                clamp01(1.0f - lt.x * (left ? -1.0f : 1.0f))) *
                        -0.5f;
        const Vec3 a = line();
        const Vec3 target_dir = kUp + (arm_dir + kFwd * -0.2f) * f;
        const Vec3 c = cross(a, target_dir * 1000.0f);
        const Vec3 ua = rotate(qu, kUp);
        const float ang = angle(c, ua) + (left ? 0.0f : 180.0f);
        qu = angle_axis(ang * sign(dot(ua, target_dir)), a) * qu;
    }
    // positionElbow (getElbowTargetAngle; elbowSettings: offsetAngle 135, yWeight -60, zWeightTop 260, zWeightBottom
    // -100, zDistanceStart 0.6, xWeight -50, xDistanceStart 0.1, soft clamp from 13 + 10)
    {
        const Vec3 p = rotate(conjugate(qa), hand_pos()) * (1.0f / L);
        float a = -60.0f * p.y + 135.0f;
        if (p.y > 0) a += 260.0f * (std::max(0.6f - p.z, 0.0f) * std::max(p.y, 0.0f));
        else a += -100.0f * (std::max(0.6f - p.z, 0.0f) * std::max(-p.y, 0.0f));
        a += -50.0f * std::max(p.x * (left ? 1.0f : -1.0f) + 0.1f, 0.0f);
        if (a < 13.0f + 10.0f) {
            const float k = 13.0f + 10.0f - a;
            a = 13.0f + 10.0f * (1.0f - std::log(1.0f + k) * 3.0f);
        }
        if (left) a = -a;
        o.base = a;
        rotate_elbow(a);
    }
    // correctElbowAfterPositioning (elbowCorrectionSettings: localElbowPos 0.3 -1 -2, startBelowDistance 0.5,
    // startBelowY 0.1, weight 2): near the shoulder, below it, the elbow toward down and back, out of the body
    {
        Vec3 ep{0.3f, -1.0f, -2.0f};
        if (left) ep.x = -ep.x;
        const Vec3 a = line();
        const Vec3 td = normalized(ep);
        const Vec3 c = cross(a, td);
        const Vec3 ua = rotate(qu, kUp);
        const float xz = std::sqrt(t.x * t.x + t.z * t.z);
        const float w = clamp01(clamp01((0.5f - xz / L) / 0.5f) * 2.0f + clamp01((-t.z / kU + 0.1f) * 3.0f)) *
                        clamp01((0.1f - lt.y) / 0.1f);
        const float ang2 = angle(c, ua) + (left ? 0.0f : 180.0f);
        qu = angle_axis(signed_euler(ang2 * sign(dot(ua, td))) * std::clamp(w, 0.0f, 1.0f), a) * qu;
        o.near_w = w;
    }
    o.elbow0 = rotate(qu, arm_dir * u);
    o.axis = line();
    // rotateElbowWithHandRight (handSettings: handDeltaPow 1.5, handDeltaFactor -0.3, handDeltaOffset 45,
    // rotateElbowWithHandDelay 0.08): the elbow turned with the hand's roll on the forearm
    {
        const Quat ql = qu * r;
        Vec3 hu = rotate(qh, kUp);
        const float fa = angle_between(rotate(ql, kRgt), rotate(qh, kRgt), rotate(ql, kUp), rotate(ql, kFwd));
        hu = rotate(angle_axis(-fa, rotate(ql, kFwd)), hu);
        float eta = angle_between(rotate(ql, kUp), hu, rotate(ql, kFwd), rotate(ql, arm_dir));
        // 0.1.14 (the owner's 0.1.13 video: "the elbow can still kind of twitch and snap into the weird position"): the
        // hand's roll on the forearm read as Unity reads it lies within +-180 degrees, so a roll passing half a turn
        // took VRArmIK's turn for it from 75 degrees one way to 35 the other at once (the pow curve is not the same
        // at both ends), and the elbow swung 110 degrees round. Followed from frame to frame instead, held at the half
        // turn: the same turn everywhere within it, none leaping across it.
        {
            static float eta_u[2] = {0.0f, 0.0f};
            float& eu = eta_u[left ? 0 : 1];
            eu = reset ? eta : std::clamp(eu + signed_euler(eta - eu), -180.0f, 180.0f);
            eta = eu;
        }
        float de = (eta + (left ? -45.0f : 45.0f)) / 180.0f;
        de = sign(de) * std::pow(std::fabs(de), 1.5f) * 180.0f * -0.3f;
        ir = reset ? de : lerp_angle(ir, de, dt / 0.08f);
        o.dr = ir;
        rotate_elbow(ir);
    }
    // rotateElbowWithHandFoward (handDeltaForwardPow 2, handDeltaForwardFactor 1, handDeltaForwardOffset 0,
    // handDeltaForwardDeadzone 0.3): the elbow turned with the hand's bend on the forearm past 54 degrees
    {
        const Quat ql = qu * r;
        const Vec3 hr = rotate(qh, arm_dir);
        const float etf = angle_between(rotate(ql, arm_dir), hr, rotate(ql, kUp), rotate(ql, kFwd));
        float df = etf / 180.0f;
        if (std::fabs(df) < 0.3f) df = 0.0f;
        else df = (df - sign(df) * 0.3f) / (1.0f - 0.3f);
        df = sign(df) * std::pow(std::fabs(df), 2.0f) * 180.0f;
        iff = reset ? df : lerp_angle(iff, df, dt / 0.08f);
        o.df = signed_euler(iff);
        rotate_elbow(o.df * 1.0f);
    }
    o.turn = o.dr + o.df;
    o.elbow = rotate(qu, arm_dir * u);
    return o;
}

void arm_to(Bone* B, int h, const Pose& pose, const float curl[5], bool ghost) {
    const int sh = sk.shoulder[h], el = sk.elbow[h], hd = sk.hand[h], col = sk.collar[h];
    const Bone want = hand_at(h, pose);
    if (opt.arms_follow && !ik_off(128)) {
        const float l1 = length(B[el].o - B[sh].o), l2 = length(B[hd].o - B[el].o), L = l1 + l2;
        // 0.1.12 (owners 216-217): VRArmIK's arm (vrarmik_elbow) with her rest pose read; SH3_IK_OFF's 262144 leaves it
        // out for build 343's picked elbow, 65536 for 0.1.11's
        const bool vk_on = sk.fingers && sk.chest_known && !ik_off(8192) && !ik_off(65536) && !ik_off(262144);
        if (vk_on) {
            // VRArmIK's collar (ShoulderPoser.rotateShoulderUp; distinctShoulderRotationMultiplier 30, its limits 33
            // forward and up, 0 back): turned forward by 30 degrees for each arm's length the hand is past half an arm
            // ahead of the shoulder, and up for each it is past half an arm above it, from her rest pose under her chest
            // (as FRIK starts each frame from the rest pose: no hit reaction or stance of the game's moves a held arm's
            // root; SH3_IK_OFF's 524288: from the game's animated collar)
            const int cp = sk.parent[col];
            if (!ik_off(524288) && cp >= 0) {
                B[col] = compose(sk.rel[col], B[cp]);
                rest_sub(B, col);
            }
            const UAxes ax = chest_axes(B);
            const Vec3 C = B[col].o, S0 = B[sh].o;
            const Vec3 off_c = ax.to(want.o - S0);
            const float fr = off_c.z / std::max(1.0f, L), ur = off_c.y / std::max(1.0f, L);
            const float y_vk = fr > 0.0f ? std::clamp((fr - 0.5f) * 30.0f, 0.0f, 33.0f) : 0.0f;
            const float z = std::clamp(-(ur - 0.5f) * 30.0f, -33.0f, 0.0f);
            const float sgn = h == kLeft ? 1.0f : -1.0f;  // (VRArmIK's angleSign)
            auto qa_of = [&](float yy) {  // Euler(0, y, z)
                return vk::angle_axis(yy * sgn, vk::kUp) * vk::angle_axis(z * sgn, vk::kFwd);
            };
            // Session 52 (build 355's runs, vr1084: the shotgun's pump 12 to 17.5 cm past her other arm's reach, the gun
            // held back toward that shoulder no further than her main wrist allowed, drifting 1.6 to 9.8 cm back and
            // forth with both controllers still, and her other hand left 3.5 to 15.9 cm short of the pump, under the
            // receiver, where 0.1.11 held it there (owner 193: "her hand beside the gun"; owners 216-217: "Both hands
            // must remain naturally attached to the weapon"); build 354, held back the whole way, bent her main wrist
            // 102 to 153 degrees): a hand reaching for a long gun's forend brings its shoulder forward (the scapula's
            // protraction; a shooter's bladed stance), which VRArmIK's collar does only by the hand's place ahead of it
            // (11 degrees here, its limit 33). A weapon's second grip past her reach (where her hand would hold it
            // before the weapon is held back toward her, place_weapon's ik_reach_want: nothing the hold back moves)
            // turns her collar forward past VRArmIK's own, as far as her hand then reaches it, to VRArmIK's limit
            // (33), only where turning brings it nearer; that turn eased (collar_reach: the turn itself, so that where
            // her hand is drawn, which VRArmIK's own turn follows, never moves it); the larger of it and VRArmIK's own
            // taken. Her hand then slides back along the weapon, and the weapon is held back, only by what is left
            // (sh3vr_combat.cpp place_weapon).
            if (!ghost) {
                // (all of it from the grip's place W alone, VRArmIK's own turns for W too: nothing where her hand is
                // drawn, which the slide and the hold back move, changes it)
                float y_w = 0.0f, want_y = 0.0f, short_by = 0.0f, gap0 = 0.0f;
                if (rt_frame >= st.reach_want_frame[h] && rt_frame - st.reach_want_frame[h] <= 1) {
                    const Vec3 W = hand_at(h, st.reach_want[h]).o;
                    const Vec3 off_w = ax.to(W - S0);
                    const float fr_w = off_w.z / std::max(1.0f, L), ur_w = off_w.y / std::max(1.0f, L);
                    y_w = fr_w > 0.0f ? std::clamp((fr_w - 0.5f) * 30.0f, 0.0f, 33.0f) : 0.0f;
                    const float z_w = std::clamp(-(ur_w - 0.5f) * 30.0f, -33.0f, 0.0f);
                    auto gap = [&](float yy) {
                        const Quat q = vk::angle_axis(yy * sgn, vk::kUp) * vk::angle_axis(z_w * sgn, vk::kFwd);
                        const Vec3 s = C + ax.from(rotate(q, ax.to(S0 - C)));
                        return length(W - s) - 0.999f * kArmStretch * L;
                    };
                    gap0 = gap(y_w);
                    if (gap0 > 0.0f) {
                        float best_g = gap0, best_y = y_w;
                        for (float yy = std::floor(y_w) + 1.0f; yy <= 33.0f + 1e-3f; yy += 1.0f) {
                            const float g = gap(yy);
                            if (g < best_g) best_g = g, best_y = yy;
                            if (g <= 0.0f) break;
                        }
                        if (best_g < gap0 - 0.005f * kU) want_y = best_y, short_by = std::max(0.0f, best_g);
                    }
                }
                const float extra = want_y > 0.0f ? want_y - y_w : 0.0f;
                const float to_y = extra > 0.0f ? want_y : 0.0f;
                st.collar_reach[h] += (to_y - st.collar_reach[h]) * ease(8.0f);
                if (to_y <= 0.0f && st.collar_reach[h] < 0.01f) st.collar_reach[h] = 0.0f;
                if (extra > 0.5f && st.collar_reach_told < 40 && rt_frame - st.collar_reach_last > 60) {
                    st.collar_reach_told++, st.collar_reach_last = rt_frame;
                    rt_log("VR: frame %d: her %s collar turned forward %.1f degrees past VRArmIK's %.1f (eased, at %.1f) "
                           "toward her hand's place on its second grip, %.1f cm past her arm's reach from her shoulder "
                           "as VRArmIK turns it; %.1f cm past it turned so", rt_frame, h == kLeft ? "left" : "right",
                           extra, y_w, st.collar_reach[h], gap0 / kU * 100.0f, short_by / kU * 100.0f);
                }
            }
            const float y = std::min(33.0f, std::max(y_vk, st.collar_reach[h]));
            const Quat qa = qa_of(y);
            if (!ghost) st.vk_qa[h] = qa, st.vk_cl_y[h] = y, st.vk_cl_z[h] = z, st.vk_off[h] = off_c, st.vk_L[h] = L;
            if (!ik_off(64) && (y > 1e-3f || z < -1e-3f)) {
                const Vec3 s_new = C + ax.from(rotate(qa, ax.to(S0 - C)));
                turn_sub(B, col, arc(S0 - C, s_new - C), C);
            }
        }
        // The collar: the shoulder lifts with a raised hand and reaches toward a far one (Jak's 0.35 and 0.25).
        Vec3 off = st.collar_off[h];
        if (vk_on) off = Vec3{}, st.collar_off[h] = Vec3{};
        else if (!ghost) {
            const Vec3 S = B[sh].o, to = want.o - S;
            const float raise = std::clamp((S.y - want.o.y) / std::max(1.0f, L), 0.0f, 1.0f);  // y down
            const float reach = std::clamp((length(to) - 0.75f * L) / std::max(1.0f, 0.25f * L), 0.0f, 1.0f);
            Vec3 o = Vec3{0, -1, 0} * (0.35f * raise * l1) + normalized(to) * (0.25f * reach * l1);
            const float n = length(o), cap = 0.06f * kU;
            if (n > cap) o = o * (cap / n);
            st.collar_off[h] = off = lerp(st.collar_off[h], o, ease(12.0f));
        }
        if (length(off) > 0.1f && !ik_off(64)) {
            const Vec3 C = B[col].o;
            turn_sub(B, col, arc(B[sh].o - C, B[sh].o + off - C), C);
        }
        // Session 14 (owner 60: "some of the wrists in the two hand holds in these images look warped/twisted... just
        // make sure it looks clean/smooth"): the forearm, its twist bone and the hand start from her rest pose under the
        // upper arm each frame (a straight, unturned arm), not from the game's animated arm: the game's own forearm roll
        // for its stance had been carried by the turns below and the twist added on top of it, so a wrist could end up
        // turned well past what the twist measured. Her elbow's hinge in the upper arm's axes is learned from the
        // game's own animation while its elbow is bent (the bend's axis, in the upper arm's axes, averaged).
        const bool rest_arm = sk.fingers && !ik_off(8192);
        // Session 45 (vr749's arm checks: her left elbow moved 14.5 mm with her hand, eyes and pelvis still, the
        // forearm's middle learned 4.6 degrees on from the game's animation as a hit reaction played under it): what
        // the arm learns from the game's animation (the elbow's hinge, the forearm's middle) it learns only while her
        // hand moves on her chest, over 1 mm or half a degree from where it last learned, so a still hand keeps a still
        // elbow; the first frame after a gap learns as before.
        bool learn = true;
        if (!ghost) {
            const Bone& ch = B[kChest];
            const Vec3 lp = local_dir(ch, want.o - ch.o), la = normalized(local_dir(ch, want.r[0])),
                       lb = normalized(local_dir(ch, want.r[1]));
            const float half = std::cos(0.5f * kPi / 180.0f);
            learn = rt_frame - st.learn_frame[h] > 2 || length(lp - st.learn_p[h]) > 0.001f * kU ||
                    dot(la, st.learn_a[h]) < half || dot(lb, st.learn_b[h]) < half;
            if (learn) st.learn_p[h] = lp, st.learn_a[h] = la, st.learn_b[h] = lb;
            st.learn_frame[h] = rt_frame;
            // Session 46 (the release set's arm checks, vr763-vr767: after the rig put a hand in its next place at once,
            // 24 to 35 cm on, her forearm went on turning 25 to 32 degrees a frame for up to 18 frames with the hand still:
            // its twist drawn at most 20 degrees a frame and the elbow's pole 15, catching up on a jump no hand makes): a
            // hand that jumped, over 20 cm (as at 72 a second) or 90 degrees in a frame on her chest, as a controller
            // found again after its tracking was lost does, sets her arm anew in that frame: the elbow's pole and its
            // last pick, the upper arm's turn onto its hinge and the forearm's twist drawn are not eased after it, and
            // the twist is read nearest the middle of the forearm's range, not on from where the hand was.
            const float fr = std::clamp(frame_dt() * 72.0f, 0.5f, 3.0f);
            const float moved = length(lp - st.jump_p[h]);
            const float turned = std::max(std::acos(std::clamp(dot(la, st.jump_a[h]), -1.0f, 1.0f)),
                                          std::acos(std::clamp(dot(lb, st.jump_b[h]), -1.0f, 1.0f))) * 180.0f / kPi;
            const bool jumped = rt_frame - st.jump_frame[h] <= 2 &&
                                (moved > 0.20f * kU * std::max(1.0f, fr) || turned > 90.0f);
            st.jump_p[h] = lp, st.jump_a[h] = la, st.jump_b[h] = lb, st.jump_frame[h] = rt_frame;
            if (jumped) {
                st.twist_prev[h] = twist_mid(h);
                st.twist_drawn_frame[h] = -100, st.hint_frame[h] = -100, st.hinge_w_frame[h] = -100;
                st.solved_frame[h] = -100, st.elbow_frame[h] = -100, st.vk_frame[h] = -100, st.elbow_t_frame[h] = -100;
                static int told[2] = {0, 0};
                if (told[h] < 12) {
                    told[h]++;
                    rt_log("VR body: frame %d: her %s hand jumped %.0f cm and %.0f degrees in a frame on her chest: her "
                           "arm set anew there, not eased after it%s", rt_frame, h ? "right" : "left",
                           moved / kU * 100.0f, turned, told[h] == 12 ? "; no more of these lines for this arm" : "");
                }
            }
        }
        if (!ghost && anim_frame == rt_frame && learn) {
            borrow_take(h);  // (build 414) the other arm's, a left-handed player's, taken on only now
            const Vec3 ua = anim[el].o - anim[sh].o, fa = anim[hd].o - anim[el].o;
            const Vec3 na = cross(ua, fa);
            const float bend_a = std::acos(std::clamp(dot(normalized(ua), normalized(fa)), -1.0f, 1.0f));
            if (bend_a > 25.0f * kPi / 180.0f && length(na) > 1e-3f) {
                const Vec3 l = normalized(local_dir(anim[sh], normalized(na)));
                Vec3& hl = st.hinge_local[h];
                hl = st.hinge_frames[h] == 0 ? l : normalized(lerp(hl, l, 0.05f));
                if (st.hinge_frames[h]++ == 0)
                    rt_log("VR body: frame %d: her %s elbow's hinge learned from the game's bend of %.0f degrees: %.2f "
                           "%.2f %.2f in the upper arm's axes", rt_frame, h ? "right" : "left", bend_a * 180.0f / kPi, l.x,
                           l.y, l.z);
            }
            if (rest_arm) {
                // the game's own twist: her rest pose's arm under the game's upper arm, its forearm turned the shortest
                // way onto the game's (a straight, unturned wrist), against the game's hand
                const int fb = sk.forearm[h], tb = sk.twin[h];
                const Bone e = compose(sk.rel[el], anim[sh]), f = compose(sk.rel[fb], e);
                const Bone hr = compose(sk.rel[hd], f), tr = compose(sk.rel[tb], f);
                const Vec3 d1 = anim[hd].o - anim[el].o;
                const Quat q = arc(hr.o - e.o, d1);
                const Vec3 ax = normalized(d1);
                auto roll = [&](Vec3 a, Vec3 b, bool& ok) {
                    a = a - ax * dot(a, ax), b = b - ax * dot(b, ax);
                    ok = length(a) > 1e-3f && length(b) > 1e-3f;
                    if (!ok) return 0.0f;
                    a = normalized(a), b = normalized(b);
                    return std::atan2(dot(cross(a, b), ax), dot(a, b));
                };
                bool ok_h, ok_f, ok_t;
                const float tg = roll(rotate(q, apply_dir(hr, sk.palm[h])), apply_dir(anim[hd], sk.palm[h]), ok_h);
                // the forearm and twist bones by their own first axes (any axis off their length tells their turn)
                Vec3 af = rotate(q, f.r[0]), at = rotate(q, tr.r[0]);
                if (std::fabs(dot(normalized(af), ax)) > 0.9f) af = rotate(q, f.r[1]);
                if (std::fabs(dot(normalized(at), ax)) > 0.9f) at = rotate(q, tr.r[1]);
                const bool same_f = std::fabs(dot(normalized(f.r[0]), normalized(hr.o - e.o))) <= 0.9f;
                const bool same_t = std::fabs(dot(normalized(tr.r[0]), normalized(hr.o - e.o))) <= 0.9f;
                const float rf = roll(af, same_f ? anim[fb].r[0] : anim[fb].r[1], ok_f);
                const float rt = roll(at, same_t ? anim[tb].r[0] : anim[tb].r[1], ok_t);
                if (ok_h) {
                    const float k = st.center_frames[h] == 0 ? 1.0f : 0.02f;
                    st.center_c[h] += (std::cos(tg) - st.center_c[h]) * k;
                    st.center_s[h] += (std::sin(tg) - st.center_s[h]) * k;
                    st.twist_center[h] = std::atan2(st.center_s[h], st.center_c[h]);
                    if (std::fabs(tg) > 0.35f && ok_f && ok_t) {
                        st.game_share_fa[h] += (rf / tg - st.game_share_fa[h]) * 0.05f;
                        st.game_share_tw[h] += (rt / tg - st.game_share_tw[h]) * 0.05f;
                    }
                    if (st.center_frames[h]++ == 0)
                        rt_log("VR body: frame %d: her %s hand turned %.0f degrees on its forearm from her rest pose in "
                               "the game's own animation (the forearm bone %.0f, the twist bone %.0f)", rt_frame,
                               h ? "right" : "left", tg * 180.0f / kPi, rf * 180.0f / kPi, rt * 180.0f / kPi);
                }
            }
        }
        if (rest_arm) rest_sub(B, sh);
        // The elbow: toward where the controller's forearm points back to (where the elbow is with the wrist straight),
        // with down and out mixed in so a forearm pointing at the shoulder still bends the usual way; session 14: that
        // mix only as much as the forearm's own way is lost (it had bent every wrist that pointed its forearm clear of
        // the shoulder by up to 35 degrees), eased in her chest's axes.
        const Vec3 S = B[sh].o;
        const Vec3 toward = normalized(world_dir(rotate(pose.orientation, {0.0f, 0.8619f, 0.5070f})));
        const Vec3 out = her_right(game.yaw) * (h == kRight ? 1.0f : -1.0f);
        const Vec3 hint_point = want.o + toward * l2;
        float clear = 1.0f;
        {
            const Vec3 st_dir = normalized(want.o - S), to_e = hint_point - S;
            const Vec3 perp = to_e - st_dir * dot(to_e, st_dir);
            clear = std::clamp(length(perp) / std::max(1.0f, 0.5f * l2), 0.0f, 1.0f);
        }
        const float mix = 1.0f - 0.75f * clear;
        Vec3 hint = normalized(hint_point - S) + (Vec3{0, 1, 0} * 0.6f + out * 0.3f) * mix;
        // 0.1.7 (session 28, vr332 and vr336: both hands raised before the face, the controllers pointing ahead, the
        // left hand on the middle line 40 cm before the eyes): the elbow where the wrist is straight lies a forearm's
        // length behind the hand along the controller, there 10 cm before her eyes and 5 cm under them (12 cm from
        // them): her forearm ran into the eyes, faded, a sheet before the view (the player's "arms go crazy sometimes",
        // 125.4, may be this). A real elbow there hangs below the hand, the wrist bent back. So an elbow that would come
        // within 18 cm of the eyes is turned toward down and out, round the shoulder-hand line where an elbow can go,
        // until it is clear of them (or as far from them as it gets); in the poses that looked right it stood 15 to
        // 33 cm off (15: an arm all but straight, passing under the eyes, which this cannot move and leaves).
        const Vec3 eyes_w = world_point(fi.head.position);
        const float keep_eyes = 0.18f * kU;
        // Build 351 (build 350's left-handed run, vr992 frames 8336-8341, as 349's vr957 and 348's vr950: her right hand
        // going across to the shotgun's pump, her arm bent 5 degrees, its forearm 15.4 cm under the eyes where the
        // farthest place round its circle kept it 16.0 off, the push below having weighed her elbow alone): her arm off
        // the eyes is her forearm off them, its elbow to its 85% (the hand's end lies where the controller puts it,
        // alike at every elbow), as the arm check and elbow_try measure it; her wrist at most her arm's reach along
        // the line from her shoulder to her hand, as the elbow's circle is drawn. The push, the wrist's limit and the
        // elbow's swing below keep that off the eyes.
        const Vec3 wrist_d = [&] {
            const Vec3 to = want.o - S;
            const float dl = length(to);
            return dl > 0.999f * L ? S + to * (0.999f * L / dl) : want.o;
        }();
        auto fore_eyes = [&](const Vec3& E) {
            return length(nearest_on(E, E + (wrist_d - E) * 0.85f, eyes_w) - eyes_w);
        };
        // 0.1.12 (owner 199): the elbow picked where her wrist bends least (elbow_pick), in place of the hint above,
        // the eyes' push below and the swing for the twist further down (each weighed in the pick; session 47: the hint
        // above is the pick's natural place, the elbow swung from it as the wrist needs); SH3_IK_OFF's 65536 leaves
        // 0.1.11's elbow (the rig's before and after)
        const Vec3* const hinge = rest_arm && !ik_off(16384) ? hinge_dir(h) : nullptr;
        const bool hinge_known = hinge != nullptr;
        bool picked = false;
        const bool pick_on = rest_arm && !ik_off(65536) && !vk_on;
        // 0.1.12 (owners 216-217): the elbow where VRArmIK puts it (vrarmik_elbow), in place of all of the above and
        // below. One guard of our own stays, 0.1.11's (session 28, vr332-vr336): VRArmIK's two turns of the elbow
        // for the hand's roll and bend are held back (builds 344-351: halved, up to 5 times and then left out; build
        // 352: to the most of them that does not) while they take the elbow within 18 cm of the eyes and nearer them
        // than VRArmIK's place before them; the place itself is VRArmIK's. Two
        // more of ours, told apart from the port (the cross-check, session 48): the wrist's limit below, and the
        // pole's ease further down, which takes the elbow to its place at most 15 degrees a frame round its circle
        // (as at 72 a second) as it does every elbow here, so a place gone round at once is reached in a few frames.
        bool vk_used = false;
        // (session 55) whether that ease held the elbow back this frame (it is still going round to its place): the
        // forearm's twist below then catches up more slowly, so the two turns together stay within a frame's 25
        // degrees (vr1215 frames 8367-8370: going round 275 degrees with her hand still, the twist bone turned 26-27)
        bool pole_swinging = false;
        if (vk_on && !ghost) {
            const UAxes ax = chest_axes(B);
            const float a1 = length(B[el].o - S), a2 = length(B[hd].o - B[el].o);
            const Vec3 t = ax.to(want.o - S);
            // her hand's turn as drawn, from VRArmIK's T pose hand (target.rotation: VRArmIK draws its hand at
            // target.rotation * handStartRotation, setHandRotation), whose hands in its prefabs (RightArm.prefab,
            // LeftArm.prefab: the fingers spread along z at y 0, the index and thumb forward) are palm down: x along the
            // arm (her right hand's out to its fingers, her left's back from them), y out of the back of the hand, z
            // their cross, the thumb's side. So VRArmIK's elbow answers the hand as seen, as its users judged it. (Its
            // demo feeds it each controller turned a quarter round its up, PoseManager.prefab, which puts y at the
            // controller's top, the thumb's side of the real hand: that hand drawn palm down. SH3_IK_OFF's 1048576 takes
            // that frame instead, y the thumb's side and z out of the palm, for comparing.)
            const Vec3 al = ax.to(normalized(apply_dir(want, sk.along[h])));
            const Vec3 bk = ax.to(normalized(apply_dir(want, sk.palm[h]))) * -1.0f;
            const Vec3 hx = normalized(h == kRight ? al : al * -1.0f);
            const Vec3 hy = normalized(bk - hx * dot(bk, hx));
            const Quat qh = ik_off(1048576) ? quat_of_columns(hx, cross(hx, hy), hy * -1.0f)
                                            : quat_of_columns(hx, hy, cross(hx, hy));
            const float ir0 = st.vk_right[h], if0 = st.vk_fwd[h];
            const bool reset = rt_frame - st.vk_frame[h] > 2;
            // (the cross-check, session 48: past her reach VRArmIK's arm is straight and gives no side to bend to;
            // in Unity its shoulder moves out instead, ShoulderPoser's dislocation, so its hand stays within 0.995 of
            // the arm: VRArmIK's elbow is taken there, along the same line)
            const float tl = length(t), treach = 0.995f * (a1 + a2);
            const Vec3 tv = tl > treach ? t * (treach / tl) : t;
            const VkOut o = vrarmik_elbow(tv, qh, st.vk_qa[h], a1, a2, h == kLeft, st.vk_right[h], st.vk_fwd[h],
                                          frame_dt(), reset);
            st.vk_frame[h] = rt_frame;
            const Vec3 eyes_c = ax.to(eyes_w - S);
            const float d0 = length(o.elbow0 - eyes_c);
            // Build 352 (build 351's runs, vr994 and vr998 frames 7670-7681: the handgun's other hand still, VRArmIK's
            // turn for the hand's bend near half a turn, 173 degrees, held to half for the eyes; as it passed 180 and
            // came back, half of it went from 87 degrees one way to 90 the other and back, her elbow's place half a turn
            // round its circle at once, and her elbow swung there and back in 11 frames at the pole's 15 degrees a
            // frame, her forearm's twist bone turning 28 degrees in a frame; and the halving itself, 100% or 50% from
            // one frame to the next as her elbow crossed 18 cm, moved her elbow by half the turn at once): VRArmIK's
            // turn is followed across +-180 degrees from frame to frame (taken anew after a gap, and back within +-180
            // wherever it is kept whole, where both are the same turn), and the share kept is the most of it (bisected
            // to 1/256) that leaves her elbow 18 cm from the eyes or no nearer than VRArmIK's place before its turns
            // (the guard's rule, as before), so the share changes as her elbow's place does, not by halves.
            const float turn = reset ? o.turn : st.vk_turn_u[h] + vk::signed_euler(o.turn - st.vk_turn_u[h]);
            auto at_k = [&](float kk) { return rotate(vk::angle_axis(turn * kk, o.axis), o.elbow0); };
            const float need = std::min(keep_eyes, d0);
            Vec3 Ec = o.elbow;
            float k = 1.0f;
            int halved = 0;
            // Session 55 (vr1218/vr1219 frames 8396-8412, the left-handed shotgun in both hands lowered from the eyes:
            // VRArmIK's turn for the hand's bend, past 150 degrees, took its place round to the far side of the eyes;
            // the share kept went from 76% to the whole turn at once as that place came 18 cm clear of them, and her
            // elbow went round through the eyes to it at the pole's 15 degrees a frame, her forearm 9.5 cm from them
            // and her elbow 24 cm over her shoulder): the share kept is the most of the turn whose whole way round
            // from VRArmIK's place keeps her elbow that far from the eyes, walked every 5 degrees of it and bisected
            // where it first comes within (half a centimetre spared), not only where it ends.
            if (std::fabs(turn) > 1e-3f) {
                const int n = std::max(4, (int)std::ceil(std::fabs(turn) / 5.0f));
                const float within = need - 0.005f * kU;
                float lo = 0.0f, hi = -1.0f;
                for (int i = 1; i <= n; i++) {
                    const float m = (float)i / (float)n;
                    if (length(at_k(m) - eyes_c) < within) {
                        hi = m;
                        break;
                    }
                    lo = m;
                }
                if (hi > 0.0f) {
                    for (int i = 0; i < 8; i++) {
                        const float m = 0.5f * (lo + hi);
                        if (length(at_k(m) - eyes_c) >= within) lo = m;
                        else hi = m;
                    }
                    k = lo, halved = 1, Ec = at_k(k);
                }
            }
            st.vk_turn_u[h] = halved ? turn : vk::signed_euler(turn);
            // Session 50 (build 348's left-handed run, vr950 frames 8288-8297: the shotgun's pump hand, VRArmIK's turns
            // held to none for the eyes and its own place still 16 cm from them, her forearm 15.5): the guard above
            // only keeps VRArmIK's turns from bringing her elbow nearer the eyes than its own place, and nothing moved
            // that place. So 0.1.7's rule for the unpicked arm (below: turned toward down and out round the
            // shoulder-hand line until 18 cm clear of the eyes, or as far from them as it gets) moves it too, before the
            // wrist's limit, which takes no place nearer the eyes than this one within 18 cm of them. (Build 351: her
            // forearm's, fore_eyes above, in place of her elbow's.)
            // Session 55 (vr1219 frames 8396-8411: VRArmIK's own place for that bent hand, its turns held for the eyes,
            // nearly straight up, her elbow 24 cm over her shoulder with her hand at it or below; the wrist's limit
            // below takes no place higher than VRArmIK's own, so it stayed): the same turn down and out also takes an
            // elbow that is more than 8 cm higher over her shoulder than her hand (or than her shoulder, her hand below
            // it), the chicken wing the arm check counts (session 49: an elbow may rise as high as her hand is). Each
            // place is weighed by how far it is short of both (the forearm 18 cm from the eyes, the elbow 8 cm over
            // her hand's height), the least taken, as far as it is clear of both.
            float pushed_from = 0.0f, pushed_to = 0.0f, raised_from = 0.0f, raised_to = 0.0f;
            {
                Vec3 E = S + ax.from(Ec);
                const float hand_up = std::max(0.0f, dot(want.o - S, ax.U)), up_ok = hand_up + 0.08f * kU;
                auto short_of = [&](const Vec3& e, float d) {
                    return std::max(0.0f, keep_eyes - d) + std::max(0.0f, dot(e - S, ax.U) - up_ok);
                };
                const float was = fore_eyes(E), was_up = dot(E - S, ax.U) - hand_up;
                float best = short_of(E, was);
                if (best > 0.0f) {
                    const Vec3 h0 = normalized(E - S), away = normalized(Vec3{0, 1, 0} * 0.8f + out * 0.6f);
                    float best_d = was, best_up = was_up;
                    for (int i = 1; i <= 10; i++) {
                        const Vec3 mixed = lerp(h0, away, 0.1f * i);
                        if (length(mixed) < 1e-3f || !joint_for(S, want.o, a1, a2, kArmStretch, normalized(mixed), E))
                            continue;
                        const float d = fore_eyes(E), s = short_of(E, d);
                        if (s < best) Ec = ax.to(E - S), best = s, best_d = d, best_up = dot(E - S, ax.U) - hand_up;
                        if (s <= 0.0f) break;
                    }
                    if (best_d > was + 0.005f * kU) pushed_from = was, pushed_to = best_d;
                    if (was_up > 0.08f * kU && best_up < was_up - 0.005f * kU) raised_from = was_up, raised_to = best_up;
                }
            }
            if (pushed_to > 0.0f || raised_from > 0.0f) {
                static int told[2] = {0, 0}, last[2] = {-10, -10};
                if (rt_frame - last[h] > 1 && told[h] < 12) {
                    told[h]++;
                    if (pushed_to > 0.0f)
                        rt_log("VR body: frame %d: her %s forearm kept clear of the eyes: at VRArmIK's place %.0f cm from "
                               "them, now %.0f (her elbow turned down and out)%s", rt_frame, h ? "right" : "left",
                               pushed_from / kU * 100.0f, pushed_to / kU * 100.0f,
                               told[h] == 12 ? "; no more of these lines for this arm" : "");
                    if (raised_from > 0.0f)
                        rt_log("VR body: frame %d: her %s elbow kept from over her hand: at VRArmIK's place %.0f cm higher "
                               "over her shoulder than her hand (or her shoulder), now %.0f (turned down and out)%s",
                               rt_frame, h ? "right" : "left", raised_from / kU * 100.0f, raised_to / kU * 100.0f,
                               told[h] == 12 ? "; no more of these lines for this arm" : "");
                }
                last[h] = rt_frame;
            }
            // 0.1.12 (owner 217: "joint constraints", "natural wrist rotation", "No ... broken wrists"; build 344's
            // players' poses, vr889: with VRArmIK's elbow alone her wrist bent back 61 degrees with the gun turned right
            // 45 (0.1.11: 32), and toward the thumb 48 with it tipped up 45, where a wrist takes about 20; VRArmIK turns
            // its elbow for the wrist only past 54 degrees of one bend and not at all for the other): her wrist's range
            // as a joint limit on VRArmIK's elbow, as IK limits a joint through the elbow's place round the
            // shoulder-hand line, its swivel (Tolani, Goswami and Badler, "Real-time inverse kinematics techniques for
            // anthropomorphic limbs", Graphical Models 2000). (Builds 344-346: VRArmIK's place stood while her wrist was
            // within its ease there (toward the palm or back 50 degrees, to the side 22: the ellipse elbow_try weighs
            // from). Past it, her elbow went round its circle to the nearest place where the wrist was within its
            // ease; failing that, VRArmIK's place stood if the wrist was within its most there (70 toward the palm, 60
            // back, 30 to the side), else the nearest place where it was, else where it was least past it: see
            // session 49 below for what is weighed now.) No place is taken nearer her eyes than 18 cm, deeper in her
            // trunk or higher over her shoulder than VRArmIK's own (session 49: or than her hand). SH3_IK_OFF's
            // 2097152 leaves VRArmIK's place as it
            // is.
            // Session 49 (build 345's runs, vr922-vr925: the wrist alone was weighed, and on the left-handed shotgun the
            // limit took places that turned her forearm 250 degrees from the game's middle, its skin flipping across
            // the 200 degree wrap, with her upper arm's turn onto its hinge held at 120 degrees one way and then the
            // other; and with no place within the wrist's most it swung her elbow 120 degrees round for a little
            // less): the forearm's turn and the elbow's hinge are joint limits too. No place is taken that bends her
            // elbow further off its hinge than VRArmIK's own place does, nor (builds 346 and 347; since 348 weighed, and
            // a flip of her forearm's skin not taken: see the hinge's hold below) one that turns her forearm further
            // past its range (80 degrees each way from the game's middle at ease, as elbow_try weighs
            // it) than VRArmIK's own place does (and, in build 346 only, none
            // further round than 90 degrees from it). Build 341 weighed the wrist against the natural place instead,
            // and the wrist won: the elbow went to the edge of its window in every hold close to the face (vr836), with
            // no place there excluded for the eyes, the trunk, a raised elbow, the forearm's turn or the hinge.
            // Session 49 (build 346's runs, vr930-vr933): "the nearest place within its ease" left her wrist at the
            // edge of its ease, bent back 38 degrees with the gun turned right 45 (0.1.11: 32) where a little further
            // round it bends 22, and 62 in the hold close in at the edge of its most where 45 was further round; and
            // it was not continuous: with the shotgun shouldered and her hand still, VRArmIK's place came back within
            // the wrist's ease as her collar settled, the limit let go of a place 90 degrees round, and her elbow swung
            // 17 cm in six frames (vr933 frame 7573). Builds 347-348 weighed each place round the circle as a posture is,
            // each joint by the square of its share of its range at ease (reach postures predicted by least
            // discomfort: Jung, Kee and Chung, "Upper body reach posture prediction for ergonomic evaluation models",
            // International Journal of Industrial Ergonomics 16, 1995): her wrist against its ease, and her elbow's
            // swing from VRArmIK's place against 90 degrees (SH2_UEVR swings its elbow 75 at most; elbow_pick held
            // ours to 90), so VRArmIK's place, whose swing weighs nothing, stands wherever her wrist is easy there, and
            // a swing past 90 is taken only for a wrist eased by more than the swing weighs (the one-handed handgun:
            // 141 round, as build 345 took it, its wrist 35 for 43 to 65 held to 90 in 346). The whole circle is
            // weighed, the least taken, the place taken last frame kept while it weighs within a tenth of the least.
            // A wrist bends less toward the thumb than toward the
            // little finger, 20 and 30 degrees at most (the American Academy of Orthopaedic Surgeons' norms: Greene
            // and Heckman, "The Clinical Measurement of Joint Motion", 1994); at ease, the same share of each, 15 and
            // 22 (it was 22 and 30 either way). Build 349 (session 50) weighs the wrist by its joint-limit strain
            // against those norms' whole range instead (wrist_strain; the weighing below says why), and a place within
            // the wrist's range always before one past it (build 350: the wrist's and her forearm's turn's, each within
            // its own).
            int wl_tier = 0;
            float wl_deg = 0.0f;
            if (!ik_off(2097152)) {
                const Vec3 to = want.o - S;
                const float Ls = a1 + a2;
                float d = length(to);
                const Vec3 dir = d > 1e-3f ? to * (1.0f / d) : Vec3{0, 1, 0};
                d = std::clamp(d, 0.15f * Ls, 0.999f * Ls);
                const float alg = (a1 * a1 - a2 * a2 + d * d) / (2.0f * d);
                const float rr = std::sqrt(std::max(0.0f, a1 * a1 - alg * alg));
                const Vec3 Cc = S + dir * alg, E0w = S + ax.from(Ec);
                Vec3 e1 = E0w - S;
                e1 = e1 - dir * dot(e1, dir);
                if (rr > 0.005f * kU && length(e1) > 1e-3f) {
                    e1 = normalized(e1);
                    const Vec3 e2 = cross(dir, e1);
                    const Bone ch0[4] = {B[sh], B[el], B[sk.forearm[h]], B[hd]};
                    const Vec3* hg = hinge;
                    const float mid = twist_mid(h);
                    // (build 351: her forearm's distance from the eyes, fore_eyes, in place of her elbow's)
                    const float up0 = dot(E0w - S, ax.U), eye0 = fore_eyes(E0w);
                    // (session 49, build 346's left-handed runs, vr936: the steel pipe and the maul held up across her,
                    // her hand 28 cm over her shoulder, every place but VRArmIK's own over her shoulder and so not taken,
                    // her wrist bent 86 and 88 degrees to the side where 0.1.11's elbow, raised toward the hand, left it
                    // 18 and 28) an elbow may rise over her shoulder as high as her hand is: only a low hand with the
                    // elbow raised over it is a chicken wing (as the arm check counts it)
                    const float up_most = std::max({0.0f, up0, dot(want.o - S, ax.U)});
                    const float trunk0 = length(E0w - nearest_on(B[kPelvis].o, B[kNeck].o, E0w));
                    struct Wv {
                        bool ok = false;
                        int why = 0;  // (session 49, SH3_WL_LOG) why a place is not taken: see the log below
                        // (build 349) the wrist's strain there (wrist_strain: -1 past its range) and its share of the
                        // range (1 at its edge)
                        float strain = -1.0f, share = 1e9f, tw_past = 0.0f, over = 0.0f, fl = 0.0f, dv = 0.0f, tw = 0.0f;
                    };
                    // (session 49) VRArmIK's own place's hinge hold, which no place taken may pass (set from eval(0)
                    // below; eval(0) itself is never held back by it). Build 347's runs (vr940 frame 7450, the shotgun
                    // shouldered, her hand still 54 frames): the forearm's turn held to VRArmIK's own the same way let
                    // go of the place taken when VRArmIK's own twist, near half a turn, was measured the other way round
                    // (-199 then 160 degrees), and her elbow went back, her forearm's twist flipping over (26 degrees in
                    // a frame). Now no place is taken whose twist would flip her forearm's skin over (past 200 degrees
                    // from the game's middle, taken the other way round), and the turn past its range is weighed below.
                    float over0 = 1e9f;
                    auto eval = [&](float phi) {
                        Wv r;
                        const Vec3 E = Cc + (e1 * std::cos(phi) + e2 * std::sin(phi)) * rr;
                        const float ey = fore_eyes(E);
                        if (ey < keep_eyes && ey < eye0 - 0.002f * kU) return r.why = 1, r;
                        if (dot(E - S, ax.U) > up_most + 0.002f * kU) return r.why = 2, r;
                        const float tr = length(E - nearest_on(B[kPelvis].o, B[kNeck].o, E));
                        if (tr < 0.13f * kU && tr < trunk0 - 0.002f * kU) return r.why = 3, r;
                        Bone ch[4] = {ch0[0], ch0[1], ch0[2], ch0[3]};
                        float over = 0.0f;
                        chain_solve(ch, want.o, E - S, kArmStretch, hg, &over);
                        float fl = 0, dv = 0, bd = 0, tw = 0;
                        bool flips = false;
                        if (!wrist_of(ch, h, want, mid, st.twist_prev[h], fl, dv, bd, tw, &flips)) return r.why = 4, r;
                        r.fl = fl, r.dv = dv, r.tw = tw;
                        // the turn past its range weighed as it goes on from last frame (a twist taken the other way
                        // round weighs as far as it really turned, not less for the flip)
                        const float tw_on = flips ? (tw > 0.0f ? tw - 360.0f : tw + 360.0f) : tw;
                        r.tw_past = std::max(0.0f, std::fabs(tw_on) - 80.0f), r.over = over;
                        if (flips && phi != 0.0f) return r.why = 5, r;
                        if (r.over > over0 + 1.0f * kPi / 180.0f) return r.why = 6, r;
                        r.ok = true;
                        // (build 349) the wrist's strain against its range (wrist_strain: toward the palm 80, back 70,
                        // toward the thumb 20, toward the little finger 30; sk.across, dev's +, is the index finger's
                        // side of her right hand and the little finger's of her left)
                        r.strain = wrist_strain(h, fl, dv, &r.share);
                        return r;
                    };
                    const Wv v0 = eval(0.0f);
                    over0 = v0.over;
                    // (session 49) SH3_WL_LOG=N, every Nth frame: her wrist at places every 15 degrees round the
                    // elbow's circle from VRArmIK's (0), or why the limit would not take that place, so its choice can
                    // be read (the arm log's "the wrist's limit" says which it took)
                    static int wl_log = -2, wl_logged = 0;
                    if (wl_log == -2) wl_log = getenv("SH3_WL_LOG") ? atoi(getenv("SH3_WL_LOG")) : 0;
                    if (wl_log > 0 && rt_frame % wl_log == 0 && wl_logged < 3000) {
                        wl_logged++;
                        char buf[1024];
                        int n = 0;
                        for (int k = -12; k <= 12 && n < (int)sizeof buf - 40; k++) {
                            const Wv w = k == 0 ? v0 : eval(k * 15.0f * kPi / 180.0f);
                            n += w.ok ? snprintf(buf + n, sizeof buf - n, " %d:%.0f/%.0f/%.0f", k * 15, w.fl, w.dv, w.tw)
                                      : snprintf(buf + n, sizeof buf - n, " %d:x%d", k * 15, w.why);
                        }
                        rt_log("VR wl: frame %d: %s: round the elbow's circle from VRArmIK's place (degrees: her wrist "
                               "toward the palm/to the side/the forearm's twist, or x and why not: 1 the eyes, 2 raised, "
                               "3 her trunk, 4 not measured, 5 her forearm's skin would flip over, 6 the hinge):%s",
                               rt_frame, h ? "right" : "left", buf);
                    }
                    if (v0.ok) {
                        // each place weighed: the wrist's strain there (wrist_strain, build 349; builds 347-348: its
                        // bend as a share of an ease of our own, squared), the elbow's swing from VRArmIK's place as a
                        // share of 90 degrees, squared, and (build 348) her forearm's turn past its range (80 degrees
                        // each way from the game's middle at ease, as elbow_try weighs it) as a share of 80, squared:
                        // free within its range as a joint is. A place within the wrist's range always weighs less
                        // than any past it (1000 more, those weighed by how far past: their share squared), so the
                        // limit holds her wrist within its range wherever any place round the circle can. The whole
                        // circle (session 49, build 346's runs: held to 90 degrees round, the one-handed handgun's wrist
                        // bent 43 to 65 where 141 round it bent 35, as build 345 took it), 6 degrees a step, then 3
                        // each side of the least.
                        // Session 50 (build 348's runs, vr949 and vr950: the handgun held one-handed bent her wrist back
                        // 62 degrees, 0.1.11's elbow 49, 347's 35): against an ease of 50, squared, a wrist at the edge
                        // of its range weighed 1.5 and her elbow swung 135 round 2.25, so the wrist bent back as far as
                        // a wrist goes; the joint-limit cost weighs a wrist 62 back 4 and one 32 toward the palm and 20
                        // toward the little finger 0.7, so the swing that eases it is taken.
                        // Session 50 (build 349's runs, vr956 frame 12800: the free left hand hanging with the
                        // flamethrower held in the right, VRArmIK's place leaving her wrist 51 degrees toward the little
                        // finger, the one place round the circle with the wrist within its range 135 degrees round, her
                        // forearm turned 150 from the game's middle there, 70 past its own range, and her elbow, going
                        // round to it, over her shoulder for four frames): her forearm's turn is a joint with a range
                        // too (80 degrees each way from the game's middle, as weighed here since build 348), so "within
                        // range" is the wrist within its range and the forearm within its own; a place past either is
                        // weighed with those past (there VRArmIK's place 2.9, the wrist at the edge of its range 45
                        // round 1.3: that is taken, its forearm 22 from the middle).
                        const float swing = 0.5f * kPi;
                        // 0.1.16 (owner 264, "dont bend stupidly with two hand grips"; vr1848 and vr1864 frames
                        // 7702-7732, the other hand taking hold of the handgun: her main hand turned as the gun settled
                        // into its two-handed place, VRArmIK's place went round its circle 150 degrees from one frame to
                        // the next and back (its turn for the hand's roll flipping), and the place taken went with it:
                        // her main elbow 26 cm round and back in 30 frames): on a two-handed hold the swing is weighed
                        // from a place of the hold's own, measured round the circle from straight down (not from
                        // VRArmIK's place): from where her elbow was as the take began, easing to where a two-handed
                        // hold's elbow hangs, down and a little out (two_hang_share: the main arm over about a quarter
                        // of a second, the other with its hand's take); last frame's place is kept by that measure too.
                        // So her elbow goes as low as her wrist's range lets it, the same place for the same hold, and
                        // nothing VRArmIK flips moves it. (Build 431 put the main elbow at the hanging place whatever
                        // her wrist: the handgun's, the submachine gun's, the pipe's and the katana's main wrists went
                        // from 46-91% of their range to 112-217%, vr1858 against vr1843. The other arm's still hangs
                        // there, below, its wrist past its range at every place round the circle as before.)
                        float phi_ref = 0.0f, abs_e1 = 0.0f;
                        bool two_ref = false;  // (the swing weighed from the hold's own place)
                        bool two_abs = false;
                        Vec3 a1v{}, a2v{};
                        {
                            const Vec3 dn = Vec3{0, 1, 0} - dir * dot(Vec3{0, 1, 0}, dir);
                            const float wh = two_hang_share(h);
                            if (length(dn) > 1e-3f) {
                                a1v = normalized(dn), a2v = cross(dir, a1v);
                                abs_e1 = std::atan2(dot(e1, a2v), dot(e1, a1v));
                                Vec3 hd = normalized(Vec3{0, 1, 0} + out * kTwoHangOut);
                                hd = hd - dir * dot(hd, dir);
                                if (wh > 0.001f && length(hd) > 1e-3f) {
                                    const float hang_abs = std::atan2(dot(hd, a2v), dot(hd, a1v));
                                    if (two_wh_last[h] <= 0.001f)
                                        two_ref_start[h] = two_abs_known[h] ? two_abs_last[h] : abs_e1;
                                    const float ref_abs =
                                        two_ref_start[h] + wrap_angle(hang_abs - two_ref_start[h]) * std::min(1.0f, wh);
                                    phi_ref = wrap_angle(ref_abs - abs_e1), two_ref = true;
                                    two_abs = two_abs_known[h];
                                }
                            }
                            two_wh_last[h] = wh;
                            two_hold_t[h] = wh > 0.001f ? two_hold_t[h] + frame_dt() : 0.0f;
                        }
                        constexpr float kPastRange = 1000.0f;
                        auto within = [](const Wv& w) { return w.strain >= 0.0f && w.tw_past <= 0.0f; };
                        const float swk_past = 1.0f - 0.9f * std::clamp((two_hold_t[h] - 0.4f) / 0.5f, 0.0f, 1.0f);
                        auto weigh = [&](const Wv& w, float phi) {
                            if (!w.ok) return 1e9f;
                            // (build 447, vr1941 and vr1947 frame 10828: the steel pipe in both hands, every place
                            // round the circle past range, her wrist or her forearm's turn; weighed whole from the
                            // hanging place, 85 degrees round, the swing held her main elbow where her wrist was drawn
                            // 107% of its range, 0.1.15 91%, a place 21 degrees round weighing 0.25 less for her wrist
                            // and forearm) on a two-handed hold, past range, the swing from the hold's own place
                            // weighs a tenth: her wrist and forearm first, the swing only between places alike for them.
                            // (Build 448, vr1948: weighed so from the take on, as the other hand took the handgun her
                            // forearm's turn went 7 degrees past its range for 30 frames and her main elbow followed
                            // its ease 7 cm round and 9 cm back, and on the shotgun's take it rose 9 cm higher on its
                            // way: the whole swing for the take's first 0.4 seconds, as 446, then a tenth by 0.9.)
                            const float sw = wrap_angle(phi - phi_ref) / swing;
                            const float swk = two_ref && !within(w) ? swk_past : 1.0f;
                            const float rest = swk * sw * sw + (w.tw_past / 80.0f) * (w.tw_past / 80.0f);
                            // (build 450, owner 265-266: "why are the elbows so close together", "other vr games
                            // with examples for arm/elbow positions for two handing"; the power isosceles stance's
                            // shooting elbow points out, its support elbow down, as VRArmIK's own elbow, from a study
                            // of what players find natural, put the handgun's main elbow 64 degrees out, where the
                            // limit took it 57 in toward her body, her wrist at 41-49% of its range, vr1954 frame
                            // 7810) on a two-handed hold, within range, her wrist's strain weighs a twentieth: her
                            // elbow goes out toward the stance until her wrist nears the edge of its range (the
                            // joint's cost still rising without bound there, so never past it)
                            return within(w) ? w.strain * (two_ref ? 0.05f : 1.0f) + rest
                                             : kPastRange + w.share * w.share + rest;
                        };
                        constexpr int kSteps = 30;
                        const float step = kPi / kSteps;
                        float best_phi = 0.0f, best_j = weigh(v0, 0.0f);
                        Wv best_v = v0;
                        auto try_at = [&](float phi) {
                            if (std::fabs(phi) > kPi + 1e-4f) return;
                            const Wv w = eval(phi);
                            const float j = weigh(w, phi);
                            if (j < best_j) best_j = j, best_phi = phi, best_v = w;
                        };
                        for (int i = 1 - kSteps; i <= kSteps; i++)
                            if (i != 0) try_at(i * step);
                        if (phi_ref != 0.0f) try_at(phi_ref);  // (0.1.16: the two-handed hold's own place)
                        const float coarse = best_phi;
                        try_at(coarse - 0.5f * step);
                        try_at(coarse + 0.5f * step);
                        // the place taken last frame kept while it weighs within a tenth of the least (no flicking
                        // between two about as good; not after a gap), compared only with places alike within the
                        // wrist's range or alike past it (build 349: a place past it is never kept over one within)
                        const float last =
                            two_abs ? wrap_angle(two_abs_last[h] - abs_e1) : st.wl_deg[h] * kPi / 180.0f;
                        if (!reset && last != best_phi) {
                            const Wv w = last == 0.0f ? v0 : eval(last);
                            const float j = weigh(w, last);
                            const bool past_j = j >= kPastRange, past_b = best_j >= kPastRange;
                            const float base = past_b ? kPastRange : 0.0f;
                            if (w.ok && past_j == past_b && j - base <= (best_j - base) * 1.1f + 0.01f)
                                best_j = j, best_phi = last, best_v = w;
                            // Build 352 (build 351's door run, vr999 frames 7378-7390, as build 350's vr993: her free
                            // left hand still at her side, the place taken 48 degrees round with her forearm turned 79.9
                            // degrees from the game's middle; at 80.1 it counted past range, the place within it 165
                            // degrees round was taken and her elbow swung there over 11 frames with her hand still, and
                            // back when that one's wrist reached its own edge, 29 times in the run): a place taken last
                            // frame that has gone just past range (its wrist no more than 5% past its range's edge,
                            // its forearm's turn no more than 5 degrees past its own) goes to the nearest place within
                            // range at most 30 degrees round from it (3 degrees a step, each way) before any further
                            // round, and with none there it is kept, a little past, rather than swung far. One further
                            // past its range goes to the best place, as before.
                            const float far = wrap_angle(best_phi - last);
                            if (w.ok && !within(w) && within(best_v) && std::fabs(far) > 30.5f * kPi / 180.0f &&
                                w.share <= 1.05f && w.tw_past <= 5.0f) {
                                float near_phi = last, near_j = j;
                                Wv near_v = w;
                                for (int s = 1; s <= 10; s++) {
                                    float bj = 1e9f, bp = 0.0f;
                                    Wv bv;
                                    for (int sg = -1; sg <= 1; sg += 2) {
                                        const float phi = last + sg * s * 3.0f * kPi / 180.0f;
                                        if (std::fabs(phi) > kPi + 1e-4f) continue;
                                        const Wv e = eval(phi);
                                        const float ej = weigh(e, phi);
                                        if (e.ok && within(e) && ej < bj) bj = ej, bp = phi, bv = e;
                                    }
                                    if (bj < 1e8f) {
                                        near_j = bj, near_phi = bp, near_v = bv;
                                        break;
                                    }
                                }
                                best_j = near_j, best_phi = near_phi, best_v = near_v;
                            }
                        }
                        // 0.1.16 (owner 264, "dont bend stupidly with two hand grips"; the rig's two-handed holds,
                        // builds 434-444): on a two-handed hold (either arm; the other arm is then hung below) the
                        // elbow goes on from the place it took last frame, measured round from straight down, as a
                        // real arm's does, and never goes round to a far place because it weighs a little less or
                        // because its own has gone. Taken anew each frame, the best place round the circle went to
                        // the other side of it: as the other hand took hold of the handgun, its place gone past
                        // range by the forearm's turn for 20 frames, her main elbow 27 cm round and back (vr1870);
                        // the handgun turned 14 degrees to the left, from 62 degrees round toward her body to 73 out
                        // toward her side, 30 cm in 14 frames, its own place still within range but weighing more
                        // (vr1889, vr1898); raised toward the eyes, its place bringing her forearm within 18 cm of
                        // them, 140 degrees round over her shoulder (vr1904); the shotgun turned, back and forth
                        // between two places 110 degrees apart every two frames (vr1889). Now:
                        //   - last frame's place no longer to be taken (her forearm before the eyes, her elbow into
                        //     her trunk or raised over her hand, her forearm's skin flipping over, the hinge): the
                        //     nearest that can be at most 30 degrees round (3 a step, each way; within range first);
                        //     with none, the best place as before;
                        //   - past range (her wrist's, or her forearm's turn): the nearest place within range at most
                        //     30 degrees round;
                        //   - otherwise downhill from it: to a neighbouring place 3 degrees round that weighs less,
                        //     and on while one does, 30 degrees a frame at most (her elbow drawn there over a few
                        //     frames, 8 degrees a frame at most), so it stays in the trough of least strain it is in
                        //     and follows it as the hands and VRArmIK's place turn, never going round to a far one
                        //     (build 445 went 1.5 degrees a frame: vr1935 frames 8320-8390, the shotgun's take, VRArmIK's
                        //     place turning 2.5 a frame, her main elbow was left out level at her side and her wrist
                        //     folded 100 to 175 degrees toward the palm, where 435 took places 60 to 75 round, beside
                        //     her body, the wrist 25 toward the palm and 45 to the side);
                        //   - past range for more than 0.4 seconds (longer than a take's turn, vr1870's 20 frames)
                        //     with a place within range elsewhere round the circle, or one weighing clearly less (by
                        //     0.15: a wrist's share of its range squared): toward it, at most 3 degrees a frame (a
                        //     glide, not a swing; build 441, vr1910 frames 8060-8100: the handgun raised and lowered,
                        //     her elbow left over her shoulder with her wrist bent back 72 degrees).
                        // (Builds 441-444 kept a place a little past range (half the wrist's range, 50 degrees of the
                        // forearm's turn) and moved it only within those bounds: on the katana's and the beam saber's
                        // two-handed holds, where every place round the circle is past range, the wrist easing toward
                        // the forearm's turn's limit, her main elbow stayed where it took hold, her wrist drawn 123%
                        // and 128% of its range, where 435 took the least strained place, 83% and 85% (vr1917,
                        // vr1922, vr1928; vr1934 frame 11305: from -60 to 135 degrees round, the wrist 33% to 270%
                        // of its range as her forearm's turn went 99 past its own to within it).)
                        const bool two_keep = two_wh_last[h] > 0.001f;
                        if (two_keep && two_abs && !reset) {
                            const float sc = std::clamp(frame_dt() * 72.0f, 0.5f, 3.0f);
                            float phi = last;
                            Wv v = last == 0.0f ? v0 : eval(last);
                            bool have = v.ok;
                            if (!v.ok) {
                                float ok_phi = 0.0f;
                                Wv ok_v;
                                bool in = false, any = false;
                                for (int s = 1; s <= 10 && !in; s++)
                                    for (int sg = -1; sg <= 1 && !in; sg += 2) {
                                        const float p = wrap_angle(last + sg * s * 3.0f * kPi / 180.0f);
                                        const Wv e = eval(p);
                                        if (e.ok && within(e))
                                            phi = p, v = e, in = true;
                                        else if (!any && e.ok)
                                            ok_phi = p, ok_v = e, any = true;
                                    }
                                if (in)
                                    have = true;
                                else if (any)
                                    phi = ok_phi, v = ok_v, have = true;
                            } else {
                                bool in = within(v);
                                if (!in)
                                    for (int s = 1; s <= 10 && !in; s++)
                                        for (int sg = -1; sg <= 1 && !in; sg += 2) {
                                            const float p = wrap_angle(last + sg * s * 3.0f * kPi / 180.0f);
                                            const Wv e = eval(p);
                                            if (e.ok && within(e)) phi = p, v = e, in = true;
                                        }
                                two_past_t[h] = in ? 0.0f : two_past_t[h] + frame_dt();
                                if (phi == last) {
                                    float jv = weigh(v, last);
                                    if (!in && two_past_t[h] > 0.4f && best_phi != last &&
                                        (within(best_v) || best_j < jv - 0.15f)) {
                                        const float stp = 3.0f * kPi / 180.0f * sc;
                                        const float p =
                                            wrap_angle(last + std::clamp(wrap_angle(best_phi - last), -stp, stp));
                                        const Wv e = eval(p);
                                        if (e.ok) phi = p, v = e;
                                    } else
                                        for (int s = 0; s < 10; s++) {
                                            float np = phi, nj = jv;
                                            Wv nv = v;
                                            for (int sg = -1; sg <= 1; sg += 2) {
                                                const float p = wrap_angle(phi + sg * 3.0f * kPi / 180.0f);
                                                const Wv e = eval(p);
                                                const float je = weigh(e, p);
                                                if (e.ok && je < nj - 0.005f) np = p, nv = e, nj = je;
                                            }
                                            if (np == phi) break;
                                            phi = np, v = nv, jv = nj;
                                        }
                                }
                            }
                            if (have) best_phi = phi, best_v = v, best_j = weigh(v, phi);
                        } else
                            two_past_t[h] = 0.0f;
                        if (best_phi != 0.0f) {
                            Ec = ax.to(Cc + (e1 * std::cos(best_phi) + e2 * std::sin(best_phi)) * rr - S);
                            wl_deg = best_phi * 180.0f / kPi;
                            wl_tier = within(best_v) ? 1 : 3;
                        }
                        if (length(a1v) > 0.5f)  // (0.1.16: the place taken, round from straight down)
                            two_abs_last[h] = wrap_angle(abs_e1 + best_phi), two_abs_known[h] = true;
                    }
                }
            }
            // 0.1.15 (owner 260, the 0.1.14 video: her left arm on the handgun's two-hand grip, its forearm across the
            // view from far out at her side: "the elbow shouldn't really be sticking out to the left so much. It should
            // kind of be lower, a more natural looking elbow point, like most games where you're holding it"): VRArmIK
            // put that elbow 98 degrees round from straight down (out level with the shoulder), and the wrist's limit
            // above, with the hand wrapped round the main fist past its range at every place round the circle (22 to 91
            // degrees to the side, vr1803 frame 7800), took the least past, 45 degrees round from it. As most games pose
            // a two-handed hold, her other arm on the weapon's second grip (combat_two_hand_ease, 0 off it to 1 on it)
            // has its elbow turned from there toward down and a little out round the shoulder-hand line, 60% of the way
            // (less where that would bring her forearm nearer the eyes than 18 cm or her elbow into her trunk).
            // 0.1.16 (owner 264: "make sure elbows look proper and dont bend stupidly with two hand grips"; vr1848, the
            // rig's two-handed holds seen whole from outside: her left elbow on the handgun's second grip went 10 cm
            // from one place to another and back with both hands still (the wrist's limit taking one place round its
            // circle, then another, her wrist at the edge of its range at every place), and as her other hand took
            // hold her main elbow swung 26 cm round its circle and back over 40 frames, her main hand still, 0.1.15's
            // vr1814 the same): on a two-handed hold the other arm's elbow hangs as a two-handed hold's does, down and a
            // little out, wherever VRArmIK and the wrist's limit left it (one place for a hold, nothing to swing
            // between; its wrist past its range at every place round the circle as before), farther out only where that
            // would bring her forearm nearer the eyes than 18 cm or her elbow into her trunk; with none of those clear,
            // 0.1.15's share of the way from where they left it. It goes with its hand's take (two_hang_share). The
            // main arm's elbow is weighed from the same hanging place by the wrist's limit above, so it hangs as low
            // as her wrist's range lets it (build 431 hung it here too: its wrist past its range on four weapons).
            // (Build 436 hung it only where the wrist's limit found no place within its range, weighing it from the
            // hanging place as the main arm otherwise: vr1882, the handgun's other forearm then went out level at her
            // side, as 0.1.14's did, wherever its wrist found a place within range, and her elbow went 13-15 cm between
            // the two as her hands moved. Build 435's runs, hung throughout: the other wrist past its range on the
            // steel pipe left-handed, 122% where 0.1.15 had 94%, and the left-handed submachine gun's at 100%; see the
            // release notes' Known for now.)
            if (h == off_hand()) {
                const float w2 = two_hang_share(h);
                if (w2 > 0.001f) {
                    const Vec3 E1 = S + ax.from(Ec), h0 = normalized(E1 - S);
                    const float ey1 = fore_eyes(E1), tr1 = length(E1 - nearest_on(B[kPelvis].o, B[kNeck].o, E1));
                    auto clear_of_eyes = [&](const Vec3& E2) {
                        const float ey = fore_eyes(E2), tr = length(E2 - nearest_on(B[kPelvis].o, B[kNeck].o, E2));
                        return !((ey < keep_eyes && ey < ey1 - 0.002f * kU) || (tr < 0.13f * kU && tr < tr1 - 0.002f * kU));
                    };
                    bool hung = false;
                    for (const float o : {kTwoHangOut, 1.1f, 1.4f, 1.8f}) {
                        const Vec3 mixed = lerp(h0, normalized(Vec3{0, 1, 0} + out * o), w2);
                        Vec3 E2;
                        if (length(mixed) < 1e-3f ||
                            !joint_for(S, want.o, a1, a2, kArmStretch, normalized(mixed), E2) || !clear_of_eyes(E2))
                            continue;
                        Ec = ax.to(E2 - S);
                        hung = true;
                        break;
                    }
                    const Vec3 low = normalized(Vec3{0, 1, 0} + out * kTwoHangOut);
                    for (const float share : {0.6f, 0.45f, 0.3f, 0.15f}) {
                        if (hung) break;
                        const Vec3 mixed = lerp(h0, low, share * w2);
                        Vec3 E2;
                        if (length(mixed) < 1e-3f ||
                            !joint_for(S, want.o, a1, a2, kArmStretch, normalized(mixed), E2) || !clear_of_eyes(E2))
                            continue;
                        Ec = ax.to(E2 - S);
                        break;
                    }
                }
            }
            st.wl_tier[h] = wl_tier, st.wl_deg[h] = wl_deg;
            hint = ax.from(Ec);
            vk_used = true;
            st.vk_base[h] = o.base, st.vk_near[h] = o.near_w, st.vk_dr[h] = o.dr, st.vk_df[h] = o.df;
            st.vk_kept[h] = k, st.vk_halved[h] = halved;
            st.vk_elbow0[h] = S + ax.from(o.elbow0);
            // the elbow round its circle from straight down toward the outside (degrees), for the log
            {
                const Vec3 n = normalized(t), arm_dir = h == kLeft ? Vec3{-1, 0, 0} : Vec3{1, 0, 0};
                Vec3 dn = Vec3{0, -1, 0} - n * dot(Vec3{0, -1, 0}, n);
                Vec3 e = Ec - n * dot(Ec, n);
                Vec3 ou = arm_dir - n * dot(arm_dir, n);
                if (length(dn) > 1e-3f && length(e) > 1e-3f) {
                    dn = normalized(dn);
                    ou = ou - dn * dot(ou, dn);
                    st.vk_swivel[h] = length(ou) > 1e-3f ? std::atan2(dot(e, normalized(ou)), dot(e, dn)) * vk::kDeg
                                                         : 0.0f;
                }
            }
            if (halved > 0) {
                static int told[2] = {0, 0}, last[2] = {-10, -10};
                if (rt_frame - last[h] > 1 && told[h] < 12) {
                    told[h]++;
                    rt_log("VR body: frame %d: her %s elbow's turns for the hand (VRArmIK's %.0f and %.0f degrees) "
                           "held to %.0f%%: they would have taken it within %.0f cm of the eyes%s", rt_frame,
                           h ? "right" : "left", o.dr, o.df, k * 100.0f, keep_eyes / kU * 100.0f,
                           told[h] == 12 ? "; no more of these lines for this arm" : "");
                }
                last[h] = rt_frame;
            }
            // testing: SH3_VK_LOG=N, every N frames each arm's VRArmIK sums, in and out, for tools/vrarmik_check.py
            // (the same steps in Python from VRArmIK.cs: the port checked to the number)
            static int vk_log = -2, vk_logged = 0;
            if (vk_log == -2) vk_log = getenv("SH3_VK_LOG") ? atoi(getenv("SH3_VK_LOG")) : 0;
            if (vk_log > 0 && rt_frame % vk_log == 0 && vk_logged < 3000) {
                vk_logged++;
                const Quat& qa = st.vk_qa[h];
                rt_log("VR vk: frame %d: %s: t %.4f %.4f %.4f qh %.6f %.6f %.6f %.6f qa %.6f %.6f %.6f %.6f u %.4f l %.4f "
                       "dt %.6f ir %.4f if %.4f reset %d -> base %.4f near %.4f dr %.4f df %.4f elbow0 %.4f %.4f %.4f "
                       "elbow %.4f %.4f %.4f kept %.3f collar %.4f %.4f %.4f L %.4f wrist %d %.1f",
                       rt_frame, h ? "right" : "left", tv.x, tv.y, tv.z, qh.x, qh.y, qh.z, qh.w, qa.x, qa.y, qa.z, qa.w,
                       a1, a2, frame_dt(), ir0, if0, reset ? 1 : 0, o.base, o.near_w, o.dr, o.df, o.elbow0.x,
                       o.elbow0.y, o.elbow0.z, o.elbow.x, o.elbow.y, o.elbow.z, k, st.vk_off[h].x, st.vk_off[h].y,
                       st.vk_off[h].z, st.vk_L[h], wl_tier, wl_deg);
            }
        }
        if (pick_on && !ghost) {
            // Session 47: the pick's natural place is 0.1.11's elbow whole: the hint above, turned down and out until
            // 18 cm clear of the eyes as 0.1.7 does below for the unpicked arm (the elbow swung from it by 0.35 of the
            // wrist's own pick, 26 degrees at most, and tried only within 45 degrees of it round its circle: elbow_pick)
            Vec3 natural = normalized(hint);
            {
                const float a1 = length(B[el].o - S), a2 = length(B[hd].o - B[el].o);
                Vec3 E;
                if (joint_for(S, want.o, a1, a2, kArmStretch, natural, E) && length(E - eyes_w) < keep_eyes) {
                    const Vec3 h0 = natural, away = normalized(Vec3{0, 1, 0} * 0.8f + out * 0.6f);
                    float best_d = length(E - eyes_w);
                    for (int i = 1; i <= 10; i++) {
                        const Vec3 mixed = lerp(h0, away, 0.1f * i);
                        if (length(mixed) < 1e-3f ||
                            !joint_for(S, want.o, a1, a2, kArmStretch, normalized(mixed), E))
                            continue;
                        const float d = length(E - eyes_w);
                        if (d > best_d) natural = normalized(mixed), best_d = d;
                        if (d >= keep_eyes) break;
                    }
                }
            }
            Vec3 ph;
            if (elbow_pick(B, h, want, kArmStretch, hinge, eyes_w, natural,
                           ghost, ph))
                hint = ph, picked = true;
        }
        // (session 43, the IK review's D3: the ghost copy takes the shown arm's eased pick below, so it is not picked
        // again for it: 30 tries of the arm a frame thrown away)
        if ((pick_on || vk_on) && ghost && st.hint_valid[h]) picked = true;
        // (D5 made 0.1.11's swing for the hand's twist none while the elbow was picked; session 47: the pick's natural
        // place takes that swing itself, elbow_pick, and keeps st.swivel eased as below, so the pick and 0.1.11's arm
        // go on from the same swing when one gives way to the other)
        if (!picked && !vk_used) {
            const float a1 = length(B[el].o - S), a2 = length(B[hd].o - B[el].o);
            Vec3 E;
            if (joint_for(S, want.o, a1, a2, kArmStretch, hint, E) && length(E - eyes_w) < keep_eyes) {
                const float was = length(E - eyes_w);
                const Vec3 h0 = normalized(hint), away = normalized(Vec3{0, 1, 0} * 0.8f + out * 0.6f);
                Vec3 best = hint;
                float best_d = was;
                for (int i = 1; i <= 10; i++) {
                    const Vec3 mixed = lerp(h0, away, 0.1f * i);
                    if (length(mixed) < 1e-3f || !joint_for(S, want.o, a1, a2, kArmStretch, normalized(mixed), E))
                        continue;
                    const float d = length(E - eyes_w);
                    if (d > best_d) best = normalized(mixed), best_d = d;
                    if (d >= keep_eyes) break;
                }
                hint = best;
                // logged as each stretch of it starts, 12 times an arm (the rig's grips313: one hold's frames had
                // used up a shared 8 lines, and the katana's right elbow then went unsaid)
                static int told[2] = {0, 0}, last[2] = {-10, -10};
                if (!ghost && best_d > was + 0.005f * kU) {
                    if (rt_frame - last[h] > 1 && told[h] < 12) {
                        told[h]++;
                        rt_log("VR body: frame %d: her %s elbow kept clear of the eyes: it would have come %.0f cm from "
                               "them, now %.0f (turned down and out)%s", rt_frame, h ? "right" : "left",
                               was / kU * 100.0f, best_d / kU * 100.0f,
                               told[h] == 12 ? "; no more of these lines for this arm" : "");
                    }
                    last[h] = rt_frame;
                }
            }
        }
        const Bone& chest = B[kChest];
        const Vec3 local = normalized(local_dir(chest, hint));
        if (!ghost) {
            if (!st.hint_valid[h] || rt_frame - st.hint_frame[h] > 2) st.hint_local[h] = local, st.hint_valid[h] = true;
            st.hint_frame[h] = rt_frame;
            // (0.1.12: the pick follows the hand closer.) Session 45 (the review's R3): eased as an angle about the
            // shoulder-to-hand line, the elbow going round its circle; a lerp of the two directions cut through that
            // line on a jump near a half turn, and the elbow flipped across in a frame or two. Only the pole's part
            // across that line counts (solve_two), so that part is what is kept.
            // (0.1.12: VRArmIK's elbow not eased: its own two turns for the hand are, over 80 ms; its place is drawn
            // as it is, only the 15 degrees a frame most below kept, for a pole gone round its circle at once)
            // 0.1.14 (the owner's 0.1.13 video, the elbow twitching and snapping; the headset's arm check: turns of 13
            // degrees in a frame): VRArmIK's place eased too (30 a second, about 33 ms), so a place that changes from
            // one frame to the next (the wrist's limit weighing two places alike) no longer twitches the elbow; and
            // swung round at most 8 degrees a frame as at 72 a second (576 a second, an arm's own quick swing), not 15.
            const float t = vk_used ? ease(30.0f) : ease(picked ? 40.0f : 25.0f);
            const Vec3 ax = normalized(local_dir(chest, want.o - S));
            Vec3 p = st.hint_local[h] - ax * dot(st.hint_local[h], ax), n = local - ax * dot(local, ax);
            const float lp = length(p), ln = length(n);
            if (length(ax) > 0.5f && lp > 1e-3f && ln > 1e-3f) {
                p = p * (1.0f / lp), n = n * (1.0f / ln);
                const float ang = std::atan2(dot(cross(p, n), ax), dot(p, n));
                // (vr722's arm checks: her upper arm turned 98 degrees in a frame, the pick gone round its circle as
                // a hit turned her chest under a still hand) at most 15 degrees a frame as at 72 a second (1080 a
                // second, past any arm's own swing): a jump round the circle swings the elbow round in a few frames
                const float fr = std::clamp(frame_dt() * 72.0f, 0.5f, 3.0f),
                            most = (vk_used ? 8.0f : 15.0f) * kPi / 180.0f * fr;
                float go = ang * t;
                // Session 50 (build 349, vr953 frames 7695-7704: the controller tipped up 60 degrees at once with her hand
                // close before the face; the wrist's limit took a place half a turn round her elbow's circle, and her
                // elbow, going round the shorter way at 15 degrees a frame, passed 14 cm from the eyes, her forearm across
                // the view; vr956 frames 12801-12804: the free hand's elbow, going round 135 degrees, over her shoulder
                // with the hand low): VRArmIK's elbow, swung round its circle over more than a frame, goes round the way
                // that keeps it where the wrist's limit lets it be: no nearer the eyes than 18 cm, no deeper in her trunk
                // than 13 cm from her spine, no higher over her shoulder than her hand (each as far as the places it
                // goes from and to allow: where one of them is nearer, the way may come as near as it). Each way is
                // walked every 10 degrees on the circle the elbow lies on (the shoulder-hand line's, as solve_two puts
                // it) and weighed by how far it goes past those at its worst; the longer way is taken only when the
                // shorter goes past them by half a centimetre or more and the longer by a centimetre less.
                if (vk_used && std::fabs(go) > most) {
                    const Vec3 to_h = want.o - S;
                    const float dh = std::clamp(length(to_h), 0.15f * L, 0.999f * L);
                    const Vec3 dirw = normalized(to_h);
                    const float al = (l1 * l1 - l2 * l2 + dh * dh) / (2.0f * dh);
                    const float rr = std::sqrt(std::max(0.0f, l1 * l1 - al * al));
                    const Vec3 up_w{0.0f, -1.0f, 0.0f};  // (the game's y is down)
                    auto at = [&](float a, Vec3& E) {
                        Vec3 side = apply_dir(chest, rotate(axis_angle(ax, a), p));
                        side = side - dirw * dot(side, dirw);
                        if (length(side) < 1e-4f) return false;
                        E = S + dirw * al + normalized(side) * rr;
                        return true;
                    };
                    auto trunk_d = [&](const Vec3& E) { return length(E - nearest_on(B[kPelvis].o, B[kNeck].o, E)); };
                    float eyes_ok = keep_eyes, trunk_ok = 0.13f * kU, up_ok = std::max(0.0f, dot(to_h, up_w));
                    for (const float a : {0.0f, ang}) {
                        Vec3 E;
                        if (!at(a, E)) continue;
                        eyes_ok = std::min(eyes_ok, fore_eyes(E));  // (build 351: her forearm's, not the elbow's)
                        trunk_ok = std::min(trunk_ok, trunk_d(E));
                        up_ok = std::max(up_ok, dot(E - S, up_w));
                    }
                    auto walk = [&](float way) {
                        float worst = 0.0f;
                        const int steps = std::max(1, (int)std::ceil(std::fabs(way) / (10.0f * kPi / 180.0f)));
                        for (int i = 1; i < steps; i++) {
                            Vec3 E;
                            if (!at(way * (float)i / (float)steps, E)) continue;
                            worst = std::max(worst, std::max(0.0f, eyes_ok - fore_eyes(E)) +
                                                        std::max(0.0f, trunk_ok - trunk_d(E)) +
                                                        std::max(0.0f, dot(E - S, up_w) - up_ok));
                        }
                        return worst;
                    };
                    const float other = ang > 0.0f ? ang - 2.0f * kPi : ang + 2.0f * kPi;
                    const float ws = walk(ang);
                    if (ws >= 0.005f * kU) {
                        const float wo = walk(other);
                        if (wo + 0.01f * kU <= ws) {
                            go = other;
                            static int told[2] = {0, 0}, last[2] = {-10, -10};
                            if (rt_frame - last[h] > 1 && told[h] < 12) {
                                told[h]++;
                                rt_log("VR body: frame %d: her %s elbow swung %.0f degrees round the longer way, clear of "
                                       "the eyes, her trunk and over her shoulder: the shorter way (%.0f) goes %.1f cm past "
                                       "them, this one %.1f%s",
                                       rt_frame, h ? "right" : "left", std::fabs(other) * 180.0f / kPi,
                                       std::fabs(ang) * 180.0f / kPi, ws / kU * 100.0f, wo / kU * 100.0f,
                                       told[h] == 12 ? "; no more of these lines for this arm" : "");
                            }
                            last[h] = rt_frame;
                        }
                    }
                }
                pole_swinging = std::fabs(go) > most;
                st.hint_local[h] = normalized(rotate(axis_angle(ax, std::clamp(go, -most, most)), p));
            } else
                st.hint_local[h] = normalized(lerp(st.hint_local[h], local, t));
        }
        hint = apply_dir(chest, st.hint_valid[h] ? st.hint_local[h] : local);
        // (session 52: where the weapon took her shoulder to be this frame, ik_arm_reach's, for the log below)
        const Vec3 shoulder_was = st.shoulder_t[h];
        const bool shoulder_known = st.reach_frame[h] >= 0 && rt_frame - st.reach_frame[h] <= 2;
        if (!ghost) st.shoulder_w[h] = S, st.reach_u[h] = 0.999f * kArmStretch * L, st.reach_frame[h] = rt_frame;
        // (0.1.12) ... and from the head in tracking space, so the next frame's weapon finds it where her body is then
        // (walking with the stick moves the world, not her body under the eyes: the world's place was a frame behind)
        if (!ghost && map_ready()) st.shoulder_t[h] = tracking_point(S) - fi.head.position;
        float roll = 0.0f;
        {
            // (session 45: the drawn arm's turn onto its hinge kept from last frame's, solve_two's `keep`)
            const bool keep = !ghost && hinge_known && rt_frame - st.hinge_w_frame[h] <= 2;
            // (session 46: the first frame with the hinge known, the arm drawn last frame without it, eased in too)
            const bool ease_first = !ghost && hinge_known && !keep && rt_frame - st.solved_frame[h] <= 2;
            Vec3 kept;
            solve_two(B, sh, el, hd, want.o, hint, kArmStretch, hinge, &roll,
                      keep ? &st.hinge_w[h] : nullptr, hinge_known ? &kept : nullptr, ease_first);
            if (!ghost && hinge_known) st.hinge_w[h] = kept, st.hinge_w_frame[h] = rt_frame;
            if (!ghost) st.solved_frame[h] = rt_frame;
        }
        if (!ghost) st.hinge_roll_deg[h] = roll * 180.0f / kPi;
        // Session 52 (build 353's vr1013: the shotgun's other hand drawn 1.9 to 2.3 cm short of its pump for 15 frames,
        // its arm straight, while the weapon was held back toward her by what that arm lacked, sh3vr_combat.cpp): a hand
        // drawn more than 1 cm off its place is logged with how far that place lay from her shoulder against what her arm
        // reaches, and how far her shoulder was from where the weapon took it to be (last frame's, ik_arm_reach)
        if (!ghost && map_ready()) {
            const float off = length(B[hd].o - want.o) / kU;
            static int told[2] = {0, 0}, last[2] = {-10, -10};
            if (off > 0.01f && told[h] < 40 && rt_frame - last[h] > 4) {
                told[h]++, last[h] = rt_frame;
                const float moved =
                    shoulder_known ? length(tracking_point(S) - (fi.head.position + shoulder_was)) * 100.0f : -1.0f;
                rt_log("VR body: frame %d: her %s hand drawn %.1f cm off its place: the place %.1f cm from her shoulder, "
                       "her arm reaching %.1f; her shoulder %.1f cm from where the weapon took it to be (-1: not known)%s",
                       rt_frame, h ? "right" : "left", off * 100.0f, length(want.o - S) / kU * 100.0f,
                       0.999f * kArmStretch * L / kU * 100.0f, moved,
                       told[h] == 40 ? "; no more of these lines for this hand" : "");
            }
        }
        // (session 49) her elbow as solved and her arm's lengths, for the other hand's turn on its grip next frame
        // (ik_wrist_for_pose)
        if (!ghost && map_ready()) {
            st.elbow_t[h] = tracking_point(B[el].o) - fi.head.position;
            st.pelvis_t[h] = tracking_point(B[kPelvis].o) - fi.head.position;
            st.neck_t[h] = tracking_point(B[kNeck].o) - fi.head.position;
            st.arm_l1_m[h] = length(B[el].o - S) / kU, st.arm_l2_m[h] = length(B[hd].o - B[el].o) / kU;
            st.elbow_t_frame[h] = rt_frame;
        }
        // 0.1.12 (owner 207's brief, section 9) the rig's grip debug view: her upper arm (yellow) and forearm (orange)
        // as solved, the elbow's pole from the shoulder (magenta, an upper arm long), the hand's target (cyan) and,
        // her hand short of it, a red line to it
        if (!ghost && grip_debug()) {
            const Vec3 St = tracking_point(S), Et = tracking_point(B[el].o), Wt = tracking_point(B[hd].o);
            grip_debug_line(St, Et, 0xffd000);
            grip_debug_line(Et, Wt, 0xff7000);
            grip_debug_line(St, tracking_point(S + normalized(hint) * l1), 0xff00ff);
            grip_debug_dot(tracking_point(want.o), 0x00e0ff);
            if (length(B[hd].o - want.o) > 0.005f * kU) grip_debug_line(Wt, tracking_point(want.o), 0xff0000);
            // (0.1.12, owner 217: "debug visualization for IK targets, joint constraints, grip anchors, and elbow
            // positions") with VRArmIK's arm: the circle the elbow can lie on (grey), VRArmIK's place before the
            // hand's turns (blue dot), the limit of its soft clamp (13 degrees from straight up, white tick), her
            // chest's axes at the shoulder (right red, up green, forward blue, 5 cm), and past the wrist the straight
            // forearm's line on (6 cm): green with the wrist within half its range, yellow within it, red past it
            // (build 349: wrist_strain's range, as last drawn; build 348: an ease and a most of our own; before it
            // VRArmIK's 54 degrees and 70)
            if (vk_used) {
                const UAxes ax = chest_axes(B);
                const Vec3 to = want.o - S;
                const float d = length(to), a1 = length(B[el].o - S), a2 = length(B[hd].o - B[el].o);
                if (d > 1.0f && d < a1 + a2) {
                    const Vec3 n = to * (1.0f / d);
                    const float along = (a1 * a1 - a2 * a2 + d * d) / (2.0f * d);
                    const float rad = std::sqrt(std::max(0.0f, a1 * a1 - along * along));
                    const Vec3 c = S + n * along;
                    Vec3 e1 = ax.U - n * dot(ax.U, n);
                    if (length(e1) < 1e-3f) e1 = ax.F - n * dot(ax.F, n);
                    e1 = normalized(e1);
                    const Vec3 e2 = normalized(cross(n, e1));
                    Vec3 prev{};
                    for (int i = 0; i <= 24; i++) {
                        const float a = kTwoPi * (float)i / 24.0f;
                        const Vec3 p = tracking_point(c + (e1 * std::cos(a) + e2 * std::sin(a)) * rad);
                        if (i > 0) grip_debug_line(prev, p, 0x808080);
                        prev = p;
                    }
                    // the soft clamp's 13 degrees round from straight up, toward the outside
                    const Vec3 out_w = ax.R * (h == kRight ? 1.0f : -1.0f);
                    const float sgn = dot(cross(n, e1), out_w) >= 0.0f ? 1.0f : -1.0f;
                    const float lim = 13.0f / vk::kDeg * sgn;
                    const Vec3 tick = c + (e1 * std::cos(lim) + e2 * std::sin(lim)) * rad;
                    grip_debug_line(tracking_point(tick), tracking_point(tick + (tick - c) * 0.25f), 0xffffff);
                }
                grip_debug_dot(tracking_point(st.vk_elbow0[h]), 0x3060ff);
                // (session 49) the wrist's limit moved her elbow round its circle: a dot where it went, cyan with the
                // wrist (build 350: and the forearm's turn) within its range there, magenta still past it (build 349)
                if (st.wl_tier[h] > 0) grip_debug_dot(tracking_point(B[el].o), st.wl_tier[h] == 1 ? 0x00ffff : 0xff00a0);
                const Vec3 St0 = tracking_point(S);
                grip_debug_line(St0, tracking_point(S + ax.R * (0.05f * kU)), 0xff3030);
                grip_debug_line(St0, tracking_point(S + ax.U * (0.05f * kU)), 0x30ff30);
                grip_debug_line(St0, tracking_point(S + ax.F * (0.05f * kU)), 0x3080ff);
                // her wrist as drawn (build 349): green within half its range (wrist_strain's share), yellow within
                // its range, red past it
                const Vec3 fd = normalized(B[hd].o - B[el].o);
                float share = 0.0f;
                const float strain = wrist_strain(h, st.pick_flex[h], st.pick_dev[h], &share);
                grip_debug_line(Wt, tracking_point(B[hd].o + fd * (0.06f * kU)),
                                strain < 0.0f ? 0xff4040 : share <= 0.5f ? 0x40ff40 : 0xffff40);
            }
        }
        if (!ghost) st.beyond[h] = length(B[hd].o - want.o) > (st.beyond_logged[h] ? 0.01f : 0.02f) * kU;
        // Her hand turned as the controller. Its twist about the forearm is measured from her rest pose's hand on this
        // forearm (a straight, unturned wrist), unwrapped against the last frame's (a hand turned on past half a turn
        // keeps turning the same way instead of flipping to the other side). Session 14 (owner 60): a forearm turns
        // about a quarter turn each way from there; what a hand asks past that is taken by the whole arm turning
        // about the line from the shoulder to the wrist (the elbow swinging round, as a shoulder turns with a palm
        // turned right up or down; eased, at most 60 degrees), and the rest spread along the forearm as a forearm
        // twists: 40 percent at the forearm bone (from the elbow), 85 at the twist bone (her wrist and watch), all of
        // it at the hand, so no one blend of her skin takes more than about half of it (session 9's 80 percent on the
        // twist bone, held to 90 degrees, left up to 90 degrees each in the forearm's middle and at the wrist: the
        // warped wrists of vr197's two-hand holds).
        const int fa = sk.forearm[h], tw = sk.twin[h];
        auto twist_now = [&](Vec3& axis, Vec3& p0) {
            const Bone untwisted = compose(sk.rel[hd], B[fa]);
            axis = normalized(B[hd].o - B[el].o);
            p0 = apply_dir(untwisted, sk.palm[h]);
            Vec3 p1 = apply_dir(want, sk.palm[h]);
            p0 = p0 - axis * dot(p0, axis);
            p1 = p1 - axis * dot(p1, axis);
            if (length(p0) < 1e-3f || length(p1) < 1e-3f) return 0.0f;
            p0 = normalized(p0);
            p1 = normalized(p1);
            const float raw = std::atan2(dot(cross(p0, p1), axis), dot(p0, p1));
            // on from last frame's (no flip past half a turn), but never more than 200 degrees from the middle of the
            // game's own range (session 14, vr199: unwrapped alone it ran on to 270 on the submachine gun's front grip)
            float t = st.twist_prev[h] + wrap_angle(raw - st.twist_prev[h]);
            const float mid = twist_mid(h), far_most = 200.0f * kPi / 180.0f;
            if (t - mid > far_most) t -= 2.0f * kPi;
            if (t - mid < -far_most) t += 2.0f * kPi;
            return t;
        };
        Vec3 axis, p0;
        float twist = twist_now(axis, p0);
        // (0.1.12: with the pick, in its natural place; with VRArmIK's arm, its turn of the elbow for the hand's roll)
        if (rest_arm && !ik_off(32768) && !picked && !vk_used) {
            // a forearm turns about a quarter turn each way from the middle of the game's own range
            const float kRange = 0.5f * kPi, kSwingMost = kPi / 3.0f;
            const float mid = twist_mid(h);
            const Vec3 line = normalized(B[hd].o - S);
            const float c = std::max(0.35f, dot(axis, line));
            const float over = (twist - mid) - std::clamp(twist - mid, -kRange, kRange);
            const float want_swing = std::clamp(over / c, -kSwingMost, kSwingMost);
            if (!ghost) st.swivel[h] += (want_swing - st.swivel[h]) * ease(8.0f);
            float swing = std::clamp(st.swivel[h], -kSwingMost, kSwingMost);
            // 0.1.7 (session 28, vr335: a hand turned past its range swung the elbow the most, 60 degrees, with both
            // hands raised before the face): the swing never takes the elbow into the eyes (within 18 cm, nearer than
            // it was): halved until it does not, so the hand's turn goes to the forearm instead
            {
                const Vec3 E0 = B[el].o;
                const float d0 = length(E0 - eyes_w), asked = swing;
                for (int i = 0; i < 5 && std::fabs(swing) > 1e-4f; i++) {
                    const float d = length(S + rotate(axis_angle(line, swing), E0 - S) - eyes_w);
                    if (d >= keep_eyes || d >= d0) break;
                    swing = i == 4 ? 0.0f : swing * 0.5f;
                }
                static int told[2] = {0, 0}, last[2] = {-10, -10};
                if (!ghost && std::fabs(swing) < std::fabs(asked) - 0.02f) {
                    if (rt_frame - last[h] > 1 && told[h] < 12) {
                        told[h]++;
                        rt_log("VR body: frame %d: her %s elbow's swing for the hand's turn held to %.0f degrees (it "
                               "asked %.0f): it would have come within %.0f cm of the eyes%s", rt_frame,
                               h ? "right" : "left", swing * 180.0f / kPi, asked * 180.0f / kPi,
                               keep_eyes / kU * 100.0f, told[h] == 12 ? "; no more of these lines for this arm" : "");
                    }
                    last[h] = rt_frame;
                }
            }
            if (!ghost) st.swivel_deg[h] = swing * 180.0f / kPi;
            if (std::fabs(swing) > 1e-4f) {
                turn_sub(B, sh, axis_angle(line, swing), S);
                twist = twist_now(axis, p0);
            }
        }
        if (!ghost) st.twist_prev[h] = twist;
        // LIST 49: the back of her wrist where her watch is, as the twist bone turns it (vr142: her watch's face sat
        // 45 degrees round from the back of her hand rolled 90 degrees)
        if (!ghost && length(p0) > 0.5f) st.watch_out[h] = p0 * -1.0f, st.watch_frame[h] = rt_frame;
        if (length(p0) > 0.5f && !ik_off(256)) {
            if (!ghost) st.twist_deg[h] = twist * 180.0f / kPi;
            // (session 45) her forearm drawn after the hand's twist by at most 20 degrees a frame (twist_drawn): on a
            // whole turn back past 200 degrees from the middle, or an elbow swung round, her forearm's skin turns
            // over in a few frames instead of in one; the ghost copy keeps the shown arm's lag. (Session 55: 12 a
            // frame while her elbow is still going round its circle, pole_swinging above: its 15 and the twist bone's
            // 85% of 20 made 26-27 degrees a frame on her forearm; 12 keeps them under 21.)
            float drawn = twist;
            {
                const float fr = std::clamp(frame_dt() * 72.0f, 0.5f, 3.0f),
                            most = (pole_swinging ? 12.0f : 20.0f) * kPi / 180.0f * fr;
                if (!ghost) {
                    // Session 60 (build 416; build 415's walk run, vr1652 frame 8585, as build 392's vr1459: her left
                    // arm's twist bone turned 32 degrees in a frame, her free hand still and 10 cm past her reach in
                    // the game's pick-up bend): her straight arm's roll eased 14 degrees a frame back onto its hinge
                    // (solve_two's keep) while the twist drawn went on with its whole turn back, 20 a frame the same
                    // way round her forearm, 85% of it on the twist bone: 14 and 17 together. Each was held to its own
                    // most, their sum to none. The step toward the hand's twist is now also held so that her forearm's
                    // own roll this frame and the step's share of it stay within 20 degrees a frame (as at 72 a
                    // second) on the twist bone and the forearm bone. It is only ever held back, never turned away from
                    // the hand's twist, so the drawn twist still only goes toward it.
                    float lo = -most, hi = most;
                    const int gap = rt_frame - st.twist_p0_frame[h];
                    const Vec3 al = normalized(local_dir(B[kChest], axis)), pl = local_dir(B[kChest], p0);
                    if (gap >= 1 && gap <= 2 && rt_frame - st.twist_drawn_frame[h] <= 2) {
                        Vec3 q = st.twist_p0_local[h] - al * dot(st.twist_p0_local[h], al);
                        Vec3 pp = pl - al * dot(pl, al);
                        if (length(q) > 1e-3f && length(pp) > 1e-3f) {
                            q = normalized(q), pp = normalized(pp);
                            const float roll = std::atan2(dot(cross(q, pp), al), dot(q, pp));
                            const float cap = 20.0f * kPi / 180.0f * fr;
                            for (const float share : {0.85f, 0.40f}) {
                                lo = std::max(lo, (-cap - roll) / share);
                                hi = std::min(hi, (cap - roll) / share);
                            }
                            lo = std::min(lo, 0.0f), hi = std::max(hi, 0.0f);
                        }
                    }
                    st.twist_p0_local[h] = pl, st.twist_p0_frame[h] = rt_frame;
                    if (rt_frame - st.twist_drawn_frame[h] > 2)
                        st.twist_drawn[h] = twist;
                    else
                        st.twist_drawn[h] += std::clamp(twist - st.twist_drawn[h], lo, hi);
                    st.twist_drawn_frame[h] = rt_frame;
                    drawn = st.twist_drawn[h];
                } else if (st.twist_drawn_frame[h] == rt_frame)
                    drawn = twist + (st.twist_drawn[h] - st.twist_prev[h]);
            }
            const float t = std::clamp(drawn, -kPi * 0.9f, kPi * 0.9f);
            const float t_hand = std::clamp(twist, -kPi * 0.9f, kPi * 0.9f);
            const Vec3 E = B[el].o;
            if (rest_arm) {
                const float at_forearm = 0.40f * t, at_twin = 0.85f * t;
                turn_sub(B, fa, axis_angle(axis, at_forearm), E);
                turn_sub(B, tw, axis_angle(axis, at_twin - at_forearm), E);
                if (!ghost) st.watch_out[h] = rotate(axis_angle(axis, at_twin), p0) * -1.0f;
                // 0.1.12 (owner 199; SH2_UEVR's lower-arm twist bones, MIT: a twist bone takes a share of the wrist's
                // bend, not its roll alone): what bend the elbow's pick leaves, a share of it on the twist bone too,
                // turned about the wrist, so her wrist's skin (blended between her hand and her forearm's bones)
                // bends over two joints instead of folding at one. SH3_BEND_SHARE (the rig): the share; SH3_IK_OFF's
                // 131072 leaves it out.
                // Session 43 (the IK review's D2): none by default. Her twist bone's origin is 3.8 cm from her
                // elbow, not at her wrist (report199b's rest arm), and most of her forearm's skin rides on it
                // (vr554's SH3_ARM_DIAG: 38 of 52 mid-forearm vertices): turned about the wrist, a 60 degree bend's
                // 0.35 moved that origin about 8 cm and bowed her forearm about 4 (and took its rows out of the rig's
                // forearm-against-weapon reading, ik_forearm_of_bone). SH2_UEVR's twist bones (MIT) sit at the wrist,
                // which hers do not; the elbow's pick (elbow_pick) is what keeps her wrist's bend small now.
                if (!ik_off(131072)) {
                    static float share = -1.0f;
                    if (share < 0.0f) {
                        const char* e = getenv("SH3_BEND_SHARE");
                        share = e ? std::clamp((float)atof(e), 0.0f, 0.8f) : 0.0f;
                    }
                    const Bone straight = compose(sk.rel[hd], B[fa]);
                    const Quat rest_turn = axis_angle(axis, t_hand - at_forearm);  // the hand's full twist on it
                    const Vec3 s_al = rotate(rest_turn, apply_dir(straight, sk.along[h]));
                    const Vec3 a = apply_dir(want, sk.along[h]);
                    const Quat bend = arc(s_al, a);
                    const float ang = quat_angle(bend);
                    if (share > 0.0f && ang > 1e-3f) {
                        const Quat part = slerp(Quat{}, bend, share);
                        turn_sub(B, tw, part, B[hd].o);
                        if (!ghost) st.watch_out[h] = rotate(part, st.watch_out[h]);
                    }
                    if (!ghost) st.bend_share_deg[h] = share * ang * 180.0f / kPi;
                }
            } else {
                // her rest pose unread: session 9's share on the twist bone alone
                const float half = std::clamp(drawn * 0.8f, -kPi * 0.5f, kPi * 0.5f);
                if (!ghost) st.watch_out[h] = rotate(axis_angle(axis, half), p0) * -1.0f;
                turn_sub(B, tw, axis_angle(axis, half), B[tw].o);
            }
        }
        if (!ghost) {
            // the wrist's bend: her rest pose's hand on this forearm (straight) against the controller's
            const Bone straight = compose(sk.rel[hd], B[fa]);
            st.wrist_bend_deg[h] = std::acos(std::clamp(dot(normalized(apply_dir(straight, sk.along[h])),
                                                            normalized(apply_dir(want, sk.along[h]))), -1.0f, 1.0f)) *
                                   180.0f / kPi;
            // (0.1.12) with VRArmIK's arm: the wrist's bend toward the palm or back and to the side on the arm drawn,
            // for the log and its range's count below (as the pick weighed them). (Session 49, build 349: with any
            // elbow, 0.1.11's too, for the pictures' log line, ik_wrist_split: build 348's handgun held close bent 63
            // degrees in all against 0.1.11's elbow's 48: back 60, at the edge of the wrist's range, where every place
            // bending it less in all bent it 45 to the side, half as far again as the side's range: the two compared
            // by the wrist's own range too.)
            {
                const Bone ch[4] = {B[sh], B[el], B[fa], B[hd]};
                float fl = 0, dv = 0, bd = 0, tw2 = 0;
                const float mid = twist_mid(h);
                st.drawn_split_ok[h] = wrist_of(ch, h, want, mid, st.twist_prev[h], fl, dv, bd, tw2);
                if (st.drawn_split_ok[h]) {
                    st.drawn_flex[h] = fl, st.drawn_dev[h] = dv;
                    if (vk_used) st.pick_flex[h] = fl, st.pick_dev[h] = dv, st.pick_twist[h] = tw2;
                }
                // (session 54: the forearm's line in the rest hand's own axes, wrist_of's straight wrist, for
                // ik_wrist_for_pose; it moves with her forearm, so it is the rest pose's own, whatever the arm's pose)
                const Bone untw = compose(sk.rel[sk.hand[h]], ch[2]);
                const Vec3 ax = ch[3].o - ch[1].o, axl = local_dir(untw, normalized(ax));
                if (length(ax) > 1e-3f && length(axl) > 1e-3f) {
                    st.wrist_axl[h] = normalized(axl), st.wrist_axl_ok[h] = true;
                    st.wrist_axl_sign[h] = dot(cross(untw.r[0], untw.r[1]), untw.r[2]) < 0.0f ? -1.0f : 1.0f;
                    static bool told[2];
                    if (!told[h]) {
                        told[h] = true;
                        // (the rest hand's own bend on her forearm, as wrist_of's reading starts from it: her rest
                        // along against the forearm's line, toward the palm and to the side)
                        const Vec3 al = normalized(sk.along[h]), pa = normalized(sk.palm[h]), ac = normalized(cross(al, pa));
                        const Vec3 u = st.wrist_axl[h];
                        rt_log("VR: frame %d: the %s hand's rest pose on her forearm: its along %.1f degrees off the "
                               "forearm's line (the forearm %.1f toward the palm, %.1f to the side in the hand's axes); "
                               "her wrist is read against it (wrist_of), its fit and turns too (session 54)",
                               rt_frame, h == kLeft ? "left" : "right",
                               std::acos(std::clamp(dot(u, al), -1.0f, 1.0f)) * 180.0f / kPi,
                               std::atan2(dot(u, pa), dot(u, al)) * 180.0f / kPi,
                               std::atan2(dot(u, ac), dot(u, al)) * 180.0f / kPi);
                    }
                }
            }
            // testing (session 14, owner 60): SH3_ARM_LOG=N logs each arm every N frames: the elbow's bend, the upper
            // arm's turn onto its hinge, the hand's twist from her rest pose and the elbow's swing for it, the wrist's bend
            // (session 46: SH3_ARM_LOG_FROM=F logs from frame F on, 2000 lines from there, with the frame's length as
            // 72ths of a second, the twist as drawn and the elbow's place in her chest's axes: the release set's arm
            // checks, vr763-vr765)
            static int arm_log = -2, arm_logged = 0, arm_from = 0;
            if (arm_log == -2) {
                arm_log = getenv("SH3_ARM_LOG") ? atoi(getenv("SH3_ARM_LOG")) : 0;
                arm_from = getenv("SH3_ARM_LOG_FROM") ? atoi(getenv("SH3_ARM_LOG_FROM")) : 0;
            }
            if (arm_log > 0 && rt_frame >= arm_from && rt_frame % arm_log == 0 &&
                arm_logged < (arm_from > 0 ? 2000 : 400)) {
                arm_logged++;
                const Vec3 u = normalized(B[el].o - B[sh].o), f = normalized(B[hd].o - B[el].o);
                rt_log("VR arm: frame %d: %s: elbow bent %.0f deg, upper arm turned %.0f deg onto its hinge (learned from "
                       "%d frames), hand twist %.0f deg (the game's middle %.0f, from %d frames; elbow swung %.0f deg for "
                       "it; forearm %.0f, twist bone %.0f; the game's shares %.2f %.2f), wrist bent %.0f deg, hand %.1f cm "
                       "off the controller%s", rt_frame, h ? "right" : "left",
                       std::acos(std::clamp(dot(u, f), -1.0f, 1.0f)) * 180.0f / kPi, st.hinge_roll_deg[h],
                       st.hinge_frames[main_hand() == kLeft && sk.arm_mirror_known ? 1 - h : h], st.twist_deg[h], twist_mid(h) * 180.0f / kPi,
                       st.center_frames[main_hand() == kLeft ? 1 - h : h],
                       st.swivel_deg[h], 0.40f * st.twist_deg[h], 0.85f * st.twist_deg[h], st.game_share_fa[h],
                       st.game_share_tw[h], st.wrist_bend_deg[h], length(B[hd].o - want.o) / kU * 100.0f,
                       rest_arm ? "" : " (rest pose unread: the game's arm)");
                if (arm_from > 0) {
                    const Vec3 el_l = local_dir(B[kChest], B[el].o - B[kChest].o) * (100.0f / kU);
                    rt_log("VR arm: frame %d: %s: the frame %.2f of 72ths, the twist drawn %.0f, the elbow at %.1f %.1f "
                           "%.1f cm on her chest, its pick from last frame's %d", rt_frame, h ? "right" : "left",
                           frame_dt() * 72.0f, st.twist_drawn[h] * 180.0f / kPi, el_l.x, el_l.y, el_l.z,
                           st.pick_prev[h] ? 1 : 0);
                }
                if (vk_used)
                    rt_log("VR arm: frame %d: %s: VRArmIK's elbow: %.0f deg round from straight down toward the outside "
                           "(its base angle %.0f, the near-shoulder fix %.2f, the hand's roll %.0f and bend %.0f, kept "
                           "%.0f%%%s); collar forward %.0f up %.0f; wrist toward the palm %.0f deg, to the side %.0f, twist "
                           "%.0f from the game's middle; the wrist's limit: %s, %.0f deg round its circle",
                           rt_frame, h ? "right" : "left", st.vk_swivel[h], st.vk_base[h], st.vk_near[h], st.vk_dr[h],
                           st.vk_df[h], st.vk_kept[h] * 100.0f, st.vk_halved[h] ? " for the eyes" : "", st.vk_cl_y[h],
                           -st.vk_cl_z[h], st.pick_flex[h], st.pick_dev[h], st.pick_twist[h],
                           st.wl_tier[h] == 1   ? "moved, the wrist and forearm there within their range"
                           : st.wl_tier[h] == 3 ? "moved, the wrist or forearm there still past its range"
                                                : "VRArmIK's place kept",
                           st.wl_deg[h]);
                if (picked) {
                    rt_log("VR arm: frame %d: %s: elbow picked for the wrist: toward the palm %.0f deg, to the side %.0f, "
                           "twist %.0f from the game's middle (weighed %.2f); %.0f deg of the bend on the twist bone",
                           rt_frame, h ? "right" : "left", st.pick_flex[h], st.pick_dev[h], st.pick_twist[h],
                           st.pick_cost[h], st.bend_share_deg[h]);
                    // (session 47) the pick's weights term by term, and its elbow's and forearm's nearest to the eyes
                    const float* tm = st.pick_terms[h];
                    rt_log("VR arm: frame %d: %s: the pick's weights: wrist %.2f, past its range %.2f, twist %.2f, off "
                           "the hinge %.2f, off its swung place %.2f, trunk %.2f, eyes %.2f, raised %.2f, last frame's "
                           "%.2f; the elbow %.0f cm from the eyes, the forearm %.0f; round from its natural place: the "
                           "wrist's own %.0f deg, swung %.0f, picked %.0f", rt_frame, h ? "right" : "left",
                           tm[0], tm[1], tm[2], tm[3], tm[4], tm[5], tm[6], tm[7], tm[8], st.pick_eye_cm[h],
                           st.pick_fore_cm[h], st.pick_wrist_deg[h], st.pick_swing_deg[h], st.pick_off_deg[h]);
                }
            }
            // Session 45 (owner 207's brief: a pose her arm cannot take is told, never met by stretching or bending her
            // past what an arm does): the elbow's best place still leaving her wrist past its range (build 349:
            // wrist_strain's, toward the palm 80 degrees, back 70, toward the thumb 20, toward the little finger 30,
            // joined as an ellipse; builds 345-348 took 70 and 60 for the first two, as elbow_try's most) is logged as
            // it starts and ends (40 changes an arm,
            // then every 50th) and counted in the 3600-frame line below. Her wrist is then drawn as bent as the
            // controller asks, the hand never off it: there the player's hand turns further than hers can from her
            // shoulder (session 45's sums: the handgun tipped up 45 degrees at the chest leaves 34-40 degrees to the
            // side on any elbow, the forearm 33 degrees from the shoulder-to-wrist line at most at that bend).
            if (picked || vk_used) {
                // (as the wrist's limit weighs it: wrist_strain's range)
                const bool past = wrist_strain(h, st.pick_flex[h], st.pick_dev[h], nullptr) < 0.0f;
                if (past) st.past_n[h]++;
                if (past != st.wrist_past[h]) {
                    st.wrist_past[h] = past;
                    static int changes[2];
                    if (changes[h] < 40 || changes[h] % 50 == 0)
                        rt_log("VR body: frame %d: her %s wrist %s (toward the palm %.0f degrees, to the side %.0f; "
                               "change %d)", rt_frame, h ? "right" : "left",
                               past ? (vk_used ? "past its range on the least strained elbow: the controller turned "
                                                 "further than her arm takes it"
                                               : "past its range on any elbow: the controller turned further than her "
                                                 "arm can")
                                    : "back within its range",
                               st.pick_flex[h], st.pick_dev[h], changes[h] + 1);
                    changes[h]++;
                }
            } else
                st.wrist_past[h] = false;
            // 0.1.12 (owner 199): the wrist's bend as played, for the headset's log: the most and the mean over each
            // 3600 frames (about 50 s at 72 Hz) an arm followed a controller, 40 lines at most
            if (st.wrist_bend_deg[h] == st.wrist_bend_deg[h]) {
                if (st.wrist_bend_deg[h] >= st.bend_most[h]) {
                    // (the rig's hands: at the head + (±0.2, -0.35, -0.3) turned with the head's yaw, plus rh_x rh_y
                    // rh_z; turned yaw * pitch * roll (xr_sim.cpp): the same here from the head's yaw)
                    const Vec3 hf = rotate(fi.head.orientation, Vec3{0, 0, -1});
                    const float hy = std::atan2(-hf.x, -hf.z);
                    const Quat back{0, -std::sin(hy * 0.5f), 0, std::cos(hy * 0.5f)};
                    const Pose& aim = fi.hand_aim[h];
                    const Vec3 d = rotate(back, aim.position - fi.head.position) -
                                   Vec3{h == kLeft ? -0.2f : 0.2f, -0.35f, -0.3f};
                    const Quat q = back * aim.orientation;
                    const Vec3 f = rotate(q, Vec3{0, 0, -1});
                    const float pitch = std::asin(std::clamp(f.y, -1.0f, 1.0f)), yaw = std::atan2(-f.x, -f.z);
                    const Quat yp = Quat{0, std::sin(yaw * 0.5f), 0, std::cos(yaw * 0.5f)} *
                                    Quat{std::sin(pitch * 0.5f), 0, 0, std::cos(pitch * 0.5f)};
                    const Vec3 r = rotate(conjugate(yp), rotate(q, Vec3{0, 1, 0}));
                    const float roll = std::atan2(-r.x, r.y), deg = 180.0f / kPi;
                    st.most_at[h][0] = d.x, st.most_at[h][1] = d.y, st.most_at[h][2] = d.z;
                    st.most_turn[h][0] = yaw * deg, st.most_turn[h][1] = pitch * deg, st.most_turn[h][2] = roll * deg;
                    st.most_weapon[h] = game.weapon;
                }
                st.bend_most[h] = std::max(st.bend_most[h], st.wrist_bend_deg[h]);
                st.bend_sum[h] += st.wrist_bend_deg[h];
                st.bend_n[h]++;
            }
            static int bend_told = 0;
            if (st.bend_n[h] >= 3600) {
                if (bend_told < 40) {
                    bend_told++;
                    const char* const s = h == kLeft ? "lh" : "rh";
                    rt_log("VR body: frame %d: her %s wrist bent %.0f degrees at most, %.0f on average, over the last %d "
                           "frames (%s; past its range in %d); at its most (%s in hand) the controller for the PC rig: "
                           "%s_x %.3f %s_y %.3f %s_z %.3f hand_yaw %.0f hand_pitch %.0f hand_roll %.0f", rt_frame,
                           h ? "right" : "left", st.bend_most[h], st.bend_sum[h] / st.bend_n[h], st.bend_n[h],
                           vk_used ? "VRArmIK's elbow" : picked ? "the elbow picked for it" : "0.1.11's elbow",
                           st.past_n[h],
                           weapon_name(st.most_weapon[h]), s, st.most_at[h][0], s, st.most_at[h][1], s,
                           st.most_at[h][2], st.most_turn[h][0], st.most_turn[h][1], st.most_turn[h][2]);
                }
                st.bend_most[h] = st.bend_sum[h] = 0.0f;
                st.bend_n[h] = 0;
                st.past_n[h] = 0;
            }
        }
    }
    // The hand at the controller (arms not following: the arm keeps the game's pose and the hand goes there alone).
    // Past her arm's reach her hand stays at the arm's end, turned as the controller (never pulled off the wrist);
    // no ghost for that (owner message 45: only a hand pushed into a surface). The ghost copy is only that hand.
    const Vec3 wrist = B[hd].o;
    B[hd] = want;
    if (opt.arms_follow && !ghost) B[hd].o = wrist;
    if (!ik_off(512))
        pose_fingers(B, h, curl, index_spread[h], thumb_spread[h], ghost ? nullptr : finger_joint_off[h],
                     ghost ? 0.0f : thumb_lane[h],  // (session 44: a ghost hand never wraps, nor its lane)
                     ghost || !thumb_posed[h] ? nullptr : &thumb_pose[h]);  // (session 57c: the thumb's own chain)
    // (the rig's grip debug view: her fingers' bones from each joint to the next, the thumb's green, its joints dots)
    if (!ghost && grip_debug() && !ik_off(512) && sk.fingers)
        for (int f = 0; f < 5; f++)
            for (int j = 0; j < 3; j++) {
                const Vec3 p = tracking_point(B[sk.finger[h][f][j]].o);
                if (f == kThumb) grip_debug_dot(p, 0x40ff40);
                if (j < 2)
                    grip_debug_line(p, tracking_point(B[sk.finger[h][f][j + 1]].o), f == kThumb ? 0x40ff40 : 0xe0e0e0);
            }
    // (session 45, the brief's section 9: the final transforms: her upper arm's, elbow's, forearm's, twist bone's and
    // hand's axes as drawn, 2.5 cm each, the bone's x red, y green, z blue)
    if (!ghost && grip_debug()) {
        const int bones[5] = {sk.shoulder[h], sk.elbow[h], sk.forearm[h], sk.twin[h], sk.hand[h]};
        const unsigned rgb[3] = {0xff4040, 0x40ff40, 0x4080ff};
        for (int b : bones) {
            const Vec3 o = tracking_point(B[b].o);
            for (int i = 0; i < 3; i++) grip_debug_line(o, o + normalized(tracking_dir(B[b].r[i])) * 0.025f, rgb[i]);
        }
    }
}

void footstep(int side, float strength) {
    if (opt.haptic_extra < 2) return;
    buzz(side, strength, 0.03f, 70.0f);
}

}  // namespace

// Session 57c: the one-axis thumb before (every joint about its bend axis, kThumbDeg a curl, kFingerBack's shares bent
// back) as a chain pose: the same turns about the same axis (a turn about the bend axis leaves it where it was, so each
// joint's about it as carried is about it at rest).
ThumbPose thumb_pose_of_curl(const float c3[3]) {
    float a[3];
    for (int j = 0; j < 3; j++) {
        const float c = std::isfinite(c3[j]) ? std::clamp(c3[j], kFingerBackMost, kThumbMost) : 0.0f;
        a[j] = c * kThumbDeg[j] * (c < 0 ? kFingerBack[0][j] : 1.0f);
    }
    ThumbPose t;
    t.abd = a[0], t.mcp_abd = a[1], t.ip_abd = a[2];
    return t;
}

// The game's own pose of her hand bone (world: the bone's local axes, unit, and its origin) in the frame it came, before
// VR moved it: the weapon's place against it is the game's own grip (sh3vr_combat.cpp, session 5).
bool ik_game_hand(int h, Vec3 axes[3], Vec3& origin, int& frame) {
    if (sk.state != 1 || anim_frame < 0 || h < 0 || h > 1) return false;
    const Bone& b = anim[sk.hand[h]];
    for (int i = 0; i < 3; i++) axes[i] = b.r[i];
    origin = b.o;
    frame = anim_frame;
    return true;
}

// Her hand bone for a controller grip pose, in tracking space (hand_at's way: her axes on the grip's, her middle
// knuckle at the grip's): the bone's local axes (unit) and its origin (metres).
bool ik_hand_bone_for_pose(int h, const Pose& pose, Vec3 axes[3], Vec3& origin) {
    if (sk.state != 1 || h < 0 || h > 1) return false;
    const float mx = h == kLeft ? -1.0f : 1.0f;
    const Quat q = pose.orientation;
    const Vec3 along = rotate(q, {0, -1, 0}), palm = rotate(q, {-mx, 0, 0}), across = cross(along, palm);
    const Vec3 la = sk.along[h], lp = sk.palm[h], lc = sk.across[h];
    axes[0] = along * la.x + palm * lp.x + across * lc.x;
    axes[1] = along * la.y + palm * lp.y + across * lc.y;
    axes[2] = along * la.z + palm * lp.z + across * lc.z;
    const Vec3 K = pose.position + rotate(q, grip_knuckle(h));
    const Vec3 k = sk.knuckle[h];
    origin = K - (axes[0] * k.x + axes[1] * k.y + axes[2] * k.z) * (1.0f / kU);
    return true;
}

// Her shoulder (tracking, metres) and how far her arm reaches from it to her hand bone (metres, the IK's stretch in), as
// the arm was last solved: a weapon held in both hands is kept where her other hand reaches its second grip (session 13,
// the owner: "BE SURE THE FUCKIN SMG LOOKS GOOD WHEN TWO HANDED").
// Session 52: a weapon's second grip for hand h this frame (a controller grip pose, tracking), before the weapon is held
// back toward her: her collar turns forward toward it when it is past her reach (arm_to)
void ik_reach_want(int h, const Pose& pose) {
    if (h < 0 || h > 1) return;
    st.reach_want[h] = pose, st.reach_want_frame[h] = rt_frame;
}

bool ik_arm_reach(int h, Vec3& shoulder, float& reach) {
    if (h < 0 || h > 1 || !opt.arms_follow || st.reach_frame[h] < 0 || rt_frame - st.reach_frame[h] > 2 ||
        st.reach_u[h] < 1.0f || !map_ready())
        return false;
    // 0.1.12 (owners 216-217: "Both hands must remain naturally attached to the weapon during movement"): last frame's
    // shoulder from this frame's head (her body hangs from the eyes; the stick moves the world under her, not her body
    // in the room): from the world's place it was a frame behind as she walked (up to about 4 cm at a run), so a
    // reaching hand stopped short of its grip or was held back too far
    shoulder = fi.head.position + st.shoulder_t[h];
    reach = st.reach_u[h] / kU;
    return true;
}

// The controller grip pose that puts her hand bone where `axes` (its local axes, tracking, unit) and `origin` (tracking,
// metres) say: the inverse of the above.
bool ik_pose_for_hand_bone(int h, const Vec3 axes[3], Vec3 origin, Pose& out) {
    if (sk.state != 1 || h < 0 || h > 1) return false;
    const float mx = h == kLeft ? -1.0f : 1.0f;
    const Vec3 la = sk.along[h], lp = sk.palm[h], k = sk.knuckle[h];
    const Vec3 along = normalized(axes[0] * la.x + axes[1] * la.y + axes[2] * la.z);
    Vec3 palm = axes[0] * lp.x + axes[1] * lp.y + axes[2] * lp.z;
    palm = normalized(palm - along * dot(palm, along));
    if (length(along) < 0.5f || length(palm) < 0.5f) return false;
    const Vec3 X = palm * -mx, Y = along * -1.0f, Z = cross(X, Y);
    out.orientation = quat_from_axes(X, Y, Z);
    const Vec3 K = origin + (axes[0] * k.x + axes[1] * k.y + axes[2] * k.z) * (1.0f / kU);
    out.position = K - rotate(out.orientation, grip_knuckle(h));
    return true;
}

// 0.1.12 (session 50, build 349): the wrist's strain for the other hand's turn on its grip, as the elbow's limit weighs it
float ik_wrist_strain(int h, float flex, float dev, float* share) { return wrist_strain(h, flex, dev, share); }

// 0.1.12 (session 49; owner 217: "No ... broken wrists", "natural wrist rotation"): her wrist's bend for her hand at
// `pose` (tracking, a controller grip pose) with her arm's lengths and shoulder as last solved: her forearm from her
// elbow at its least straining place round the line from her shoulder to this hand's wrist (session 50, below; session
// 49: last frame's elbow kept at its place round that line), to that wrist; the bend toward the palm (+) or back (-)
// and to the side (degrees), as wrist_of splits it (here from the hand's own axes: along -Y, the palm out of -X on the
// right hand and +X on the left). False: no arm solved in the last two frames.
bool ik_wrist_for_pose(int h, const Pose& pose, float& flex, float& dev) {
    if (sk.state != 1 || h < 0 || h > 1 || st.elbow_t_frame[h] < 0 || rt_frame - st.elbow_t_frame[h] > 2 ||
        rt_frame < st.elbow_t_frame[h])
        return false;
    Vec3 axes[3], W;
    if (!ik_hand_bone_for_pose(h, pose, axes, W)) return false;
    const float mx = h == kLeft ? -1.0f : 1.0f;
    const Vec3 A = rotate(pose.orientation, Vec3{0, -1, 0}), P = rotate(pose.orientation, Vec3{-mx, 0, 0});
    const Vec3 C = cross(A, P);
    const Vec3 S = fi.head.position + st.shoulder_t[h], E0 = fi.head.position + st.elbow_t[h];
    const float l1 = st.arm_l1_m[h], l2 = st.arm_l2_m[h];
    if (!(l1 > 0.05f && l2 > 0.05f)) return false;
    const Vec3 to = W - S;
    float d = length(to);
    if (d < 1e-3f) return false;
    const Vec3 dir = to * (1.0f / d);
    d = std::clamp(d, 0.15f * (l1 + l2), 0.999f * (l1 + l2));
    const float al = (l1 * l1 - l2 * l2 + d * d) / (2.0f * d);
    const float r = std::sqrt(std::max(0.0f, l1 * l1 - al * al));
    const Vec3 side = (E0 - S) - dir * dot(E0 - S, dir);
    const float deg = 180.0f / kPi;
    // Session 54 (vr1153: the handgun's other hand weighed here 61 degrees back and 16 to the side at its turn, drawn
    // 69 and 68, every place round its circle 67 to 99 to the side; this read the hand against her forearm's line, the
    // drawn wrist, wrist_of, against her rest pose's hand on her forearm): read as wrist_of reads the wrist drawn: her
    // rest hand on the forearm (its line in the rest hand's axes, st.wrist_axl, as last drawn), turned about the
    // forearm's line until its palm faces as this hand's, and this hand's along against it. SH3_WRIST_PRED_OLD=1 (the
    // rig): the forearm's line as before.
    static const bool pred_old = std::getenv("SH3_WRIST_PRED_OLD") && std::atoi(std::getenv("SH3_WRIST_PRED_OLD")) == 1;
    const bool rest_read = st.wrist_axl_ok[h] && !pred_old;
    Vec3 ca{}, cp{};  // her rest hand's along and palm in the frame of the forearm's line and the palm across it
    if (rest_read) {
        const Vec3 u1 = st.wrist_axl[h], pl = normalized(sk.palm[h]), al = normalized(sk.along[h]);
        Vec3 u2 = pl - u1 * dot(pl, u1);
        if (length(u2) < 1e-3f) return false;
        u2 = normalized(u2);
        const Vec3 u3 = cross(u1, u2);
        ca = Vec3{dot(al, u1), dot(al, u2), dot(al, u3)}, cp = Vec3{dot(pl, u1), dot(pl, u2), dot(pl, u3)};
    }
    // the hand bent toward its palm by a degrees leaves the forearm that far toward the back of the hand, seen from it
    auto wrist_at = [&](const Vec3& E, float& fl, float& dv) {
        const Vec3 F = normalized(S + dir * d - E);  // the forearm, elbow to wrist
        if (rest_read) {
            Vec3 w2 = P - F * dot(P, F);
            if (length(w2) > 1e-4f) {
                w2 = normalized(w2);
                const Vec3 w3 = cross(F, w2) * st.wrist_axl_sign[h];
                const Vec3 s_al = normalized(F * ca.x + w2 * ca.y + w3 * ca.z);
                const Vec3 s_pa = normalized(F * cp.x + w2 * cp.y + w3 * cp.z);
                const Vec3 s_ac = normalized(cross(s_al, s_pa));
                fl = std::atan2(dot(A, s_pa), dot(A, s_al)) * deg;
                dv = std::atan2(dot(A, s_ac), dot(A, s_al)) * deg;
                return;
            }
        }
        const float fa = dot(F, A);
        fl = -std::atan2(dot(F, P), fa) * deg;
        dv = -std::atan2(dot(F, C), fa) * deg;
    };
    if (length(side) <= 1e-4f || r <= 1e-4f) {
        wrist_at(S + dir * al, flex, dev);
        return true;
    }
    // Session 50 (build 349's runs, vr956: the beam saber's other hand turned to where this weighed its wrist 51 degrees
    // back and 11 to the side with last frame's elbow; turned so, VRArmIK's elbow went elsewhere for the hand's new turn,
    // every other place round its circle was within 18 cm of the eyes or raised over her shoulder, and her wrist was drawn
    // 70 back and 64 to the side, past its range): the wrist weighed where her elbow can go for this hand, not where it
    // was. Round the line from her shoulder to this wrist every 15 degrees from last frame's place, leaving out places
    // within 18 cm of the eyes or higher over her shoulder than this hand (as the wrist's limit does), the wrist where it
    // is least strained (wrist_strain, a place within its range before any past it, as the limit weighs it); last frame's
    // place always counts.
    // Build 351 (build 350's runs, vr991: the handgun's other hand turned 25 degrees across its palm where this weighed
    // its wrist 68 toward the back and 6 to the side, and drawn there it bent 60 to 84 to the side: the places round the
    // circle easing it were in her trunk, which the wrist's limit leaves out): places within 13 cm of her trunk's line
    // (pelvis to neck, as last solved) and deeper in it than last frame's place are left out too, as the limit does.
    const Vec3 e1 = normalized(side), e2 = cross(dir, e1), C0 = S + dir * al;
    const float up_most = std::max(0.0f, to.y);  // (tracking: y up)
    const Vec3 Pv = fi.head.position + st.pelvis_t[h], Nk = fi.head.position + st.neck_t[h];
    auto trunk_of = [&](const Vec3& E) { return length(E - nearest_on(Pv, Nk, E)); };
    const float trunk0 = trunk_of(C0 + e1 * r);
    float best = 1e9f;
    for (int k = 0; k < 24; k++) {
        const float phi = k * 15.0f / deg;
        const Vec3 E = C0 + (e1 * std::cos(phi) + e2 * std::sin(phi)) * r;
        if (k > 0 && (length(E - fi.head.position) < 0.18f || (E - S).y > up_most + 0.002f)) continue;
        if (k > 0) {
            const float tr = trunk_of(E);
            if (tr < 0.13f && tr < trunk0 - 0.002f) continue;
        }
        float fl = 0, dv = 0, share = 0;
        wrist_at(E, fl, dv);
        const float s = wrist_strain(h, fl, dv, &share);
        const float w = s >= 0.0f ? s : 1000.0f + share * share;
        if (w < best) best = w, flex = fl, dev = dv;
    }
    return true;
}

// 0.1.5 (the owner's 0.1.4 report: in Dynamic cutscenes "im not facing the exact look direction of heather when it
// switches to 1st person"): her face's way in her head bone's own axes, from her rest pose (her bones chained up to
// the model's own axes: x her right, y down, z forward; GAME_FACTS, Bones). A scene turns her head and body, not her
// place's facing (0 in a scene: the log's "Heather's facing 0.00").
bool head_forward_local(Vec3& out) {
    if (sk.state != 1 || !sk.rest_kind[0]) return false;
    Bone b = sk.rel[kHead];
    for (int p = sk.parent[kHead], guard = 0; p >= 0 && guard < kN; p = sk.parent[p], guard++) b = compose(b, sk.rel[p]);
    out = normalized(local_dir(b, Vec3{0.0f, 0.0f, 1.0f}));
    return length(out) > 0.5f && std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z);
}
// Her head as the game posed it this frame: its middle (game_head) and where her face points (game_head_fwd).
void note_game_head(const float* bones) {
    const Bone hb = load(bones + 16 * kHead);
    game_head = hb.o + Vec3{0.0f, -12.0f, 0.0f};
    game_head_frame = rt_frame;
    Vec3 lf;
    if (head_forward_local(lf)) {
        const Vec3 f = normalized(apply_dir(hb, lf));
        if (length(f) > 0.5f && std::isfinite(f.x) && std::isfinite(f.y) && std::isfinite(f.z)) {
            game_head_fwd = f;
            game_head_fwd_frame = rt_frame;
        }
    }
}

// 0.1.5 (the owner's 0.1.4 report: hide "her head" in Dynamic cutscenes' first person): a scene that draws her away
// from her place has no VR pose of her (ik_heather_bones leaves her), so her draws there are told by the scene's own
// bones (body_cut) and her head and hair are cut from her eyes as in play.
Vec3 scene_drawn[kN];
int scene_drawn_frame = -1;

// LIST 48 (vr146): during a scene her model may be drawn away from the player's own place (sh3.c's 1 m test): her head
// as the scene poses it is still what dynamic cutscenes need. Her bones are left as they are.
void ik_scene_head(const float* bones) {
    if (!active || !bones) return;
    const Vec3 h = load(bones + 16 * kHead).o;
    if (!std::isfinite(h.x) || !std::isfinite(h.y) || !std::isfinite(h.z)) return;
    note_game_head(bones);
    for (int b = 0; b < kN; b++) scene_drawn[b] = load(bones + 16 * b).o;
    scene_drawn_frame = rt_frame;
    static int told_at = -1000;
    if (rt_frame - told_at >= 240) {
        told_at = rt_frame;
        rt_log("VR: frame %d: her model drawn away from her place in a scene: her head at %.0f %.0f %.0f, her face to "
               "%.2f %.2f %.2f%s", rt_frame, h.x, h.y, h.z, game_head_fwd.x, game_head_fwd.y, game_head_fwd.z,
               game_head_fwd_frame == rt_frame ? "" : " (not known: her rest pose not read yet)");
    }
}

// 0.1.9 (owner 166: "when she woke up from the dream and was at the table, shadows looked off in 1st person... they
// seem to look fine in 3rd person"): a scene drawing her away from her place with the eyes in her head (Happy
// Burger's table on waking, Dynamic cutscenes): the game's own z-pass volumes of her, her eyes inside her head's, are
// left out as in play (sh3vr.cpp sh3vr_her_game_volume) and her body as the scene draws it casts her shadow
// (her_room_shadow_ready; sh3.c marks those draws of hers for it).
bool ik_scene_eyes() {
    return active && view_mode == ViewMode::kFirstPerson && (game.cutscene || game.demo) &&
           scene_drawn_frame >= rt_frame - 1;
}
// Her bones' places as the scene draws her (her trunk, limbs and head, bones 0-42 but the unposed 19 and 20), within
// 3 m of her pelvis: 0 when no scene has the eyes in her head.
int ik_scene_bones(Vec3* out, int max) {
    if (!ik_scene_eyes() || !out) return 0;
    const Vec3 pv = scene_drawn[kPelvis];
    int n = 0;
    for (int b = 0; b <= 42 && n < max; b++) {
        const Vec3 p = scene_drawn[b];
        if (b == 19 || b == 20 || !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) continue;
        if (length(p - pv) > 3.0f * kU) continue;
        out[n++] = p;
    }
    return n;
}

namespace {
// Session 45 (owner 207's brief, section 10: automated validation): each frame her arms are drawn, the bones drawn are
// checked, and the frames each check failed in counted:
//   - every value of every bone finite;
//   - each arm's and finger's bone as long from its parent as at rest, within 1% (no stretching);
//   - no bone of an arm (upper arm, elbow, forearm, twist bone, hand) turned over 25 degrees in one frame in her
//     chest's axes while its hand's place there, from her shoulder, turned under 5 and moved under 3 cm a frame for
//     the last 8 frames: a jump of the solve's, not of the player's hand nor of the game's animation turning her nor
//     the arm following a hand put elsewhere at once (the frame before checked too: none across a cutscene, a menu or
//     a load);
//   - settled (what the arm is solved from still in her chest's axes, within 1 mm and half a degree of where it was
//     as the stillness began, for 20 frames: her hand's place from her shoulder, her eyes and her pelvis): her hand on
//     its place within 5 mm and 3 degrees (a hand past her reach aside: counted as that), her elbow from her shoulder
//     and her forearm, in her chest's axes, within 5 mm and 3 degrees of where they settled. Session 45 (vr722,
//     vr728): measured from her chest alone, or as still within 1 mm of last frame's, the game's own animation and
//     her body settling after a scene moved her shoulder under a still hand and counted as the elbow drifting;
//     each settling's first such frame is logged with what else the pick weighs, changed since;
//   - session 47, with her hand held as for the jumps: her forearm (its elbow to its 85%) within 16 cm of the eyes,
//     where her arm starts to fade, while her hand is 25 cm from them or more; her elbow over 10 cm above her
//     shoulder while her hand is below it;
//   - and, counted for what they are (poses her arm cannot take, told rather than stretched or bent past an arm's
//     reach): hand-frames past her reach (st.beyond) and with the wrist past its range on the elbow picked
//     (st.wrist_past).
// The counts over the play so far are logged every 3600 frames (SH3_IK_CHECK=N: every N), each kind's first ten faults
// with a line of their own; tools/ik_check.py reads them.
struct IkCheck {
    int frames = 0, prev_frame = -10;
    int nonfinite = 0, length_off = 0, jumps = 0, settled = 0, hand_off = 0, elbow_moved = 0, beyond = 0, past = 0;
    float length_most = 0, jump_most = 0, hand_mm = 0, hand_deg = 0, elbow_mm = 0, elbow_deg = 0;
    int eyes_in = 0, raised = 0;  // (session 47) her forearm before the eyes, her elbow raised over her shoulder
    int eyes_forced = 0;          // (session 50) her forearm before the eyes where no elbow keeps it off them
    float eyes_cm = 999.0f, raised_cm = 0.0f;
    int told[7] = {};
    bool prev_ok[2] = {}, prev_body = false;
    Bone prev_bone[2][5];               // each arm bone's axes in her chest's axes
    Vec3 prev_tl[2], prev_ta[2], prev_tb[2];
    Bone prev_chest;                    // (her chest last frame, for the log)
    Vec3 a_tl[2], a_ta[2], a_tb[2], a_eyes[2], a_pelvis[2];  // each hand's stillness: where it began
    float a_hang[2] = {};                                    // (and its arm's two_hang_w then)
    int still[2] = {};
    int moved_at[2] = {-100, -100};     // the last frame each hand's place moved 3 cm or turned 5 degrees (or began)
    Vec3 settle_e[2], settle_f[2];
    // (for the elbow's lines: what else its pick weighs, as it was when the hand settled: the middle of the forearm's
    // turn and the elbow's hinge, both learned from the game's animation, and her right in her chest's axes)
    float settle_mid[2] = {};
    Vec3 settle_hinge[2], settle_out[2];
    bool elbow_told[2] = {};
} ikc;

float axes_turn(const Bone& a, const Bone& b) {  // degrees: about how far b is turned from a
    const float t0 = std::acos(std::clamp(dot(normalized(a.r[0]), normalized(b.r[0])), -1.0f, 1.0f));
    const float t1 = std::acos(std::clamp(dot(normalized(a.r[1]), normalized(b.r[1])), -1.0f, 1.0f));
    return std::max(t0, t1) * 180.0f / kPi;
}
float dir_turn(Vec3 a, Vec3 b) {
    return std::acos(std::clamp(dot(normalized(a), normalized(b)), -1.0f, 1.0f)) * 180.0f / kPi;
}

void ik_checks(const Bone* P) {
    IkCheck& c = ikc;
    const bool run = rt_frame - c.prev_frame == 1;
    c.prev_frame = rt_frame;
    c.frames++;
    bool bad = false;
    for (int b = 0; b < kN && !bad; b++) {
        const Bone& x = P[b];
        const float v[12] = {x.r[0].x, x.r[0].y, x.r[0].z, x.r[1].x, x.r[1].y, x.r[1].z,
                             x.r[2].x, x.r[2].y, x.r[2].z, x.o.x,    x.o.y,    x.o.z};
        for (float f : v)
            if (!std::isfinite(f)) {
                bad = true;
                if (c.told[0]++ < 10) rt_log("VR check: frame %d: bone %d of hers not finite", rt_frame, b);
                break;
            }
    }
    if (bad) {
        c.nonfinite++;
        c.prev_ok[0] = c.prev_ok[1] = c.prev_body = false;
        return;
    }
    const Bone& chest = P[kChest];
    // what else the elbow's pick weighs, in her chest's axes: her eyes (kept clear of the arm) and her pelvis (her
    // trunk kept clear); her chest's own turn in the frame for the log
    const Vec3 eyes = local_dir(chest, world_point(fi.head.position) - chest.o);
    const Vec3 pelvis = local_dir(chest, P[kPelvis].o - chest.o);
    const bool body_was = run && c.prev_body;
    const float chest_turn = body_was ? axes_turn(c.prev_chest, chest) : 0.0f;
    c.prev_chest = chest, c.prev_body = true;
    bool long_off = false, jumped = false;
    for (int h = 0; h < 2; h++) {
        // (the arms left to the game's pose, its hand alone at the controller: Arms follow off, or SH3_IK_OFF's 128)
        if (!hands[h].valid || !opt.arms_follow || ik_off(128)) {
            c.prev_ok[h] = false, c.still[h] = 0;
            continue;
        }
        const int arm[5] = {sk.shoulder[h], sk.elbow[h], sk.forearm[h], sk.twin[h], sk.hand[h]};
        auto length_of = [&](int b) {
            const int p = sk.parent[b];
            const float rest = length(sk.rel[b].o);
            if (p < 0 || rest < 0.5f) return;
            const float off = std::fabs(length(P[b].o - P[p].o) - rest) / rest;
            c.length_most = std::max(c.length_most, off);
            if (off > 0.01f) {
                if (!long_off && c.told[1]++ < 10)
                    rt_log("VR check: frame %d: her %s arm's bone %d %.1f%% off its length from bone %d", rt_frame,
                           h ? "right" : "left", b, off * 100.0f, p);
                long_off = true;
            }
        };
        for (int i = 1; i < 5; i++) length_of(arm[i]);
        if (sk.fingers)
            for (int f = 0; f < 5; f++)
                for (int j = 0; j < 3; j++) length_of(sk.finger[h][f][j]);
        const Bone target = hand_at(h, hands[h].shown);
        const Vec3 S = P[sk.shoulder[h]].o;
        const Vec3 tl = local_dir(chest, target.o - S), ta = local_dir(chest, target.r[0]),
                   tb = local_dir(chest, target.r[1]);
        Bone now[5];
        for (int i = 0; i < 5; i++)
            now[i].r[0] = local_dir(chest, P[arm[i]].r[0]), now[i].r[1] = local_dir(chest, P[arm[i]].r[1]);
        const bool was = run && c.prev_ok[h];
        const float in_turn = was ? std::max(dir_turn(ta, c.prev_ta[h]), dir_turn(tb, c.prev_tb[h])) : 0.0f;
        const float in_move = was ? length(tl - c.prev_tl[h]) : 0.0f;
        // (vr730: the rig's script puts a hand in its next pose at once; the arm then comes after it at the most its
        // elbow and forearm turn a frame, a following rather than a jump: none counted until 8 frames after a move)
        if (!was || in_turn >= 5.0f || in_move >= 0.03f * kU) c.moved_at[h] = rt_frame;
        if (was && rt_frame - c.moved_at[h] > 8) {
            float most = 0;
            int which = 0;
            for (int i = 0; i < 5; i++) {
                const float a = axes_turn(c.prev_bone[h][i], now[i]);
                if (a > most) most = a, which = i;
            }
            c.jump_most = std::max(c.jump_most, most);
            if (most > 25.0f) {
                if (!jumped && c.told[2]++ < 10)
                    rt_log("VR check: frame %d: her %s arm's bone %d turned %.0f degrees in a frame in her chest's axes, "
                           "her hand's place there %.1f degrees and %.1f cm (her chest turned %.0f; the hand's twist %.0f "
                           "degrees, her forearm drawn at %.0f; the frame %.2f of 72ths, the hand last moved %d frames "
                           "before)", rt_frame, h ? "right" : "left", arm[which], most,
                           in_turn, in_move / kU * 100.0f, chest_turn, st.twist_deg[h],
                           st.twist_drawn[h] * 180.0f / kPi, frame_dt() * 72.0f, rt_frame - c.moved_at[h]);
                jumped = true;
            }
            // Session 47 (the release set's pictures on build 338, vr797, all drawn without a check failing: her
            // forearm into the eyes, cut and faded, with the handgun held level and its other hand on the second grip;
            // the shotgun held in one hand with her elbow raised high over it): with her hand held (as for the jumps),
            // her forearm, its elbow to its 85%, within 16 cm of the eyes (where her arm starts to fade) while her hand
            // is 25 cm from them or more (nearer, the player holds it at the face); and her elbow over 10 cm above her
            // shoulder while her hand is below it (a chicken wing: no arm holds a low hand so)
            const Vec3 eye_w = world_point(fi.head.position);
            const Vec3 Ew = P[sk.elbow[h]].o, Hw = P[sk.hand[h]].o;
            const float hand_cm = length(Hw - eye_w) / kU * 100.0f;
            const float fore_cm = length(nearest_on(Ew, Ew + (Hw - Ew) * 0.85f, eye_w) - eye_w) / kU * 100.0f;
            if (hand_cm >= 25.0f) {
                c.eyes_cm = std::min(c.eyes_cm, fore_cm);
                if (fore_cm < 16.0f) {
                    // Session 50 (build 349's left-handed run, vr957 frames 8372-8377, as build 348's vr950: her right
                    // hand going across to the shotgun's pump, her arm bent 5 degrees, its forearm 15.6 cm under the eyes):
                    // an arm all but straight passes where it must, its elbow's circle a few centimetres round (0.1.7's
                    // rule above says so). So the forearm's farthest from the eyes at any place of her elbow round the line
                    // from her shoulder to her hand (every 10 degrees, her arm's own lengths): where none keeps it 16 cm
                    // off and hers is within a centimetre of that farthest, the pose is counted apart, as one her arm
                    // cannot take; otherwise it fails, as before.
                    float best_cm = 0.0f, circle_cm = 0.0f;
                    {
                        const float a1 = length(Ew - S), a2 = length(Hw - Ew);
                        const Vec3 to = Hw - S;
                        const float d = std::clamp(length(to), 0.15f * (a1 + a2), 0.999f * (a1 + a2));
                        const Vec3 dir = normalized(to);
                        const float al = (a1 * a1 - a2 * a2 + d * d) / (2.0f * d);
                        const float rr = std::sqrt(std::max(0.0f, a1 * a1 - al * al));
                        circle_cm = rr / kU * 100.0f;
                        Vec3 e1 = std::fabs(dir.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
                        e1 = normalized(e1 - dir * dot(e1, dir));
                        const Vec3 e2 = cross(dir, e1), Hd = S + dir * d;
                        for (int k = 0; k < 36; k++) {
                            const float a = k * 10.0f * kPi / 180.0f;
                            const Vec3 E = S + dir * al + (e1 * std::cos(a) + e2 * std::sin(a)) * rr;
                            best_cm = std::max(best_cm,
                                               length(nearest_on(E, E + (Hd - E) * 0.85f, eye_w) - eye_w) / kU * 100.0f);
                        }
                    }
                    // Session 62 (build 417's let-go run, vr1747 frames 7331-7337: her left arm straight past her reach
                    // as the hand went to the shotgun's pump, its forearm 15.9 cm from the eyes, the best place round its
                    // elbow's circle 16.2, the circle 1 cm round): an arm all but straight, its elbow's circle under
                    // 2 cm round, has no elbow to move off the eyes either; within a centimetre of its best, it too is
                    // counted apart.
                    const bool straight = circle_cm < 2.0f;
                    const bool forced = (best_cm < 16.0f || straight) && fore_cm >= best_cm - 1.0f;
                    if (forced) c.eyes_forced++;
                    else c.eyes_in++;
                    if (c.told[5]++ < 10)
                        rt_log("VR check: frame %d: her %s forearm %.1f cm from the eyes (her hand %.0f cm from them; "
                               "her elbow %.0f cm; the pick's elbow %.0f cm, its forearm %.0f; at the best place round its "
                               "circle %.1f cm, the circle %.1f cm round%s)", rt_frame, h ? "right" : "left", fore_cm,
                               hand_cm, length(Ew - eye_w) / kU * 100.0f, st.pick_eye_cm[h], st.pick_fore_cm[h], best_cm,
                               circle_cm, !forced ? "" : best_cm < 16.0f ? ": no elbow keeps it off them, counted apart"
                                                                        : ": her arm all but straight, counted apart");
                }
            }
            const float up_cm = (S.y - Ew.y) / kU * 100.0f;  // (y down)
            if (up_cm > 10.0f && Hw.y > S.y) {
                c.raised++;
                c.raised_cm = std::max(c.raised_cm, up_cm);
                if (c.told[6]++ < 10)
                    rt_log("VR check: frame %d: her %s elbow %.1f cm above her shoulder with her hand %.1f cm below it",
                           rt_frame, h ? "right" : "left", up_cm, (Hw.y - S.y) / kU * 100.0f);
            }
        }
        // still: within 1 mm and half a degree of where they were as this stillness began, not of last frame's (vr728:
        // her body still settling after a scene, under 1 mm a frame, had moved her shoulder a centimetre in ten
        // frames, and her elbow with it, counted as settled)
        // (0.1.16: and the arm's share of a two-handed hold's elbow, two_hang_w, as it was: the other hand taking hold
        // or letting go moves a still hand's elbow to or from the two-handed hold's place, as her hand moving would)
        const bool still = was && body_was && length(tl - c.a_tl[h]) < 0.001f * kU && dir_turn(ta, c.a_ta[h]) < 0.5f &&
                           dir_turn(tb, c.a_tb[h]) < 0.5f && length(eyes - c.a_eyes[h]) < 0.001f * kU &&
                           length(pelvis - c.a_pelvis[h]) < 0.001f * kU && std::fabs(two_hang_w[h] - c.a_hang[h]) < 0.002f;
        if (still)
            c.still[h]++;
        else
            c.still[h] = 0, c.a_tl[h] = tl, c.a_ta[h] = ta, c.a_tb[h] = tb, c.a_eyes[h] = eyes, c.a_pelvis[h] = pelvis,
            c.a_hang[h] = two_hang_w[h];
        const Vec3 el = local_dir(chest, P[sk.elbow[h]].o - S);
        const Vec3 fd = local_dir(chest, P[sk.hand[h]].o - P[sk.elbow[h]].o);
        const Vec3 out_l = local_dir(chest, her_right(game.yaw));
        if (c.still[h] == 20) {
            c.settle_e[h] = el, c.settle_f[h] = fd, c.settle_mid[h] = twist_mid(h);
            c.settle_hinge[h] = hinge_dir(h) ? *hinge_dir(h) : st.hinge_local[h], c.settle_out[h] = out_l, c.elbow_told[h] = false;
        }
        // (session 49, vr888 and vr929: her free hand's controller 12.7 mm past her reach, her arm straight to the
        // solver's 0.999 of it, was told as a hand settled off its place: st.beyond tells a hand past her reach only
        // from 2 cm off, for the log. Here a target past what her arm reaches is past her reach, counted so.)
        const bool out_of_reach = st.reach_frame[h] >= 0 && length(target.o - S) > st.reach_u[h] + 0.0005f * kU;
        if (c.still[h] >= 20) {
            c.settled++;
            if (!st.beyond[h] && !out_of_reach) {
                const float mm = length(P[sk.hand[h]].o - target.o) / kU * 1000.0f, dg = axes_turn(target, P[sk.hand[h]]);
                c.hand_mm = std::max(c.hand_mm, mm), c.hand_deg = std::max(c.hand_deg, dg);
                if (mm > 5.0f || dg > 3.0f) {
                    c.hand_off++;
                    if (c.told[3]++ < 10)
                        rt_log("VR check: frame %d: her %s hand settled %.1f mm and %.1f degrees off its place",
                               rt_frame, h ? "right" : "left", mm, dg);
                }
            }
            const float emm = length(el - c.settle_e[h]) / kU * 1000.0f, edg = dir_turn(fd, c.settle_f[h]);
            c.elbow_mm = std::max(c.elbow_mm, emm), c.elbow_deg = std::max(c.elbow_deg, edg);
            if (emm > 5.0f || edg > 3.0f) {
                c.elbow_moved++;
                // (each settling's first such frame, 20 lines: with what else the pick weighs, changed since)
                if (!c.elbow_told[h] && c.told[4]++ < 20) {
                    c.elbow_told[h] = true;
                    rt_log("VR check: frame %d: her %s elbow moved %.1f mm and her forearm %.1f degrees since her hand "
                           "settled %d frames ago (since then: the forearm's middle %+.1f degrees, the elbow's hinge "
                           "%.1f, her right %.1f in her chest's axes; the pick's wrist %.0f %.0f, twist %.0f)", rt_frame,
                           h ? "right" : "left", emm, edg, c.still[h] - 20,
                           wrap_angle(twist_mid(h) - c.settle_mid[h]) * 180.0f / kPi,
                           dir_turn(hinge_dir(h) ? *hinge_dir(h) : st.hinge_local[h], c.settle_hinge[h]), dir_turn(out_l, c.settle_out[h]),
                           st.pick_flex[h], st.pick_dev[h], st.pick_twist[h]);
                }
            }
        }
        if (st.beyond[h] || out_of_reach) c.beyond++;
        if (st.wrist_past[h]) c.past++;
        for (int i = 0; i < 5; i++) c.prev_bone[h][i] = now[i];
        c.prev_tl[h] = tl, c.prev_ta[h] = ta, c.prev_tb[h] = tb, c.prev_ok[h] = true;
    }
    if (long_off) c.length_off++;
    if (jumped) c.jumps++;
    static int every = -1;
    if (every < 0) every = getenv("SH3_IK_CHECK") ? std::max(1, atoi(getenv("SH3_IK_CHECK"))) : 3600;
    if (c.frames % every == 0)
        rt_log("VR check: frame %d: her arms over %d frames: not finite in %d, a bone's length off in %d (most %.2f%%), "
               "a jump in %d (most %.0f degrees); settled %d hand-frames: the hand off its place in %d (most %.1f mm, "
               "%.1f degrees), the elbow moved in %d (most %.1f mm, %.1f degrees); past her reach %d, her wrist past "
               "its range %d hand-frames; her forearm before the eyes in %d hand-frames (nearest %.1f cm), her elbow "
               "raised over her shoulder in %d (most %.1f cm); her forearm before the eyes where no elbow keeps it off "
               "them %d", rt_frame, c.frames, c.nonfinite, c.length_off,
               c.length_most * 100.0f, c.jumps, c.jump_most, c.settled, c.hand_off, c.hand_mm, c.hand_deg,
               c.elbow_moved, c.elbow_mm, c.elbow_deg, c.beyond, c.past, c.eyes_in,
               c.eyes_cm > 900.0f ? 0.0f : c.eyes_cm, c.raised, c.raised_cm, c.eyes_forced);
}
}  // namespace

// From the game's model draw (src/game/sh3.c, after 0x45EC00): 1 when her bones were changed.
int ik_heather_bones(float* bones, int n, const Sh3VrModel* m) {
    if (!active || !game.player_valid || n != kN || !m) return 0;
    if (sk.state < 0 || sk.rest_from != m->rest) {
        for (int b = 0; b < kN; b++) anim[b] = load(bones + 16 * b);
        sk.state = setup(m->parents, m->rest, anim) ? 1 : 0;
        // Session 45 (the review): another model of her (a costume, a new area's load) starts each arm's history again:
        // the elbow's pole and last pick, the hinge and the forearm's middle learned in the old bones' axes, the twist
        // last solved and the swing, so nothing of the old skeleton steers the new one
        for (int h = 0; h < 2; h++) {
            st.hint_valid[h] = false, st.elbow_valid[h] = false, st.elbow_frame[h] = -100, st.elbow_t_frame[h] = -100;
            st.hinge_frames[h] = 0, st.center_frames[h] = 0, st.borrow_mid_ok[h] = false, st.borrow_hinge_ok[h] = false;
            st.twist_prev[h] = 0.0f, st.swivel[h] = 0.0f, st.swivel_deg[h] = 0.0f;
            st.twist_drawn_frame[h] = -100, st.hint_frame[h] = -100, st.hinge_w_frame[h] = -100;
            st.learn_frame[h] = -100, st.solved_frame[h] = -100, st.jump_frame[h] = -100;
        }
    }
    if (sk.state != 1) return 0;
    // Her head where the game posed it, for the cut (sh3vr_body_cut) whatever the view.
    const Vec3 anim_root = load(bones + 16 * kPelvis).o;
    // LIST 48: her head as the game's animation poses it, before VR moves her (a scene's first-person eyes ride it).
    note_game_head(bones);
    if (view_mode != ViewMode::kFirstPerson || !map_ready() || !head_known()) {
        heather_head = load(bones + 16 * kHead).o + Vec3{0.0f, -12.0f, 0.0f};
        heather_head_frame = rt_frame;
        st.feet_valid = false;
        st.root_valid = false;
        return 0;
    }
    // A second draw of her this frame (her shadow, a reflection): the same pose again.
    if (st.frame == rt_frame) {
        if (length(anim_root - st.anim_root) > 1.0f) return 0;
        for (int b = 0; b < kN; b++) store(bones + 16 * b, st.out[b]);
        return 1;
    }
    st.frame = rt_frame;
    st.anim_root = anim_root;
    const float dt = frame_dt();
    for (int b = 0; b < kN; b++) anim[b] = P[b] = load(bones + 16 * b);
    anim_frame = rt_frame;

    const Vec3 feet{game.pos[0], game.pos[1], game.pos[2]};
    const Vec3 fwd = her_forward(game.yaw), up{0, -1, 0};
    const Vec3 eye = world_point(fi.head.position);
    // The head nods and turns about the neck (12 cm under the eyes, 15 cm behind them, rig.h neck_of): looking down
    // takes the eyes forward and down with the body still. Her body hangs from the player's neck: her lean and crouch
    // put her own neck bone there (proper IK, session 6, run vr52: placed by the eyes, her neck stood 15 cm ahead of
    // the player's and looking down 75 degrees put the eyes 2 cm from her neck bone, inside her collar).
    const Vec3 neck_w = world_point(neck_of(fi.head));

    // Her root's speed: walking or standing; a jump of over a metre (a door, a load) starts the feet again.
    if (st.root_valid) {
        Vec3 d = feet - st.root_prev;
        const float vy = d.y / dt;
        d.y = 0;
        if (length(d) > 1.0f * kU) st.feet_valid = false;
        st.speed += (length(d) / dt / kU - st.speed) * ease(10.0f);
        // Landings: a fall that stops (haptics, "The whole world").
        if (vy > 1.2f * kU) st.falling_for += dt, st.fall_speed = std::max(st.fall_speed, vy);
        else {
            if (st.falling_for > 0.12f && opt.haptic_extra >= 2) {
                const float k = std::clamp(st.fall_speed / (4.0f * kU), 0.3f, 1.0f);
                buzz(kLeft, k, 0.08f, 60.0f);
                buzz(kRight, k, 0.08f, 60.0f);
            }
            st.falling_for = 0;
            st.fall_speed = 0;
        }
    }
    st.root_prev = feet;
    st.root_valid = true;
    st.walk += ((st.speed > 0.25f ? 1.0f : 0.0f) - st.walk) * ease(8.0f);

    // Turned over by the game (knocked down, grabbed): her pelvis-to-chest far from upright.
    {
        const Vec3 spine = normalized(anim[kChest].o - anim[kPelvis].o);
        const bool over = dot(spine, up) < std::cos(50.0f * kPi / 180.0f);
        if (over && !st.turned_over && opt.haptic_extra >= 2) {
            buzz(kLeft, 0.8f, 0.18f, 70.0f);
            buzz(kRight, 0.8f, 0.18f, 70.0f);
        }
        st.turned_over = over;
    }
    const bool upright = !st.turned_over;

    // 1. Lean: her neck toward the player's neck in the room (not while walking, not when the game holds her down).
    {
        Vec3 off{neck_w.x - P[kNeck].o.x, 0.0f, neck_w.z - P[kNeck].o.z};
        const float n = length(off);
        off = n > 0.02f * kU ? off * ((n - 0.02f * kU) / n) : Vec3{};
        const Vec3 pivot = P[kSpine].o, to_head = P[kNeck].o - pivot;
        Quat want = limit_turn(arc(to_head, to_head + off), 35.0f * kPi / 180.0f);
        want = slerp(Quat{}, want, upright ? 1.0f - st.walk : 0.0f);
        st.lean = slerp(st.lean, want, ease(8.0f));
        if (quat_angle(st.lean) > 1e-4f && !ik_off(1)) turn_sub(P, kSpine, st.lean, pivot);
    }
    // 2. Crouch: what the player's neck is lower than hers lowers her whole body (her feet stay: the legs bend, below).
    {
        float want = std::clamp(neck_w.y - P[kNeck].o.y - 0.02f * kU, 0.0f, 0.55f * kU);  // y down: the neck lower
        if (opt.seated || !upright) want = 0;
        st.drop += (want - st.drop) * ease(10.0f);
        if (st.drop > 0.1f && !ik_off(2))
            for (Bone& b : P) b.o.y += st.drop;
    }
    // 2'. Lifted: her neck lower than the player's (the game's own stoops and lunges: run vr80, build 78, the knife's
    // swing with the trigger held took her neck 33 cm down, her head 35 cm under the eyes and her raised hand out of her
    // arm's reach) raises her whole body to it, as far as her legs reach their feet on the floor (each leg at most 98%
    // straight over its foot). The player standing is her height.
    {
        float want = 0;
        const float below = P[kNeck].o.y - neck_w.y - 0.02f * kU;  // y down: her neck lower
        if (below > 0 && upright && !opt.seated && st.drop < 0.5f) {
            float room = 0.45f * kU;
            for (int s = 0; s < 2; s++) {
                const Vec3 hip = P[sk.hip[s]].o, ank = anim[sk.ankle[s]].o;
                const float leg = 0.98f * (length(anim[sk.knee[s]].o - anim[sk.hip[s]].o) +
                                           length(anim[sk.ankle[s]].o - anim[sk.knee[s]].o));
                const float flat = length(Vec3{ank.x - hip.x, 0.0f, ank.z - hip.z});
                const float tall = flat < leg ? std::sqrt(leg * leg - flat * flat) : 0.0f;
                room = std::min(room, tall - (ank.y - hip.y));  // y down: the hip over the ankle by ank.y - hip.y
            }
            want = std::clamp(below, 0.0f, std::max(0.0f, room));
        }
        st.lift += (want - st.lift) * ease(25.0f);
        if (st.lift > 0.1f && !ik_off(2))
            for (Bone& b : P) b.o.y -= st.lift;
    }
    // 2a. Hanging from the neck: what of the player's neck offset the lean did not take (walking, past 35 degrees, the
    // game's own lunges) moves her whole body there, as Jak's body hangs from his head, up to 60 cm (a step further in
    // the room is the game's own move). Run vr78, build 76: in the knife's swing the game's animation put her neck 40 cm
    // ahead of the eyes and her head and hair came into view. Her feet step after it (4). Not eased while she stands
    // (run vr79, eased at 30: the swing's lunge left her neck 5 cm ahead), only into and out of the game's holds.
    {
        Vec3 off{neck_w.x - P[kNeck].o.x, 0.0f, neck_w.z - P[kNeck].o.z};
        const float n = length(off);
        off = n > 0.02f * kU ? off * ((n - 0.02f * kU) / n) : Vec3{};
        if (length(off) > 0.60f * kU) off = normalized(off) * (0.60f * kU);
        st.hang_k += ((upright ? 1.0f : 0.0f) - st.hang_k) * ease(8.0f);
        st.hang = off * st.hang_k;
        if (length(st.hang) > 0.1f && !ik_off(4))
            for (Bone& b : P) b.o.x += st.hang.x, b.o.z += st.hang.z;
    }
    const Vec3 hang{st.hang.x, 0.0f, st.hang.z};
    // 2b. Reaching: a controller past her arm's reach bends her at the waist toward it, the least that brings her
    // shoulder within reach (eased), as a player bends to the floor or far ahead (run vr24: crouched 55 cm with the
    // controller at the floor, her arm 42 cm short; vr25: 60 degrees still 21 cm short). At most 20 degrees standing
    // (a controller set down on the floor never folds her over), 85 crouched 45 cm or more. Not while she walks.
    {
        Quat want{};
        float most = 0;
        const float most_bend = (20.0f + 65.0f * std::clamp(st.drop / (0.45f * kU), 0.0f, 1.0f)) * kPi / 180.0f;
        if (upright && opt.arms_follow && st.walk < 0.5f)
            for (int h = 0; h < 2; h++) {
                if (!hands[h].valid) continue;
                const int sh = sk.shoulder[h], el = sk.elbow[h], hd = sk.hand[h];
                const float reach = 1.10f * (length(P[el].o - P[sh].o) + length(P[hd].o - P[el].o));
                const Vec3 T = hand_at(h, hands[h].shown).o, pivot = P[kSpine].o, S = P[sh].o;
                if (length(T - S) <= reach) continue;
                const Quat full = limit_turn(arc(S - pivot, T - pivot), most_bend);
                float k = 1.0f;
                for (int i = 1; i <= 10; i++) {
                    const float f = i / 10.0f;
                    if (length(pivot + rotate(slerp(Quat{}, full, f), S - pivot) - T) <= reach) {
                        k = f;
                        break;
                    }
                }
                const Quat q = slerp(Quat{}, full, k);
                if (quat_angle(q) > most) most = quat_angle(q), want = q;
            }
        st.bend = slerp(st.bend, want, ease(6.0f));
        if (quat_angle(st.bend) > 1e-4f && !ik_off(8)) turn_sub(P, kSpine, st.bend, P[kSpine].o);
    }
    // 3. Her head and neck turned as the headset (her shadow and mirrors; her head is cut from the eyes).
    if (upright && !ik_off(16)) {
        const Vec3 hf = world_dir(rotate(fi.head.orientation, {0, 0, -1}));
        const Vec3 hu = world_dir(rotate(fi.head.orientation, {0, 1, 0}));
        const Quat body = frame_quat(rotate(st.lean, fwd), rotate(st.lean, up));
        const Quat turn = limit_turn(frame_quat(hf, hu) * conjugate(body), 70.0f * kPi / 180.0f);
        turn_sub(P, kNeck, slerp(Quat{}, turn, 0.4f), P[kNeck].o);
        turn_sub(P, kHead, slerp(Quat{}, turn, 0.6f), P[kHead].o);
    }
    // 4. Legs: the feet planted while she stands, stepping after the body; the animation's feet while she walks.
    if (upright && !ik_off(32)) {
        if (!st.feet_valid) {
            for (int s = 0; s < 2; s++) {
                Foot& f = st.feet[s];
                f.pos = anim[sk.ankle[s]].o + hang;
                f.rot = quat_of(anim[sk.ankle[s]]);
                f.stepping = false;
            }
            st.feet_valid = true;
        }
        const bool walking = st.walk > 0.5f;
        int stepping = -1;
        for (int s = 0; s < 2; s++)
            if (st.feet[s].stepping) stepping = s;
        if (walking) {
            for (Foot& f : st.feet) f.stepping = false;
            stepping = -1;
        } else if (stepping < 0) {
            // The foot furthest from where the animation would put it steps, when far enough.
            float worst = 1.0f;
            for (int s = 0; s < 2; s++) {
                const Foot& f = st.feet[s];
                const Vec3 a = anim[sk.ankle[s]].o + hang;  // where the animation puts it, under her hung body
                const float dpos = length(Vec3{a.x - f.pos.x, 0, a.z - f.pos.z}) / (0.12f * kU);
                const float drot = quat_angle(quat_of(anim[sk.ankle[s]]) * conjugate(f.rot)) / (25.0f * kPi / 180.0f);
                const float e = std::max(dpos, drot);
                if (e > worst) worst = e, stepping = s;
            }
            if (stepping >= 0) {
                Foot& f = st.feet[stepping];
                f.stepping = true;
                f.t = 0;
                f.from_pos = f.pos;
                f.from_rot = f.rot;
            }
        }
        for (int s = 0; s < 2; s++) {
            Foot& f = st.feet[s];
            const Bone& a = anim[sk.ankle[s]];
            const Quat arot = quat_of(a);
            const Vec3 ao = a.o + hang;  // the animation's foot under her hung body (2a)
            Vec3 tpos;
            Quat trot;
            if (walking) {
                f.pos = ao;
                f.rot = arot;
                tpos = ao;
                trot = arot;
            } else if (f.stepping) {
                f.t += dt / 0.25f;
                const float k = smooth01(f.t);
                tpos = lerp(f.from_pos, ao, k) + up * (0.05f * kU * std::sin(kPi * std::min(f.t, 1.0f)));
                trot = slerp(f.from_rot, arot, k);
                if (f.t >= 1.0f) {
                    f.stepping = false;
                    f.pos = ao;
                    f.rot = arot;
                    footstep(s, 0.10f);
                }
            } else {
                // Planted; blended from the animation's foot as walking ends.
                tpos = lerp(f.pos, ao, st.walk);
                trot = slerp(f.rot, arot, st.walk);
            }
            // The knee toward the side the animation bends it (her forward when the leg is straight).
            const Vec3 hip = anim[sk.hip[s]].o, knee = anim[sk.knee[s]].o, ank = a.o;
            const Vec3 line = ank - hip;
            const float t = dot(knee - hip, line) / std::max(1.0f, dot(line, line));
            const Vec3 bend = knee - (hip + line * t);
            const Vec3 hint = normalized(bend) * std::min(1.0f, length(bend) / (0.03f * kU)) + fwd * 0.5f;
            solve_two(P, sk.hip[s], sk.knee[s], sk.ankle[s], tpos, hint, 1.0f);
            turn_sub(P, sk.ankle[s], trot * conjugate(quat_of(P[sk.ankle[s]])), P[sk.ankle[s]].o);
            // Footsteps while walking: the animation's ankle coming down to the floor.
            const float hgt = feet.y - a.o.y;  // over the floor (y down)
            f.lowest = std::min(f.lowest + 0.01f * kU * dt, hgt);
            f.since_step += dt;
            if (walking && hgt < f.lowest + 0.015f * kU && f.last_h >= f.lowest + 0.015f * kU && f.since_step > 0.2f) {
                footstep(s, st.speed > 2.5f ? 0.22f : 0.12f);
                f.since_step = 0;
            }
            f.last_h = hgt;
        }
    } else st.feet_valid = false;

    // 5, 6. Arms and hands at the controllers (the ghost copy first takes the body as it stands now).
    static Bone G[kN];
    std::memcpy(G, P, sizeof P);
    bool posed = false;
    for (int h = 0; h < 2; h++) {
        st.beyond[h] = false;
        if (!hands[h].valid) continue;
        arm_to(P, h, hands[h].shown, hands[h].curl, false);
        posed = true;
        if (st.beyond[h] != st.beyond_logged[h]) {
            st.beyond_logged[h] = st.beyond[h];
            // The first 40 changes a hand, then every 50th (session 16: a hand held at the edge of her reach flips it
            // often; vr236 wrote 200 of these lines).
            static int changes[2];
            if (changes[h] < 40 || changes[h] % 50 == 0)
                rt_log("VR body: frame %d: the %s controller is %s (change %d)", rt_frame, h == kLeft ? "left" : "right",
                       st.beyond[h] ? "past her arm's reach (her hand stays on the arm; no ghost: only for a hand in a "
                                      "surface)"
                                    : "back within her reach",
                       changes[h] + 1);
            changes[h]++;
        }
    }
    st.ghost_bits = 0;
    if (opt.ghost_hands && sk.fingers)
        for (int h = 0; h < 2; h++)
            if (hands[h].valid && hands[h].inside) {  // owner message 45: only pushed into a surface
                arm_to(G, h, hands[h].grip, hands[h].want, true);
                st.ghost_bits |= 1 << h;
            }
    if (st.ghost_bits) {
        std::memcpy(st.ghost, G, sizeof G);
        st.ghost_frame = rt_frame;
    }
    // Hands not tracked: her fingers rest open on her own hands (her hand bones as the game posed them).
    if (sk.fingers) {
        static const float kRest[5] = {0.2f, 0.25f, 0.3f, 0.35f, 0.4f};
        for (int h = 0; h < 2; h++)
            if (!hands[h].valid) pose_fingers(P, h, kRest);
        st.fingers_frame = rt_frame;
    }

    // 7. The fades. Her trunk: only with the eyes inside it (within 10 cm of her spine's line, pelvis to chest: a deep
    // lean or crouch into her own body), or her chest bone come within 21 cm of the eyes (out of it again past 23.5 cm),
    // or while she is knocked down or grabbed: Jak's rule (his chest within 28 cm, 40 standing) on her own measure (31 cm
    // standing, 24 looking down 55 degrees, 19 at 75: there the near fade hollowed her top's middle and left its edges
    // as a white shell, run vr56). Looking down 55 degrees keeps her whole: her top, her skirt's edge, her shoes.
    {
        const Vec3 a = P[kPelvis].o, b = P[kChest].o, ab = b - a;
        const float t = std::clamp(dot(eye - a, ab) / std::max(1.0f, dot(ab, ab)), 0.0f, 1.0f);
        const bool inside = length(eye - (a + ab * t)) < 0.10f * kU;
        st.chest_d = length(eye - b) / kU;
        st.chest_close = st.chest_d < (st.chest_close ? 0.235f : 0.21f);
        st.trunk.update(opt.body_fade && (inside || st.chest_close || st.turned_over));
        st.over.update(opt.body_fade && st.turned_over);
        for (int s = 0; s < 2; s++) {
            const Vec3 hip = P[sk.hip[s]].o, knee = P[sk.knee[s]].o, ank = P[sk.ankle[s]].o;
            const bool near = std::min(length(knee - eye), length(ank - eye)) < 0.30f * kU;
            const bool raised = knee.y < hip.y || ank.y < hip.y;  // y down
            st.leg[s].update(opt.body_fade && (near || raised));
        }
    }

    // What the draws are matched against (body_cut), and her head for the cut.
    for (int b = 0; b < kN; b++) st.drawn[b] = P[b].o;
    st.blends = 0;
    if (m->blend_mats && m->blend_bones)
        for (int j = 0; j < m->blend_count && j < 128; j++) {
            const int k = m->blend_bones[2 * j + 1];
            if (k >= kN) continue;
            const Bone a = load(m->blend_mats + 16 * j);
            st.blend_o[st.blends] = apply(P[k], a.o);
            for (int i = 0; i < 3; i++) st.blend_r[st.blends][i] = apply_dir(P[k], a.r[i]);
            st.blend_of[st.blends] = (int16_t)k;
            st.blend_cls[st.blends++] = sk.cls[k];
        }
    st.bones_frame = rt_frame;
    heather_head = P[kHead].o + Vec3{0.0f, -12.0f, 0.0f};
    heather_head_frame = rt_frame;
    if (posed) arms_ik_frame = rt_frame;
    std::memcpy(st.out, P, sizeof P);
    if (posed) ik_checks(P);  // (session 45: the brief's automated validation)
    for (int b = 0; b < kN; b++) store(bones + 16 * b, P[b]);

    // SH3_BODY_LOG=N (the PC rig): every N frames, the eyes and her upper body in her own axes from her feet (cm ahead,
    // to her right, up), as posed: where the view sits in her body.
    static int body_log = -2, body_logged = 0;
    if (body_log == -2) body_log = getenv("SH3_BODY_LOG") ? atoi(getenv("SH3_BODY_LOG")) : 0;
    if (body_log > 0 && rt_frame % body_log == 0 && body_logged < 80) {
        body_logged++;
        const Vec3 rt{-fwd.z, 0.0f, fwd.x};
        auto cm = [&](Vec3 p, char* out) {
            const Vec3 d = p - feet;
            std::snprintf(out, 40, "%.1f %.1f %.1f", dot(d, fwd) / kU * 100.0f, dot(d, rt) / kU * 100.0f,
                          -d.y / kU * 100.0f);
        };
        char e[40], le[40], hd[40], nk[40], ch[40], cl[40], sh[40], pv[40], el0[40], el1[40];
        cm(eye, e), cm(neck_w, le), cm(P[kHead].o, hd), cm(P[kNeck].o, nk), cm(P[kChest].o, ch);
        cm(P[sk.collar[kRight]].o, cl), cm(P[sk.shoulder[kRight]].o, sh), cm(P[kPelvis].o, pv);
        cm(P[sk.elbow[kLeft]].o, el0), cm(P[sk.elbow[kRight]].o, el1);
        rt_log("VR body place: frame %d: eyes %s, the player's neck %s | her head %s, neck %s, chest %s, right collar %s, "
               "right shoulder %s, pelvis %s | crouch %.1f cm, lifted %.1f cm, hung %.1f cm, lean %.1f deg, trunk fade %.2f (chest %.1f cm), twist %.0f %.0f deg, elbows "
               "%s %s", rt_frame, e, le, hd, nk,
               ch, cl, sh, pv, st.drop / kU * 100.0f, st.lift / kU * 100.0f, length(st.hang) / kU * 100.0f, quat_angle(st.lean) * 180.0f / kPi, st.trunk.faded(), st.chest_d * 100.0f, st.twist_deg[0],
               st.twist_deg[1], el0, el1);
    }

    static int dump_at = -2;  // SH3_VSC_DUMP=N (the PC rig): the body's pose in frame N
    if (dump_at == -2) dump_at = getenv("SH3_VSC_DUMP") ? atoi(getenv("SH3_VSC_DUMP")) : -1;
    if (rt_frame == dump_at) {
        rt_log("VR body: frame %d: lean %.1f deg, crouch %.1f cm, hung %.1f cm, bend to reach %.1f deg, walk %.2f (%.2f m/s), turned "
               "over %d, fades trunk %.2f legs %.2f %.2f", rt_frame, quat_angle(st.lean) * 180.0f / kPi,
               st.drop / kU * 100.0f, length(st.hang) / kU * 100.0f, quat_angle(st.bend) * 180.0f / kPi, st.walk, st.speed, st.turned_over,
               st.trunk.faded(), st.leg[0].faded(), st.leg[1].faded());
        for (int h = 0; h < 2; h++) {
            if (!hands[h].valid) continue;
            const Bone want = hand_at(h, hands[h].shown);
            rt_log("VR body: %s hand at %.0f %.0f %.0f (wanted %.0f %.0f %.0f, %.1f off), elbow %.0f %.0f %.0f, curls %.2f "
                   "%.2f %.2f %.2f %.2f", h == kLeft ? "left" : "right", P[sk.hand[h]].o.x, P[sk.hand[h]].o.y,
                   P[sk.hand[h]].o.z, want.o.x, want.o.y, want.o.z, length(P[sk.hand[h]].o - want.o), P[sk.elbow[h]].o.x,
                   P[sk.elbow[h]].o.y, P[sk.elbow[h]].o.z, hands[h].curl[0], hands[h].curl[1], hands[h].curl[2],
                   hands[h].curl[3], hands[h].curl[4]);
        }
        for (int s = 0; s < 2; s++)
            rt_log("VR body: %s foot at %.0f %.0f %.0f, the game's %.0f %.0f %.0f, stepping %d", s ? "right" : "left",
                   P[sk.ankle[s]].o.x, P[sk.ankle[s]].o.y, P[sk.ankle[s]].o.z, anim[sk.ankle[s]].o.x,
                   anim[sk.ankle[s]].o.y, anim[sk.ankle[s]].o.z, st.feet[s].stepping);
    }
    return 1;
}

bool own_hands_now() {
    return active && sk.state == 1 && sk.fingers && st.fingers_frame == rt_frame && view_mode == ViewMode::kFirstPerson &&
           !ik_off(1024);  // testing: 1024 the game's own rigid hands
}

int ghost_bones(float* out, int n) {
    if (n != kN || st.ghost_frame != rt_frame || !st.ghost_bits || !own_hands_now()) return 0;
    for (int b = 0; b < kN; b++) store(out + 16 * b, st.ghost[b]);
    return st.ghost_bits;
}

namespace {
bool ghost_on = false;
bool item_on = false;  // the flashlight's own draw in the hand (sh3.c): a held thing, faded only right at the eyes
}
void ghost_pass(bool on) { ghost_on = on; }
void item_pass(bool on) { item_on = on; }
// 0.1.10: a draw of her own pose (not the ghost's faded copy of another, not the flashlight held)
bool ik_plain_pass() { return !ghost_on && !item_on; }

// The chest lamp (session 12, vr188): a point riding on her chest as the game posed it (the game's light, 0x712C1D0,
// from its animation) carried to where VR's pose puts her chest (her lean and crouch), so the lamp, the light it
// gives and her shadow's lamp stay on the chest drawn: with the game's place her own trunk stood ahead of the lamp
// in the game's weapon stances and shaded the beam's middle. False without a whole pose of one frame, or for a carry
// over 60 cm (a load, a scene).
bool ik_chest_carry(Vec3 p, Vec3& out) {
    if (sk.state != 1 || st.bones_frame < rt_frame - 1 || anim_frame != st.bones_frame) return false;
    const Bone& a = anim[kChest];
    const Bone& b = st.out[kChest];
    const Vec3 w = p - a.o;
    Vec3 l;
    float* lv[3] = {&l.x, &l.y, &l.z};
    for (int i = 0; i < 3; i++) {
        const float s = dot(a.r[i], a.r[i]);
        if (s < 1e-8f) return false;
        *lv[i] = dot(w, a.r[i]) / s;  // the game's bones may carry a scale: undone per axis
    }
    out = apply(b, l);
    return std::isfinite(out.x + out.y + out.z) && length(out - p) < 0.6f * kU;
}

// LIST 24 (session 13): the extra weapons (slots 9, 10, 13, 14, 17: no mesh signature, so sh3vr_combat.cpp cannot
// place them at the controller) hang on her ANIMATED hand as the game holds every weapon (its bone 0 on her hand bone,
// session 5). A bone of such a model, as the game keeps it (rows 0-2 its axes, row 3 its origin, world units), carried
// with the hand from the game's pose of it to VR's: her IK hand at the controller. False without a whole pose of this
// frame or the last, or when `on_hand` and the bone's origin is over 12 cm from her animated hand's (not on her hand).
bool ik_hand_carry(int h, float* m, bool on_hand) {
    if (sk.state != 1 || h < 0 || h > 1 || st.bones_frame < rt_frame - 1 || anim_frame != st.bones_frame) return false;
    const Bone& a = anim[sk.hand[h]];
    const Bone& b = st.out[sk.hand[h]];
    const Bone w = load(m);
    if (on_hand && length(w.o - a.o) > 0.12f * kU) return false;
    float inv[3];
    for (int i = 0; i < 3; i++) {
        const float s = dot(a.r[i], a.r[i]);
        if (s < 1e-8f) return false;
        inv[i] = 1.0f / s;  // the game's bones may carry a scale: undone per axis
    }
    auto local = [&](Vec3 d) { return Vec3{dot(d, a.r[0]) * inv[0], dot(d, a.r[1]) * inv[1], dot(d, a.r[2]) * inv[2]}; };
    Bone out;
    for (int i = 0; i < 3; i++) out.r[i] = apply_dir(b, local(w.r[i]));
    out.o = apply(b, local(w.o - a.o));
    if (!std::isfinite(out.o.x + out.o.y + out.o.z) || length(out.o - w.o) > 1.5f * kU) return false;
    store(m, out);
    return true;
}

// 0.1.9 (owner 164, the video's 9:09-9:15: "the mirror in the game didnt show the vr body moving accurately"; "not
// sure if thats the only mirror in the game"). A mirror is the game drawing her model a second time with her own
// animation's bones reflected about the glass (the mall restroom's, vr451: flag 0x2000, its world her struct's +0x310;
// x -> -122000.6 - x, every bone the game poses within 1 unit of her animation's reflected), so it kept the game's pose
// while VR posed her, and its hands (her finger hands, on bones the game never poses in play) were missing. Such a draw
// is told by its bones alone, whatever the mirror: one map X, a reflection (rows orthonormal, turned over), takes her
// animation's pose (this frame's, or the last when the mirror comes first) onto the draw's, bone for bone, within 15
// cm for every bone the game poses (those within 2.5 m of her root); then the draw is given VR's pose through it
// (out * X), her fingers with it. X (rows its axes, row 3 its origin) is kept for the draw's held flashlight and its
// weapon (sh3.c, sh3vr_combat.cpp). 0: not her reflection (left as the game posed it).
namespace {
Bone mirror_x;
int mirror_x_frame = -100;
int mirror_told = -100000, mirror_refused_told = -100000, mirror_count = 0;
}
int ik_mirror_bones(float* bones, int n) {
    if (!active || n != kN || sk.state != 1 || view_mode != ViewMode::kFirstPerson) return 0;
    if (st.bones_frame < rt_frame - 1 || anim_frame != st.bones_frame) return 0;  // no VR pose of this frame or the last
    const Bone& A0 = anim[kUpperRoot];
    for (int i = 0; i < 3; i++)
        if (std::fabs(length(A0.r[i]) - 1.0f) > 0.02f) return 0;  // her root carries a scale: no rigid map from it
    const Bone X = compose(rigid_inverse(A0), load(bones + 16 * kUpperRoot));
    for (int i = 0; i < 3; i++)
        if (std::fabs(length(X.r[i]) - 1.0f) > 0.02f || std::fabs(dot(X.r[i], X.r[(i + 1) % 3])) > 0.02f) return 0;
    if (dot(X.r[0], cross(X.r[1], X.r[2])) > 0.0f) return 0;  // not turned over: a copy, not a reflection
    int checked = 0;
    float worst = 0;
    for (int b = 0; b < kN; b++) {
        if (length(anim[b].o - A0.o) > 2.5f * kU) continue;  // a bone the game leaves unposed in play (her fingers)
        const Vec3 got = load(bones + 16 * b).o;
        if (!std::isfinite(got.x + got.y + got.z)) return 0;
        worst = std::max(worst, length(apply(X, anim[b].o) - got));
        checked++;
    }
    if (checked < 20 || worst > 0.15f * kU) {
        if (rt_frame - mirror_refused_told >= 600) {
            mirror_refused_told = rt_frame;
            rt_log("VR: frame %d: a reflected draw of her model not matched to her pose (%d bones, %.1f cm off at worst): "
                   "left as the game posed it", rt_frame, checked, worst / kU * 100.0f);
        }
        return 0;
    }
    for (int b = 0; b < kN; b++) store(bones + 16 * b, compose(st.out[b], X));
    mirror_x = X;
    mirror_x_frame = rt_frame;
    mirror_count++;
    if (rt_frame - mirror_told >= 600) {
        mirror_told = rt_frame;
        rt_log("VR: frame %d: her reflection (a mirror) drawn with her VR pose: %d draws since the last line; her pose "
               "of frame %d mapped bone for bone (%d bones within %.1f cm), the map's x row %.3f %.3f %.3f, origin %.1f "
               "%.1f %.1f", rt_frame, mirror_count, st.bones_frame, checked, worst / kU * 100.0f, X.r[0].x, X.r[0].y,
               X.r[0].z, X.o.x, X.o.y, X.o.z);
        mirror_count = 0;
    }
    return 1;
}
// The mirror's map of this frame or the last (row-vector, as the bones): false without one.
bool ik_mirror_map(float x[16]) {
    if (rt_frame - mirror_x_frame > 1) return false;
    store(x, mirror_x);
    return true;
}
// An extra weapon (no hold of its own: ik_hand_carry) in a mirror's reflection of her: each bone back through the
// glass, carried from her animated hand to her hand as posed, reflected again; holstered, collapsed (not drawn). False
// without the mirror's map, or when it does not hang on her reflected animated hand (left as the game drew it).
bool ik_mirror_carry(int h, float* bones, int n, bool in_hand) {
    if (rt_frame - mirror_x_frame > 1 || n < 1) return false;
    const Bone ix = rigid_inverse(mirror_x);
    float m[16];
    store(m, compose(load(bones), ix));
    if (!ik_hand_carry(h, m, true)) return false;
    for (int b = 0; b < n; b++) {
        float* mb = bones + 16 * b;
        if (!in_hand) {
            for (int i = 0; i < 12; i++) mb[i] = 0.0f;
            continue;
        }
        store(m, compose(load(mb), ix));
        if (ik_hand_carry(h, m, false)) store(mb, compose(load(m), mirror_x));
    }
    return true;
}

// 0.1.10 (owner 172): hand h's bones as last drawn (world, this frame's pose or the last's): the wrist (its hand bone),
// the four knuckles (index to little finger) and the thumb's three joints; false with no pose of hers that recent.
bool ik_hand_drawn(int h, Vec3& wrist, Vec3 knuckle[4], Vec3 thumb[3]) {
    if (st.bones_frame < rt_frame - 1 || sk.state != 1 || !sk.fingers || h < 0 || h > 1) return false;
    wrist = st.drawn[sk.hand[h]];
    for (int f = kIndex; f <= kPinky; f++) knuckle[f - kIndex] = st.drawn[sk.finger[h][f][0]];
    for (int j = 0; j < 3; j++) thumb[j] = st.drawn[sk.finger[h][kThumb][j]];
    return true;
}
// ... and every finger's joints as last drawn (world: each segment's bone's origin, thumb to little finger)
bool ik_fingers_drawn(int h, Vec3 joint[5][3]) {
    if (st.bones_frame < rt_frame - 1 || sk.state != 1 || !sk.fingers || h < 0 || h > 1) return false;
    for (int f = 0; f < 5; f++)
        for (int j = 0; j < 3; j++) joint[f][j] = st.drawn[sk.finger[h][f][j]];
    return true;
}

// ... which of her hands a bone of a draw's palette is (its origin, world, as body_cut matches them): the hand's own
// bone, a finger's or a blend riding on one of those; -1 any other, or no pose of hers that recent.
int ik_hand_of_bone(Vec3 o, bool* own, int* seg, const Vec3* axes) {
    if (own) *own = false;
    if (seg) *seg = -1;
    if (st.bones_frame < rt_frame - 1 || sk.state != 1 || !sk.fingers) return -1;
    auto at = [&](Vec3 p) {
        return std::fabs(p.x - o.x) < 0.5f && std::fabs(p.y - o.y) < 0.5f && std::fabs(p.z - o.z) < 0.5f;
    };
    // (0.1.10, build 286: a bone of her forearm's, a twist bone, has its origin at her wrist as her hand's bone does: its
    // skin is told apart by its axes, within 2 degrees, when the draw's are given)
    auto turned = [&](const Vec3 r[3]) {
        if (!axes) return true;
        for (int i = 0; i < 3; i++) {
            const float la = length(axes[i]), lr = length(r[i]);
            if (!(la > 1e-6f && lr > 1e-6f) || dot(axes[i], r[i]) < 0.9994f * la * lr) return false;
        }
        return true;
    };
    for (int h = 0; h < 2; h++) {
        // (the finger segment bone b is, finger * 3 + segment; -1 none of this hand's)
        auto seg_of = [&](int b) {
            for (int f = 0; f < 5; f++)
                for (int j = 0; j < 3; j++)
                    if (sk.finger[h][f][j] == b) return f * 3 + j;
            return -1;
        };
        if (at(st.drawn[sk.hand[h]]) && turned(st.out[sk.hand[h]].r)) {
            if (own) *own = true;  // (the hand's own bone: what moves with it alone, not with a finger)
            return h;
        }
        for (int f = 0; f < 5; f++)
            for (int j = 0; j < 3; j++)
                if (at(st.drawn[sk.finger[h][f][j]]) && turned(st.out[sk.finger[h][f][j]].r)) {
                    if (seg) *seg = f * 3 + j;
                    return h;
                }
        for (int k = 0; k < st.blends; k++) {
            const int b = st.blend_of[k];
            if ((b != sk.hand[h] && seg_of(b) < 0) || !at(st.blend_o[k]) || !turned(st.blend_r[k])) continue;
            if (own) *own = b == sk.hand[h];  // (a blend riding on the hand's bone moves with it)
            if (seg) *seg = seg_of(b);        // (... on a finger's, with that segment)
            return h;
        }
    }
    return -1;
}
int ik_forearm_of_bone(Vec3 o, const Vec3* axes) {
    if (st.bones_frame < rt_frame - 1 || sk.state != 1) return -1;
    if (ik_hand_of_bone(o, nullptr, nullptr, axes) >= 0) return -1;
    for (int h = 0; h < 2; h++) {
        // (her forearm's bones: at her elbow, a twist bone at her wrist, and the one most of her forearm's skin is on,
        // its origin 14% along from her elbow and 0.6 cm off the line (SH3_ARM_DIAG, vr554): their origins within
        // 1.5 cm of her forearm's line, elbow to wrist; her upper arm's and her hand's lie far off it or are her hand's)
        const Vec3 E = st.drawn[sk.elbow[h]], W = st.drawn[sk.hand[h]], d = W - E;
        const float L2 = dot(d, d);
        if (!(L2 > 1e-6f)) continue;
        const float t = std::clamp(dot(o - E, d) / L2, 0.0f, 1.0f);
        if (length(o - (E + d * t)) < 0.015f * kU) return h;
    }
    return -1;
}

// Session 38 (owner 178, the rig's pictures): how far hand h's wrist is bent as last drawn (degrees: her rest pose's hand
// on her forearm there, straight, against the hand drawn), -1 before her arms are solved.
float ik_wrist_bend(int h) {
    if (sk.state != 1 || h < 0 || h > 1) return -1.0f;
    return st.wrist_bend_deg[h];
}
// Session 49 (build 349): hand h's wrist as last drawn, toward the palm (+) or back and to the side (degrees; + toward
// the index finger on the right hand, the little finger on the left), and its share of the wrist's range (1 at its
// edge: wrist_strain's, 80 toward the palm, 70 back, 20 toward the thumb, 30 toward the little finger, joined as an
// ellipse); false before it is measured.
bool ik_wrist_split(int h, float& flex, float& dev, float& share) {
    if (sk.state != 1 || h < 0 || h > 1 || !st.drawn_split_ok[h]) return false;
    flex = st.drawn_flex[h], dev = st.drawn_dev[h];
    wrist_strain(h, flex, dev, &share);
    return true;
}

// LIST 50: hand h's forearm as drawn this frame (world): elbow to wrist; false before her bones are posed.
bool ik_forearm(int h, Vec3& elbow, Vec3& wrist, Vec3* watch_out) {
    if (st.bones_frame != rt_frame || sk.state != 1 || h < 0 || h > 1) return false;
    elbow = st.drawn[sk.elbow[h]];
    wrist = st.drawn[sk.hand[h]];
    if (watch_out) *watch_out = st.watch_frame[h] == rt_frame ? st.watch_out[h] : Vec3{};
    return true;
}

int own_capsules(Capsule* out, int max) {
    if (st.bones_frame != rt_frame || sk.state != 1) return 0;
    int n = 0;
    auto add = [&](Vec3 a, Vec3 b, float r) {
        if (n < max) out[n++] = {a, b, r * kU};
    };
    for (int h = 0; h < 2; h++) {
        const Vec3 S = st.drawn[sk.shoulder[h]], E = st.drawn[sk.elbow[h]], W = st.drawn[sk.hand[h]];
        // Her own sizes (the probes add 1.2 cm): a floor or wall beside her hand is not her (run vr26: 5 cm
        // round the palm took the floor under it for her hand).
        add(S, E, 0.05f);
        add(E, W, 0.04f);
        if (!sk.fingers) {
            add(W, W, 0.08f);
            continue;
        }
        add(W, st.drawn[sk.finger[h][kMiddle][0]], 0.03f);
        for (int f = 0; f < 5; f++) {
            const int* c = sk.finger[h][f];
            add(st.drawn[c[0]], st.drawn[c[1]], 0.016f);
            add(st.drawn[c[1]], st.drawn[c[2]], 0.014f);
            const Vec3 tip = st.drawn[c[2]] + (st.drawn[c[2]] - st.drawn[c[1]]) * 0.8f;
            add(st.drawn[c[2]], tip, 0.013f);
        }
    }
    // Her legs and trunk: crouched, her knees come out in front of her (run vr29: the arm's line behind her thigh read
    // as a wall and held her hand there).
    for (int s = 0; s < 2; s++) {
        add(st.drawn[sk.hip[s]], st.drawn[sk.knee[s]], 0.08f);
        add(st.drawn[sk.knee[s]], st.drawn[sk.ankle[s]], 0.06f);
    }
    add(st.drawn[kPelvis], st.drawn[kChest], 0.15f);
    return n;
}

// LIST 56, her shadow from her own mesh (session 14; the owner, 62-64: "the ratchet and clank shadow works fine and
// shows the whole body... in the images, shadows seem to be cut off, inconsistent", "dont take shortcuts and be proper
// and efficient"). Session 12 cast capsules round her bones, each a prism counted the z-pass way: a caster whose
// volume held the eyes had to be left out whole (or the count turned over there) and a capsule is not her shape, so her
// shadow came and went by pieces and showed rounded sticks. Now each skinned draw of hers in the eyes (her parts, the
// weapon in her hand and a part held for a reload: d3d8.c her_shadow_capture) comes here with the constants it was
// drawn with and is skinned as the game's vertex shader skins it (F0000020/21, run vr102's text: three weights at +12
// and a fourth of 1 less their sum, each weight's palette slot a byte at +24 times c0.w / 255, three rows a bone from
// c48 + 3 slot; the normal at +28 by the same rows). Her shadow is cast from that very mesh (shadow_mesh).
namespace {
struct ShadowPart {
    uint32_t key = 0;
    int frame = -100000;
    int kind = 0;               // 0 her body, 1 the weapon or a part in her hand
    std::vector<Vec3> pos;      // its vertices skinned (world)
    std::vector<uint16_t> tri;  // 3 a face, wound so its cross product points out of her (its skinned normals' side)
};
constexpr int kShadowParts = 48;
ShadowPart shadow_parts[kShadowParts];
int shadow_parts_frame = -100000;  // the last frame a part was caught
}  // namespace

void shadow_part(const uint8_t* v48, int nv, const uint16_t* tris, int nt, const float* c, uint32_t key, int kind) {
    if (ghost_on || item_on || view_mode != ViewMode::kFirstPerson || !v48 || !tris || !c || nv <= 0 || nt <= 0) return;
    // this draw's own slot (the same draw each frame), else the one longest unused
    ShadowPart* s = nullptr;
    ShadowPart* oldest = &shadow_parts[0];
    for (auto& p : shadow_parts) {
        if (p.key == key && p.frame > -100000) {
            s = &p;
            break;
        }
        if (p.frame < oldest->frame) oldest = &p;
    }
    if (!s) s = oldest;
    s->key = key, s->frame = rt_frame, s->kind = kind;
    shadow_parts_frame = rt_frame;
    static std::vector<Vec3> nrm;
    s->pos.resize((size_t)nv);
    nrm.resize((size_t)nv);
    const float one = c[0], scale = c[3] / 255.0f;
    for (int i = 0; i < nv; i++) {
        const uint8_t* x = v48 + (size_t)i * 48;
        float f[12];
        std::memcpy(f, x, sizeof f);
        const float w[4] = {f[3], f[4], f[5], one - one * (f[3] + f[4] + f[5])};
        Vec3 p{}, n{};
        for (int k = 0; k < 4; k++) {
            if (w[k] == 0.0f) continue;
            const int a0 = (int)std::floor((float)x[24 + k] * scale + 1e-3f);
            if (a0 < 0 || a0 > 45) continue;
            const float* r = c + (48 + a0) * 4;
            p = p + Vec3{r[0] * f[0] + r[1] * f[1] + r[2] * f[2] + r[3], r[4] * f[0] + r[5] * f[1] + r[6] * f[2] + r[7],
                         r[8] * f[0] + r[9] * f[1] + r[10] * f[2] + r[11]} * w[k];
            n = n + Vec3{r[0] * f[7] + r[1] * f[8] + r[2] * f[9], r[4] * f[7] + r[5] * f[8] + r[6] * f[9],
                         r[8] * f[7] + r[9] * f[8] + r[10] * f[9]} * w[k];
        }
        s->pos[(size_t)i] = p;
        nrm[(size_t)i] = n;
    }
    s->tri.clear();
    s->tri.reserve((size_t)nt * 3);
    for (int t = 0; t < nt; t++) {
        uint16_t a = tris[t * 3], b = tris[t * 3 + 1], cc = tris[t * 3 + 2];
        if (a >= nv || b >= nv || cc >= nv) continue;
        const Vec3 g = cross(s->pos[b] - s->pos[a], s->pos[cc] - s->pos[a]);
        if (dot(g, nrm[a] + nrm[b] + nrm[cc]) < 0) std::swap(b, cc);
        s->tri.push_back(a), s->tri.push_back(b), s->tri.push_back(cc);
    }
}

namespace {
// Her shadow's volume from her mesh (world triangles, 9 floats each, wound outward by the cross product; `flip` turns
// them for the game camera): every face of hers lit by the lamp (its outside towards the lamp, its middle in the beam
// within `cone`, nearer than `reach`, farther than `clear`) is a closed prism away from the lamp; the prisms of all
// the lit faces are drawn as one volume: the faces themselves (the near cap), the same pushed `len` away from the lamp
// (the far cap, turned over) and a side on each edge as many times as the lit faces' turns about it leave over (an edge
// two lit faces share both ways cancels; a seam's or a part's border edge stays), so it counts as the sum of the
// prisms, with no inner walls. Corners are welded on a 1/32-unit grid (a seam's two vertices, or two parts meeting,
// are one corner, the volume built from those places so faces meeting there meet exactly). Counted the z-fail way
// (d3d8.c vr_her_shadow), which a closed volume needs and which stays right with the eyes inside it (session 12's
// count had to leave such casters out). -1: no part of hers caught in the last two frames; 0 nothing lit.
struct WeldCell {
    int32_t x, y, z;
    int id, gen;
};
struct EdgeCell {
    uint32_t a, b;
    int count, gen;
};
constexpr int kWeldSize = 1 << 15, kEdgeSize = 1 << 17, kMaxShadowCorners = 16384;
WeldCell weld_cells[kWeldSize];
EdgeCell edge_cells[kEdgeSize];
Vec3 shadow_near[kMaxShadowCorners], shadow_far[kMaxShadowCorners];
int shadow_gen = 0;

int shadow_mesh(Vec3 lp, Vec3 ld, bool flip, float cone, float reach, float clear, float len, float* out, int max_tris,
                int counts[5]) {
    if (shadow_parts_frame < rt_frame - 1) return -1;
    shadow_gen++;
    int ncorner = 0;
    auto corner_id = [&](Vec3 p) {
        const int32_t qx = (int32_t)std::lround(p.x * 32.0f), qy = (int32_t)std::lround(p.y * 32.0f),
                      qz = (int32_t)std::lround(p.z * 32.0f);
        const uint32_t h = ((uint32_t)qx * 73856093u) ^ ((uint32_t)qy * 19349663u) ^ ((uint32_t)qz * 83492791u);
        for (int probe = 0; probe < kWeldSize; probe++) {
            WeldCell& w = weld_cells[(h + (uint32_t)probe) & (kWeldSize - 1)];
            if (w.gen != shadow_gen) {
                if (ncorner >= kMaxShadowCorners) return -1;
                w = {qx, qy, qz, ncorner, shadow_gen};
                shadow_near[ncorner] = {(float)qx / 32.0f, (float)qy / 32.0f, (float)qz / 32.0f};
                return ncorner++;
            }
            if (w.x == qx && w.y == qy && w.z == qz) return w.id;
        }
        return -1;
    };
    static std::vector<int> lit, used;
    lit.clear();
    used.clear();
    const int max_lit = max_tris / 2;
    int parts = 0, unlit = 0, kinds[2] = {0, 0};
    for (const auto& s : shadow_parts) {
        if (s.frame < rt_frame - 1 || s.pos.empty()) continue;
        parts++;
        for (size_t t = 0; t + 2 < s.tri.size(); t += 3) {
            const Vec3 a = s.pos[s.tri[t]], b = s.pos[s.tri[t + 1]], c = s.pos[s.tri[t + 2]];
            const Vec3 m = (a + b + c) * (1.0f / 3.0f), d = m - lp;
            const float l = length(d);
            if (dot(cross(b - a, c - a), lp - m) <= 0 || l > reach || l < clear || dot(d, ld) < cone * l) {
                unlit++;
                continue;
            }
            if ((int)lit.size() / 3 >= max_lit) break;
            const int ia = corner_id(a), ib = corner_id(b), ic = corner_id(c);
            if (ia < 0 || ib < 0 || ic < 0 || ia == ib || ib == ic || ia == ic) continue;
            lit.push_back(ia), lit.push_back(ib), lit.push_back(ic);
            kinds[s.kind ? 1 : 0]++;
        }
    }
    // each lit face's edges, counted by their turn (+1 from the lower corner to the higher, -1 back)
    for (size_t t = 0; t < lit.size(); t += 3)
        for (int e = 0; e < 3; e++) {
            const uint32_t u = (uint32_t)lit[t + (size_t)e], v = (uint32_t)lit[t + (size_t)((e + 1) % 3)];
            const uint32_t lo = std::min(u, v), hi = std::max(u, v);
            const uint32_t h = lo * 2654435761u ^ hi * 40503u;
            for (int probe = 0; probe < kEdgeSize; probe++) {
                const int at = (int)((h + (uint32_t)probe) & (kEdgeSize - 1));
                EdgeCell& ec = edge_cells[at];
                if (ec.gen != shadow_gen) {
                    ec = {lo, hi, 0, shadow_gen};
                    used.push_back(at);
                }
                if (ec.a == lo && ec.b == hi) {
                    ec.count += u == lo ? 1 : -1;
                    break;
                }
            }
        }
    int sides = 0;
    for (const int at : used) sides += std::abs(edge_cells[at].count);
    const int nlit = (int)lit.size() / 3;
    counts[0] = kinds[0], counts[1] = kinds[1], counts[2] = sides, counts[3] = unlit, counts[4] = parts;
    if (nlit == 0) return 0;
    if (2 * nlit + 2 * sides > max_tris) {
        static int told = 0;
        if (told++ < 5)
            rt_log("VR: frame %d: her shadow from her mesh is over its %d triangles (%d faces lit, %d sides): not cast",
                   rt_frame, max_tris, nlit, sides);
        return 0;
    }
    for (int i = 0; i < ncorner; i++) shadow_far[i] = shadow_near[i] + normalized(shadow_near[i] - lp) * len;
    int n = 0;
    auto tri = [&](Vec3 a, Vec3 b, Vec3 c) {
        if (flip) std::swap(b, c);
        float* o = out + n * 9;
        o[0] = a.x, o[1] = a.y, o[2] = a.z, o[3] = b.x, o[4] = b.y, o[5] = b.z, o[6] = c.x, o[7] = c.y, o[8] = c.z;
        n++;
    };
    const Vec3* P = shadow_near;
    const Vec3* F = shadow_far;
    for (size_t t = 0; t < lit.size(); t += 3) {
        const int a = lit[t], b = lit[t + 1], c = lit[t + 2];
        tri(P[a], P[b], P[c]);
        tri(F[a], F[c], F[b]);
    }
    for (const int at : used) {
        const EdgeCell& ec = edge_cells[at];
        if (ec.count == 0) continue;
        const int from = (int)(ec.count > 0 ? ec.a : ec.b), to = (int)(ec.count > 0 ? ec.b : ec.a);
        for (int k = std::abs(ec.count); k > 0; k--) {
            tri(P[from], F[from], P[to]);
            tri(P[to], F[from], F[to]);
        }
    }
    return n;
}
}  // namespace

// LIST 56, her shadow (session 12; owner messages 49-50: "making sure heathers full body ik is also taken into account
// for the games stencil shadows", "be sure all objects like weapons, melee weapons, etc, also are taken into account").
// The game's stencil shadows are only the room's own geometry: 0x491320 sets 0x48B930's states and 0x491030 draws the
// area's casters (0x687F30); in vr183's frame 7455 her one part draw was outside any stencil pass and no shadow of her
// shows in the pictures. So VR adds hers to that same count: her body as drawn this frame (the IK's bones: head, neck,
// trunk, collars, arms, palms, every finger joint, legs, feet), the weapon in her hand (guns and melee: its measured
// capsules, the muzzle flash's left out) and a magazine, shell or battery held for a reload, each a closed volume from
// the flashlight drawn into the game's stencil at its darkening step (d3d8.c), so her shadow is the game's own: as
// soft, from the same lamp, at half its darkness (0.1.3, owner 84: counted after the room's). A caster is a quad
// through its capsule's axis across the light's way (a palm
// flat in its own plane), its prism running 8 m on from the lamp; the triangles are wound outward and turned so the
// game's camera takes their outsides as its front faces (D3D's clockwise), as the game's volumes are counted: front
// faces add one, back faces take one away (the stencil starts at 16, shadow at 17 and over: a miscount only loses a
// little shadow, it never darkens). Left out: a caster the lamp is in or at (her chest round the chest lamp, the hand
// round a held lamp), one over 3 m from it or more than 50 degrees off the beam, and one whose volume the eyes are in.
// Session 14: cast from her own mesh (shadow_mesh) whenever her draws were caught; these capsules are only for a frame
// without them. Both are counted the z-fail way now, so no caster is left out for the eyes being in its shadow.
namespace {
// The game camera of its shadow volumes' pass (its view and projection, D3D rows: world row vector times the matrix):
// which way round a triangle facing it comes out on its screen (flip: every outward-wound triangle turned over for
// D3D's clockwise fronts) and its far plane (units; 1e9 when the projection has none). False: no usable camera.
bool shadow_view(const float view[16], const float proj[16], bool& flip, float& zfar) {
    // The game's camera from its view matrix (D3D rows: world row vector times the matrix): its place and axes.
    float m[3][3], inv[3][3];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) m[i][j] = view[i * 4 + j];
    const float det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
                      m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    if (std::fabs(det) < 1e-12f) return false;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            const int a1 = (j + 1) % 3, a2 = (j + 2) % 3, b1 = (i + 1) % 3, b2 = (i + 2) % 3;
            inv[i][j] = (m[a1][b1] * m[a2][b2] - m[a1][b2] * m[a2][b1]) / det;
        }
    const float t[3] = {view[12], view[13], view[14]};
    Vec3 cam;
    {
        float c[3];
        for (int j = 0; j < 3; j++) c[j] = -(t[0] * inv[0][j] + t[1] * inv[1][j] + t[2] * inv[2][j]);
        cam = {c[0], c[1], c[2]};
    }
    const Vec3 right = normalized(Vec3{inv[0][0], inv[0][1], inv[0][2]}), up = normalized(Vec3{inv[1][0], inv[1][1], inv[1][2]});
    const Vec3 fwd = normalized(Vec3{inv[2][0], inv[2][1], inv[2][2]});
    auto screen = [&](Vec3 p, float& x, float& y) {
        float v[4], c[4];
        const float in[4] = {p.x, p.y, p.z, 1.0f};
        for (int j = 0; j < 4; j++) v[j] = in[0] * view[j] + in[1] * view[4 + j] + in[2] * view[8 + j] + in[3] * view[12 + j];
        for (int j = 0; j < 4; j++) c[j] = v[0] * proj[j] + v[1] * proj[4 + j] + v[2] * proj[8 + j] + v[3] * proj[12 + j];
        if (c[3] <= 1e-6f) return false;
        x = c[0] / c[3], y = -c[1] / c[3];  // D3D's screen: y down
        return true;
    };
    // Which way round a triangle facing the camera comes out on its screen: clockwise (D3D's front) keeps the outward
    // winding, else every triangle is turned over.
    flip = false;
    {
        const float k = 0.5f * kU;
        const Vec3 a = cam + fwd * k;
        Vec3 b = a + right * (0.2f * k), c = a + up * (0.2f * k);
        if (dot(cross(b - a, c - a), cam - a) < 0) std::swap(b, c);
        float ax, ay, bx, by, cx, cy;
        if (!screen(a, ax, ay) || !screen(b, bx, by) || !screen(c, cx, cy)) return false;
        const float area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
        if (std::fabs(area) < 1e-9f) return false;
        flip = area < 0;
    }
    // Its far plane (D3D's projection: z' = z A + B, w = z; far = -B / (A - 1)).
    zfar = 1e9f;
    if (std::fabs(proj[10] - 1.0f) > 1e-6f && proj[11] > 0.5f) {
        const float f = -proj[14] / (proj[10] - 1.0f);
        if (f > 0.0f) zfar = f;
    }
    return true;
}
}  // namespace

int her_shadow_tris(const float view[16], const float proj[16], float* out, int max_tris, int counts[5]) {
    counts[0] = counts[1] = counts[2] = counts[3] = counts[4] = 0;
    if (view_mode != ViewMode::kFirstPerson || sk.state != 1 || st.bones_frame < rt_frame - 1) return 0;
    Vec3 lp, ld;
    float level = 0;
    if (!combat_beam(lp, ld, level)) return 0;
    ld = normalized(ld);
    bool flip;
    float zfar;
    if (!shadow_view(view, proj, flip, zfar)) return 0;
    // How far the volumes run on from the lamp: z-fail counts their far ends, so those stay this side of the game
    // camera's far plane (D3D's projection: z' = z A + B, w = z; far = -B / (A - 1)), 6 m at most.
    const float kFar = std::clamp(zfar * 0.85f - 1.5f * kU, 1.0f * kU, 6.0f * kU);
    {
        static int told = 0;
        if (!told++)
            rt_log("VR: her shadow: the game camera's far plane %.0f units (%.1f m; projection %.4f %.4f %.4f), her "
                   "volumes run %.1f m",
                   zfar, zfar / kU, proj[10], proj[11], proj[14], kFar / kU);
    }
    const float kCone = 0.643f /* 50 degrees */, kReach = 3.0f * kU, kClear = 0.15f * kU;  // 0.1.3: 15 cm (0.1.2: 4)
    {
        // her own mesh: every face the beam lights within 30 degrees of its line (the game's beam is dark past about
        // 28, vr117), to 3 m, not within 15 cm of the lamp (0.1.3, owner 84 "a bit overbearing": 0.1.2 left out only
        // 3 cm, so the hand round a held lamp, the fingers at its lens and an arm right under the chest lamp threw the
        // biggest shapes over the beam; those are left out now)
        const int got = shadow_mesh(lp, ld, flip, 0.866f, kReach, 0.15f * kU, kFar, out, max_tris, counts);
        if (got >= 0) return got;
    }
    int n = 0;
    auto tri = [&](Vec3 a, Vec3 b, Vec3 c) {
        if (flip) std::swap(b, c);
        float* o = out + n * 9;
        o[0] = a.x, o[1] = a.y, o[2] = a.z, o[3] = b.x, o[4] = b.y, o[5] = b.z, o[6] = c.x, o[7] = c.y, o[8] = c.z;
        n++;
    };
    auto seg_dist = [](Vec3 p, Vec3 a, Vec3 b) {
        const Vec3 ab = b - a;
        const float tt = std::clamp(dot(p - a, ab) / std::max(dot(ab, ab), 1e-6f), 0.0f, 1.0f);
        return length(p - (a + ab * tt));
    };
    auto in_beam = [&](Vec3 p) {
        const Vec3 d = p - lp;
        const float l = length(d);
        return l < kReach && l > 1e-3f && dot(d, ld) > kCone * l;
    };
    // A caster's outline: a convex polygon (up to 12 corners, one plane) and its facing (Newell's sum about its middle).
    constexpr int kMaxCorners = 12;
    auto facing = [](const Vec3* q, int nq, Vec3& mid) {
        mid = {};
        for (int i = 0; i < nq; i++) mid = mid + q[i];
        mid = mid * (1.0f / (float)nq);
        Vec3 s{};
        for (int i = 0; i < nq; i++) s = s + cross(q[i] - mid, q[(i + 1) % nq] - mid);
        return s;
    };
    // A prism from the outline away from the lamp: its near face (the outline, facing the lamp), its far face, its sides
    // (closed, as the z-fail count needs; the eyes may be inside it).
    auto prism = [&](const Vec3* qin, int nq, int kind) {
        if (nq < 3 || nq > kMaxCorners || n + 4 * nq - 4 > max_tris) return;
        Vec3 q[kMaxCorners], f[kMaxCorners], mid;
        const bool turn = dot(facing(qin, nq, mid), lp - mid) < 0;
        for (int i = 0; i < nq; i++) q[i] = qin[turn ? nq - 1 - i : i];
        for (int i = 0; i < nq; i++) f[i] = q[i] + normalized(q[i] - lp) * kFar;
        for (int i = 1; i + 1 < nq; i++) {
            tri(q[0], q[i], q[i + 1]);
            tri(f[0], f[i + 1], f[i]);
        }
        for (int i = 0; i < nq; i++) {
            const int j = (i + 1) % nq;
            tri(q[i], f[i], q[j]);
            tri(q[j], f[i], f[j]);
        }
        counts[kind]++;
    };
    // A capsule (world, r in units): its outline across the light's way, rounded at both ends as a capsule's shadow is
    // (vr184: square-ended quads gave her legs boxy shadows on the floor).
    // The caster drawn nearest the lamp (its surface), told now and then: a caster close to the lamp throws the
    // biggest shadow (vr188: a U-shaped shade in the beam's middle with both hands out to the sides).
    const char* near_what = nullptr;
    float near_d = 1e9f;
    auto capsule = [&](Vec3 a, Vec3 b, float r, int kind, const char* what = "a finger") {
        const float dl = seg_dist(lp, a, b);
        if (dl < r + kClear || !(in_beam(a) || in_beam(b) || in_beam((a + b) * 0.5f))) {
            counts[3]++;
            return;
        }
        if (dl - r < near_d) near_d = dl - r, near_what = what;
        Vec3 d = (a + b) * 0.5f - lp;
        d = normalized(d);
        Vec3 u = b - a, w{};
        const float len = length(u);
        if (len > 1e-3f) {
            u = u * (1.0f / len);
            w = cross(u, d);
        }
        if (len <= 1e-3f || length(w) < 0.05f) {
            // a ball, or a rod pointing at the lamp: its shadow a disc round its nearer end
            const Vec3 nearer = length(a - lp) < length(b - lp) ? a : b;
            a = b = nearer;
            w = normalized(cross(d, std::fabs(d.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}));
            u = normalized(cross(d, w));
        } else
            w = normalized(w);
        // round a's end from +w through -u to -w, then b's from -w through +u to +w (45 degrees a corner)
        Vec3 q[10];
        for (int i = 0; i < 5; i++) {
            const float ta = kPi * (0.5f + 0.25f * (float)i), tb = kPi * (-0.5f + 0.25f * (float)i);
            q[i] = a + (u * std::cos(ta) + w * std::sin(ta)) * r;
            q[5 + i] = b + (u * std::cos(tb) + w * std::sin(tb)) * r;
        }
        prism(q, 10, kind);
    };
    const auto& D = st.drawn;
    // A lamp worn on her chest sits on her trunk's front: her trunk and collars cannot shade anything it lights (their
    // shadows fall behind her), and their rough capsules (13 cm round her spine) stood ahead of the lamp in the game's
    // weapon stances (vr188). A flashlight in a hand keeps them: held high, it throws her body's shadow ahead.
    const bool chest_lamp = !combat_light_held();
    // Her body (kind 0).
    for (int h = 0; h < 2; h++) {
        const Vec3 Cl = D[sk.collar[h]], S = D[sk.shoulder[h]], E = D[sk.elbow[h]], W = D[sk.hand[h]];
        if (chest_lamp)
            counts[3]++;
        else
            capsule(Cl, S, 0.045f * kU, 0, h ? "the right collar" : "the left collar");
        capsule(S, E, 0.045f * kU, 0, h ? "the right upper arm" : "the left upper arm");
        capsule(E, W, 0.035f * kU, 0, h ? "the right forearm" : "the left forearm");
        if (!sk.fingers) {
            capsule(W, W, 0.06f * kU, 0, h ? "the right hand" : "the left hand");
            continue;
        }
        const Vec3 K1 = D[sk.finger[h][kIndex][0]], K2 = D[sk.finger[h][kMiddle][0]], K4 = D[sk.finger[h][kPinky][0]];
        // the palm flat in its own plane (wrist 5.6 cm across to the knuckles), and its thickness along its middle
        if (seg_dist(lp, W, K2) < 0.06f * kU || !(in_beam(W) || in_beam(K1) || in_beam(K4)))
            counts[3]++;
        else {
            const Vec3 a = normalized(K1 - K4) * (0.028f * kU);
            const Vec3 q[4] = {W + a, K1, K4, W - a};
            prism(q, 4, 0);
        }
        capsule(W, K2, 0.014f * kU, 0, h ? "the right palm" : "the left palm");
        for (int f = 0; f < 5; f++) {
            const int* c = sk.finger[h][f];
            const float r0 = f == kThumb ? 0.011f : 0.0095f, r1 = f == kThumb ? 0.0095f : 0.0085f,
                        r2 = f == kThumb ? 0.0085f : 0.0075f;
            capsule(D[c[0]], D[c[1]], r0 * kU, 0);
            capsule(D[c[1]], D[c[2]], r1 * kU, 0);
            capsule(D[c[2]], D[c[2]] + (D[c[2]] - D[c[1]]) * 0.8f, r2 * kU, 0);
        }
    }
    for (int s = 0; s < 2; s++) {
        capsule(D[sk.hip[s]], D[sk.knee[s]], 0.075f * kU, 0, s ? "the right thigh" : "the left thigh");
        capsule(D[sk.knee[s]], D[sk.ankle[s]], 0.055f * kU, 0, s ? "the right shin" : "the left shin");
        // the foot: the ankle's own child bone (her toes), carried on a little past it
        for (int b = 0; b < kN; b++)
            if (sk.parent[b] == sk.ankle[s]) {
                capsule(D[sk.ankle[s]], D[sk.ankle[s]] + (D[b] - D[sk.ankle[s]]) * 1.3f, 0.045f * kU, 0,
                        s ? "the right foot" : "the left foot");
                break;
            }
    }
    if (chest_lamp)
        counts[3] += 2;
    else {
        capsule(D[kPelvis], D[kChest], 0.13f * kU, 0, "her trunk");
        capsule(D[kChest], D[kNeck], 0.06f * kU, 0, "her upper chest");
    }
    {
        // her head and hair, as the body cut takes them (sh3vr_ik.cpp body_cut): from over her neck to past its top
        const Vec3 nk = D[kNeck], hd = D[kHead], hu = hd - nk;
        const float ul = length(hu);
        const Vec3 dir = ul > 1.0f ? hu * (1.0f / ul) : Vec3{0.0f, -1.0f, 0.0f};
        capsule(nk + hu * 0.3f, hd + dir * (0.09f * kU), 0.09f * kU, 0, "her head");
    }
    // The weapon in her hand (kind 1): guns and melee weapons by their measured capsules (world, units).
    {
        Capsule wc[24];
        const int nw = weapon_capsules(wc, 24, false);
        for (int i = 0; i < nw; i++) capsule(wc[i].a, wc[i].b, std::max(wc[i].r, 0.008f * kU), 1, "the weapon");
    }
    // A magazine, shell or battery in a hand for a reload (kind 2).
    for (int h = 0; h < 2; h++) {
        const int kind = reload_held_part(h);
        Vec3 tip, axis;
        if (kind < 0 || !parts_held_tip(h, tip, axis)) continue;
        static const float kR[] = {0.015f, 0.017f, 0.011f, 0.015f};
        const float r = kind < 4 ? kR[kind] : 0.015f;
        capsule(world_point(tip - axis * parts_length(kind)), world_point(tip), r * kU, 2, "a reload part");
    }
    static int near_told = 0, near_at = -100000;
    if (near_what && near_d < 0.30f * kU && near_told < 30 && rt_frame - near_at >= 120) {
        near_told++;
        near_at = rt_frame;
        rt_log("VR: frame %d: her shadow's caster nearest the %s lamp: %s, %.2f m from it", rt_frame,
               chest_lamp ? "chest" : "held", near_what, near_d / kU);
    }
    return n;
}

// 0.1.7 (owner 123: "heathers normal shadow seems to be rendered weirdly"). In a lit place the game casts Heather's
// own shadow itself: its map list (0x687F00) has a record of type 0 for her (the object 0x0712D260, inside her work
// struct; its first row the lamp's place: the park's lamp 3.4 m off and 2.1 m up) and 0x490810 draws her kg1 shadow
// model's volumes from that lamp, z-pass, in her ANIMATION's pose: in first person it never matched the body drawn
// (her legs walking where the IK's stood, arms down while the hands held a gun), the eyes sat inside her own head's
// volume (a z-pass count turns over there) and, with the body hidden, a shadow of legs walked about under the view
// (vr294). d3d8.c now leaves those volumes out (sh3vr_her_game_volume) and counts these in their place, into the
// game's own count before its darkening, at its full strength: her body and the weapon in her hand as drawn this frame
// (her mesh, shadow_mesh), every face of hers that faces the lamp, closed and counted the z-fail way so the eyes
// inside her volume leave it right. -1: her mesh not caught (the game's own volumes are kept then).
// 0.1.9 (owner 166): also in a scene with the eyes in her head (ik_scene_eyes), her mesh then as the scene draws her.
bool her_room_shadow_ready() {
    if (view_mode != ViewMode::kFirstPerson || shadow_parts_frame < rt_frame - 1) return false;
    return (sk.state == 1 && st.bones_frame >= rt_frame - 1) || ik_scene_eyes();
}

int her_room_shadow_tris(const float view[16], const float proj[16], Vec3 lamp, float* out, int max_tris,
                         int counts[5]) {
    counts[0] = counts[1] = counts[2] = counts[3] = counts[4] = 0;
    if (!her_room_shadow_ready()) return -1;
    bool flip;
    float zfar;
    if (!shadow_view(view, proj, flip, zfar)) return -1;
    // A room lamp throws her shadow far (her head's from a lamp 2 m up and 3.4 m off reaches 11 m across the floor):
    // the volumes run up to 16 m, their far ends still this side of the game camera's far plane.
    const float len = std::clamp(zfar * 0.85f - 2.0f * kU, 1.0f * kU, 16.0f * kU);
    // every face facing the lamp, all round it (cone -2: no beam), to 40 m, all but a face at the lamp itself
    return shadow_mesh(lamp, Vec3{0.0f, 1.0f, 0.0f}, flip, -2.0f, 40.0f * kU, 0.02f * kU, len, out, max_tris, counts);
}

// Her own draws lit by her flashlight in first person (session 8; run vr116: her hand reaching into the beam stayed
// dark, grey 23 against the lit wall's 91, and moving the beam's shadow caster changed nothing, vr117/vr118). The game
// never lights her by her own lamp: her skinned shaders (F0000030 in the flashlight run's numbering) light her by four
// directional lights (c8-c11 their directions, c12-c14 their red, green and blue, a light a column) and an ambient
// (c6), times c7, and the game fills three (c11 and the fourth column stay 0, vr119's constants); the point lights
// (c16-c22) are not in her shader and the beam's cone (c80-c82) is only in the world's. So a draw of hers (her bones
// matched as body_cut does) or of the weapon in her hand takes the beam as the fourth light: from the lamp towards the
// draw's middle (its bones' mean), as bright as the beam is there (whole within 15 degrees of its line, none past 30,
// as the game's own beam on the wall fades from about 20 to 28 degrees, vr117; vr120 at 22-38 lit her far arm beside the
// dark floor;
// whole to 1.5 m, none past 3 m), times the light's level (0 off; it ramps while turning on and off).
// Session 9 (vr136, vr139: her forearm's draw lit whole and her hand's beside it, its middle out of the cone, flat grey
// at the wristband): the same light per point of the draw, in `beam` for the vertex stage (d3d8_shader.c), from the lamp
// to each point and as bright as the beam is at that point, so a hand reaching into the beam lights where it is in it,
// and its side facing away stays dark. Filled for every draw of hers while the light is on, its middle in the cone or
// not; the per-draw light in c11-c14 stays for a vertex stage without it.
constexpr float kHerLight = 1.3f;  // the beam's light on her at full (a little warm); her shader halves it about (c7)
int body_light(float vsc[96][4], int pal_count, Sh3VrBeam* beam) {
    if (!active || ghost_on || view_mode != ViewMode::kFirstPerson || !game.player_valid || pal_count <= 0) return 0;
    Vec3 lp, ld;
    float level = 0;
    if (!combat_beam(lp, ld, level)) return 0;
    for (int i = 0; i < 4; i++)
        if (vsc[11][i] != 0) return 0;  // the fourth light in use (never seen): left as the game has it
    if (vsc[12][3] != 0 || vsc[13][3] != 0 || vsc[14][3] != 0) return 0;
    const bool weapon = last_draw_was_weapon();
    const bool known = st.bones_frame == rt_frame;
    Vec3 sum{};
    int n = 0, matched = 0, unmatched = 0;
    for (int b = 0; b < std::min(pal_count, 16); b++) {
        bool ok = true;
        for (int r = 0; r < 3 && ok; r++) {
            const float* row = vsc[48 + b * 3 + r];
            const float l = row[0] * row[0] + row[1] * row[1] + row[2] * row[2];
            ok = std::isfinite(l) && std::fabs(l - 1.0f) <= 0.08f && std::isfinite(row[3]);
        }
        if (!ok) continue;
        const Vec3 o{vsc[48 + b * 3][3], vsc[48 + b * 3 + 1][3], vsc[48 + b * 3 + 2][3]};
        sum = sum + o, n++;
        if (weapon || !known) continue;
        bool found = false;
        for (int k = 0; k < kN && !found; k++)
            found = std::fabs(st.drawn[k].x - o.x) < 0.5f && std::fabs(st.drawn[k].y - o.y) < 0.5f &&
                    std::fabs(st.drawn[k].z - o.z) < 0.5f;
        for (int k = 0; k < st.blends && !found; k++)
            found = std::fabs(st.blend_o[k].x - o.x) < 0.5f && std::fabs(st.blend_o[k].y - o.y) < 0.5f &&
                    std::fabs(st.blend_o[k].z - o.z) < 0.5f;
        if (found) matched++;
        else unmatched++;
    }
    if (n == 0) return 0;
    const Vec3 mid = sum * (1.0f / n);
    if (!weapon) {
        if (known && (matched == 0 || unmatched > matched)) return 0;  // another character's, a monster's
        const float dx = mid.x - game.pos[0], dz = mid.z - game.pos[2];
        if (!known && dx * dx + dz * dz > (0.9f * kU) * (0.9f * kU)) return 0;
    }
    Vec3 v = mid - lp;
    const float d = length(v);
    if (!(d > 1.0f)) return 0;
    v = v * (1.0f / d);
    auto smooth = [](float a, float b, float x) {
        const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };
    // 0.1.7 (owner message 134, a player on 0.1.6: "after passing the first gate I can't see my hands anymore"): in a
    // dark place her hands held at rest or low were outside the beam's 30 degrees and stayed black (vr305, the circular
    // hall past the entrance: the hands at rest barely seen, lit only when raised into the beam). A flashlight worn on
    // the chest spills light round its beam onto what is right by it. As the PC VR mod lights its hand (a cone from
    // cos 0.35 to 0.85 round the view, d3d9_hook.cpp DrawLeftHandEye8), her own draws within about a metre of the lamp
    // take kHerSpill of the beam from 32 to 70 degrees off its line (d3d8_shader.c does the same per point).
    constexpr float kHerSpill = 0.6f;
    const float c = dot(v, ld);
    const float spill = kHerSpill * smooth(0.35f, 0.85f, c) * (1.0f - smooth(0.75f * kU, 1.5f * kU, d));
    const float cone = std::max(smooth(std::cos(30.0f * kPi / 180.0f), std::cos(15.0f * kPi / 180.0f), c), spill);
    const float k = kHerLight * level * cone * (1.0f - smooth(1.5f * kU, 3.0f * kU, d));
    if (beam && level > 0.0f && d < 3.5f * kU && clip_to_world(beam->clip_to_world)) {
        beam->pos[0] = lp.x, beam->pos[1] = lp.y, beam->pos[2] = lp.z, beam->pos[3] = 1.0f;
        beam->dir[0] = ld.x, beam->dir[1] = ld.y, beam->dir[2] = ld.z, beam->dir[3] = kHerLight * level;
        beam->cone[0] = 1.5f * kU, beam->cone[1] = 3.0f * kU;
        beam->cone[2] = std::cos(30.0f * kPi / 180.0f), beam->cone[3] = std::cos(15.0f * kPi / 180.0f);
        static bool told_beam = false;
        if (!told_beam) {
            told_beam = true;
            rt_log("VR: frame %d: her flashlight lights her draws per point (the lamp at %.0f %.0f %.0f, along %.2f "
                   "%.2f %.2f, %.2f at full)", rt_frame, lp.x, lp.y, lp.z, ld.x, ld.y, ld.z, beam->dir[3]);
        }
    }
    if (k < 0.01f) return 0;
    vsc[11][0] = v.x, vsc[11][1] = v.y, vsc[11][2] = v.z, vsc[11][3] = 0;  // the light's way (the shader: -N . it)
    vsc[12][3] = k, vsc[13][3] = k * 0.95f, vsc[14][3] = k * 0.85f;
    static int told = 0;  // the first few times, with the numbers, for the log
    if (told < 3 && cone > 0.5f) {
        told++;
        const float off = std::acos(std::clamp(dot(v, ld), -1.0f, 1.0f)) * 180.0f / kPi;
        rt_log("VR: frame %d: her flashlight lights a draw of %s %.2f m from the lamp, %.0f degrees off the beam: %.2f",
               rt_frame, weapon ? "the weapon in her hand" : "hers", d / kU, off, k);
    }
    return 1;
}

// Each draw of her in first person: what of it is cut or faded (d3d8_shader.c; docs/GAME_FACTS.md, Bones: a skinned draw's
// palette rows carry each bone's or blend's origin in w).
int body_cut(const float vsc[96][4], uint32_t stride, int main_cam, int ffp, int pal_count, Sh3VrCut* out) {
    std::memset(out, 0, sizeof *out);
    if (!active) return 0;
    if (ghost_on) {
        // The ghost hand: faint and through the walls, for the eyes only (her shadow and the rest draw nothing).
        if (!main_cam || ffp) out->hide = 1;
        else out->fade[3] = 0.32f;
        return 1;
    }
    if (!main_cam || ffp || view_mode != ViewMode::kFirstPerson || !game.player_valid || pal_count < 0) return 0;
    // Jak's 0.1.9 near-eye fade for everything else (its LIST-0.1.9 item 22): another character, a monster or the
    // weapon in her hand that comes into the eyes fades out as her own body does, never cut open by the near plane to
    // show its inside. The weapon only from 9 cm in (a gun raised to the eye to aim stays whole).
    auto near_only = [&](float gone, float whole) {
        if (!opt.body_fade || !map_ready() || !clip_to_world(out->clip_to_world)) return 0;
        const Vec3 e = world_point(fi.head.position);
        out->eye[0] = e.x, out->eye[1] = e.y, out->eye[2] = e.z, out->eye[3] = 1.0f;
        out->fade[1] = gone * kU, out->fade[2] = whole * kU;
        return 1;
    };
    if (last_draw_was_weapon() || item_on) return near_only(0.05f, 0.09f);
    const int slots = pal_count > 0 ? std::min(pal_count, 16) : 16;
    auto affine = [&](int b) {
        for (int r = 0; r < 3; r++) {
            const float* row = vsc[48 + b * 3 + r];
            const float l = row[0] * row[0] + row[1] * row[1] + row[2] * row[2];
            if (!std::isfinite(l) || std::fabs(l - 1.0f) > 0.08f || !std::isfinite(row[3])) return false;
        }
        return true;
    };
    const Vec3 eye = map_ready() ? world_point(fi.head.position) : Vec3{};
    if (scene_drawn_frame == rt_frame && (game.cutscene || game.demo) && sk.state == 1 && map_ready()) {
        // 0.1.5: a scene drawing her away from her place (Dynamic cutscenes put the eyes in her head as it poses her):
        // her draws told by the scene's own bones; her head and hair cut as in play, the rest of her faded at the eyes.
        int matched = 0, unmatched = 0;
        bool head = false, all_at_head = true, all_near_her = true;
        for (int b = 0; b < slots; b++) {
            if (!affine(b)) continue;
            const Vec3 o{vsc[48 + b * 3][3], vsc[48 + b * 3 + 1][3], vsc[48 + b * 3 + 2][3]};
            if (length(o - scene_drawn[kHead]) > 0.30f * kU) all_at_head = false;
            if (length(o - scene_drawn[kPelvis]) > 1.2f * kU) all_near_her = false;
            int c = -1;
            for (int k = 0; k < kN && c < 0; k++)
                if (std::fabs(scene_drawn[k].x - o.x) < 0.5f && std::fabs(scene_drawn[k].y - o.y) < 0.5f &&
                    std::fabs(scene_drawn[k].z - o.z) < 0.5f)
                    c = sk.cls[k];
            if (c < 0) {
                // a blend of two of her bones lies between them: at her head when it is within her head's reach
                if (length(o - scene_drawn[kHead]) < 0.25f * kU) head = true;
                unmatched++;
                continue;
            }
            matched++;
            if (c == kHeadC) head = true;
        }
        // Her hair (or her face) drawn on its own, every bone a blend at her head (vr266, frame 5200: a dark dithered
        // shape across the eyes, her hair from inside, only near-faded): never seen from her own eyes, as in play.
        if (matched + unmatched > 0 && all_at_head) {
            out->near_cut = 0.07f * kU;
            out->fade[0] = 1.0f;
            static int told_hair = -1000;
            if (rt_frame - told_hair >= 600) {
                told_hair = rt_frame;
                rt_log("VR body: frame %d: a scene draws her away from her place: a draw all at her head (%d bones, her "
                       "hair or face) hidden from her eyes", rt_frame, matched + unmatched);
            }
            return 1;
        }
        if (matched > 0 && (matched >= unmatched || all_near_her)) {
            if (!clip_to_world(out->clip_to_world)) {
                out->near_cut = 0.12f * kU;
                return 1;
            }
            out->eye[0] = eye.x, out->eye[1] = eye.y, out->eye[2] = eye.z, out->eye[3] = 1.0f;
            out->near_cut = (opt.body_fade ? 0.03f : 0.07f) * kU;
            if (head && !ik_off(2048)) {
                const Vec3 nk = scene_drawn[kNeck], hd = scene_drawn[kHead];
                const Vec3 up = hd - nk;
                const float ul = length(up);
                const Vec3 dir = ul > 1.0f ? up * (1.0f / ul) : Vec3{0.0f, -1.0f, 0.0f};
                const Vec3 a = nk + up * 0.3f, top = hd + dir * (0.09f * kU);
                out->sphere[0] = a.x, out->sphere[1] = a.y, out->sphere[2] = a.z, out->sphere[3] = 0.14f * kU;
                out->cap_b[0] = top.x, out->cap_b[1] = top.y, out->cap_b[2] = top.z, out->cap_b[3] = 1.0f;
            }
            if (opt.body == 1) out->fade[0] = 1.0f;  // "Hidden (hands only)": hidden in her scenes' first person too
            if (opt.body_fade) out->fade[1] = 0.05f * kU, out->fade[2] = 0.20f * kU;
            static int told_at = -1000;
            if (rt_frame - told_at >= 600) {
                told_at = rt_frame;
                rt_log("VR body: frame %d: a scene draws her away from her place: her draw told by the scene's bones (%d "
                       "matched, %d not), %s", rt_frame, matched, unmatched,
                       head ? "her head and hair cut from her eyes" : "no head in it");
            }
            return 1;
        }
    }
    if (st.bones_frame != rt_frame) {
        // Her bones are not known this frame: what of her is nearer than 25 cm is cut (all of her when hidden).
        int near = 0, far = 0;
        for (int b = 0; b < slots; b++) {
            if (!affine(b)) continue;
            const float x = vsc[48 + b * 3][3], y = vsc[48 + b * 3 + 1][3], z = vsc[48 + b * 3 + 2][3];
            const float dx = x - game.pos[0], dz = z - game.pos[2], upw = game.pos[1] - y;
            if (dx * dx + dz * dz < (0.9f * kU) * (0.9f * kU) && upw > -0.2f * kU && upw < 2.0f * kU) near++;
            else far++;
        }
        if (near < 2 || far > 0) return near_only(0.07f, 0.16f);
        out->near_cut = (opt.body == 1 ? 3.0f : 0.25f) * kU;
        (void)stride;
        return 1;
    }
    // Match the palette to her bones and blends as drawn this frame.
    unsigned classes = 0;
    int matched = 0, unmatched = 0;
    bool only_hand_bones = true, all_near = true, all_at_head = true;
    for (int b = 0; b < slots; b++) {
        if (!affine(b)) continue;
        const Vec3 o{vsc[48 + b * 3][3], vsc[48 + b * 3 + 1][3], vsc[48 + b * 3 + 2][3]};
        if (length(o - heather_head) > 0.30f * kU) all_at_head = false;
        {
            const float dx = o.x - game.pos[0], dz = o.z - game.pos[2], upw = game.pos[1] - o.y;
            if (!(dx * dx + dz * dz < (1.6f * kU) * (1.6f * kU) && upw > -0.3f * kU && upw < 2.2f * kU)) all_near = false;
        }
        int c = -1;
        for (int k = 0; k < kN && c < 0; k++)
            if (std::fabs(st.drawn[k].x - o.x) < 0.5f && std::fabs(st.drawn[k].y - o.y) < 0.5f &&
                std::fabs(st.drawn[k].z - o.z) < 0.5f)
                c = sk.cls[k];
        for (int k = 0; k < st.blends && c < 0; k++)
            if (std::fabs(st.blend_o[k].x - o.x) < 0.5f && std::fabs(st.blend_o[k].y - o.y) < 0.5f &&
                std::fabs(st.blend_o[k].z - o.z) < 0.5f)
                c = st.blend_cls[k];
        if (c < 0) {
            unmatched++;
            continue;
        }
        matched++;
        classes |= 1u << c;
        if (c != kHandC) only_hand_bones = false;
    }
    // Not hers (another character, the world): nothing of it matched, or most of it did not and it is not all at her.
    if (matched == 0 || (unmatched > matched && !all_near)) {
        // Something drawn with bones all at her head that are not hers as posed (her hair drawn on its own, run vr51:
        // a lock of it hung in the air ahead of the eyes): never seen from her own eyes (her shadow keeps it).
        if (all_at_head && matched + unmatched > 0) {
            out->near_cut = 0.07f * kU;
            out->fade[0] = 1.0f;
            return 1;
        }
        return near_only(0.07f, 0.16f);
    }
    {
        static int dump_at = -2, logged = 0;  // SH3_VSC_DUMP=N: each of her draws' parts in frame N
        if (dump_at == -2) dump_at = getenv("SH3_VSC_DUMP") ? atoi(getenv("SH3_VSC_DUMP")) : -1;
        if (rt_frame == dump_at && logged++ < 64)
            rt_log("VR body: her draw (palette %d): %d bones matched, %d not, parts %02x (trunk 1 head 2 legs 4/8 arm 16 "
                   "hand 32 fingers 64)", slots, matched, unmatched, classes);
    }
    // Her hands: never cut or faded.
    if (classes & (1u << kFingerC) || only_hand_bones) return 0;
    if (!clip_to_world(out->clip_to_world)) {
        out->near_cut = 0.12f * kU;
        return 1;
    }
    out->eye[0] = eye.x, out->eye[1] = eye.y, out->eye[2] = eye.z, out->eye[3] = 1.0f;
    const bool has_trunk = classes & (1u << kTrunkC);
    const bool has_arm = classes & (1u << kArmC);
    const bool has_leg = classes & ((1u << kLegLeftC) | (1u << kLegRightC));
    // What of her is at the eyes: dithered out by its distance from them (Jak's smooth near fade), gone inside 5 cm and
    // whole from 20, with a hard cut only at 3 cm (the eyes' own place). Run vr90 (session 7): the old hard cut at 7 cm
    // of depth sliced her shoulder's top, which looking down 65 degrees is level with the eyes and seen edge on, into a
    // sliver standing out of her top to the left (gone with the cut off: the shoulder whole at the eyes). Her arms
    // alone keep the old 7-16 cm. With "Fade body near your eyes" off: the old hard cut at 7 cm, no fade.
    const bool arm_only = has_arm && !has_trunk && !(classes & (1u << kHeadC));
    out->near_cut = (opt.body_fade ? 0.03f : 0.07f) * kU;  // nothing of her inside the eyes, faded or not
    float fade = 0, near_from = arm_only ? 0.07f : 0.05f, near_to = arm_only ? 0.16f : 0.20f;
    if (classes & (1u << kHeadC)) {
        // Her head and hair: a capsule from just over her neck to past the top of her head, 14 cm round (her hair
        // hangs to her jaw and past the old 17 cm sphere about her head; the owner, session 6: "pretty sure i see some
        // hair"), cut inside 11 cm and dithered out to 14; her shoulders (18 cm from it) and her shadow stay whole.
        const Vec3 nk = st.drawn[kNeck], hd = st.drawn[kHead];
        const Vec3 up = hd - nk;
        const float ul = length(up);
        const Vec3 dir = ul > 1.0f ? up * (1.0f / ul) : Vec3{0.0f, -1.0f, 0.0f};
        const Vec3 a = nk + up * 0.3f, top = hd + dir * (0.09f * kU);
        out->sphere[0] = a.x, out->sphere[1] = a.y, out->sphere[2] = a.z;
        out->sphere[3] = 0.14f * kU;
        out->cap_b[0] = top.x, out->cap_b[1] = top.y, out->cap_b[2] = top.z, out->cap_b[3] = 1.0f;
        fade = has_trunk ? st.trunk.faded() : 0.0f;
        // A draw of her head alone (her face, her hair): never seen from her own eyes, whole (her hair hangs past the
        // sphere, run vr21 looking down 70 degrees).
        if (classes == (1u << kHeadC)) fade = 1.0f;
    } else if (has_leg && !has_arm) {
        fade = has_trunk ? st.trunk.faded() : 0.0f;
        if (classes & (1u << kLegLeftC)) fade = std::max(fade, st.leg[kLeft].faded());
        if (classes & (1u << kLegRightC)) fade = std::max(fade, st.leg[kRight].faded());
    } else if (has_arm) {
        fade = has_trunk ? st.trunk.faded() : 0.0f;
        if (opt.hide_arms_near) near_from = 0.12f, near_to = 0.30f;
    } else fade = st.trunk.faded();
    // Per point (Jak's skin-weighted fade, the owner: "fades away smoothly"): while any part fades, every draw of her
    // takes each point's fade from her bone lines nearest it, so her hips' draw (trunk and both legs) loses only the
    // raised leg, her shoulders' draw (trunk and arm) keeps the arm while her trunk goes, each up to its joint, blended
    // over about 3 cm. Her arms and hands never fade this way (Jak's: nor his arms unless that option is on).
    // Each leg keeps its own fade (looking down past her faded trunk shows her legs and shoes, as Jak's does); the
    // legs go with the trunk only while she is knocked down or grabbed (PC rig run vr38, build 37: the legs took the
    // trunk's fade, so looking down lost her shoes and left her skirt's dithered edge floating).
    const float tf = st.trunk.faded(), of = st.over.faded();
    const float lf[2] = {std::max(of, st.leg[kLeft].faded()), std::max(of, st.leg[kRight].faded())};
    if (opt.body != 1 && classes != (1u << kHeadC) && (tf > 0.002f || lf[0] > 0.002f || lf[1] > 0.002f)) {
        // Each line's fade at its start and its end: a limb next to a faded trunk fades out from the joint (her skirt at
        // her hips, her vest's armholes at her shoulders), so no edge of her top, vest or skirt is left standing (run
        // vr50: one fade a line left such shards).
        auto line = [&](int a, int b, float fa, float fb) {
            if (a < 0 || b < 0 || out->n_seg >= 12) return;
            float* A = out->seg_a[out->n_seg];
            float* B = out->seg_b[out->n_seg];
            A[0] = st.drawn[a].x, A[1] = st.drawn[a].y, A[2] = st.drawn[a].z, A[3] = fa;
            B[0] = st.drawn[b].x, B[1] = st.drawn[b].y, B[2] = st.drawn[b].z, B[3] = fb;
            out->n_seg++;
        };
        line(kPelvis, kChest, tf, tf);
        line(kChest, kNeck, tf, tf);
        for (int h = 0; h < 2; h++) {
            line(sk.collar[h], sk.shoulder[h], tf, tf);
            line(sk.shoulder[h], sk.elbow[h], tf, 0.0f);
            line(sk.elbow[h], sk.hand[h], 0.0f, 0.0f);
            line(sk.hip[h], sk.knee[h], std::max(tf, lf[h]), lf[h]);
            line(sk.knee[h], sk.ankle[h], lf[h], lf[h]);
        }
        fade = 0.0f;
        static int told = 0, told_frame = -1;
        if (told < 3 && rt_frame != told_frame) {
            told++;
            told_frame = rt_frame;
            rt_log("VR body: frame %d: her parts fade per point along %d bone lines (trunk %.2f, legs %.2f %.2f; draw "
                   "parts %02x)", rt_frame, out->n_seg, tf, lf[0], lf[1], classes);
        }
    }
    if (opt.body == 1) fade = 1.0f;  // "Hidden (hands only)"
    if (ik_off(2048)) out->sphere[3] = 0.0f, out->cap_b[3] = 0.0f;  // testing (SH3_IK_OFF): 2048 no head cut
    if (ik_off(4096)) out->near_cut = 0.0f;                          // ... 4096 no near cut
    out->fade[0] = fade;
    if (opt.body_fade) out->fade[1] = near_from * kU, out->fade[2] = near_to * kU;
    {
        static int dump_at2 = -2, logged2 = 0;  // SH3_VSC_DUMP=N: what each of her draws is given in frame N
        if (dump_at2 == -2) dump_at2 = getenv("SH3_VSC_DUMP") ? atoi(getenv("SH3_VSC_DUMP")) : -1;
        if (rt_frame == dump_at2 && logged2++ < 64)
            rt_log("VR body: her draw (parts %02x): fade %.2f, near %.0f-%.0f, cut %.0f, sphere %.0f at %.0f %.0f %.0f, lines %d", classes,
                   out->fade[0], out->fade[1], out->fade[2], out->near_cut, out->sphere[3], out->sphere[0], out->sphere[1],
                   out->sphere[2], out->n_seg);
    }
    return 1;
}

void ik_crash_info(FILE* f) {
    std::fprintf(f, "VR body: model %s, fingers %s (rest pose: %s), lean %.1f deg, crouch %.1f cm, hung %.1f cm, bend %.1f deg, "
                    "walk %.2f, turned over %d, fades trunk %.2f legs %.2f %.2f, ghost hands %d, last posed frame %d\n",
                 sk.state == 1 ? "ready" : sk.state == 0 ? "not usable" : "not seen", sk.fingers ? "read" : "not read",
                 sk.rest_kind, quat_angle(st.lean) * 180.0f / kPi, st.drop / kU * 100.0f, length(st.hang) / kU * 100.0f,
                 quat_angle(st.bend) * 180.0f / kPi, st.walk, st.turned_over,
                 st.trunk.faded(), st.leg[0].faded(), st.leg[1].faded(), st.ghost_bits, st.bones_frame);
}

}  // namespace sh3q

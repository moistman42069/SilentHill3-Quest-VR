"""0.1.12 (owners 216-217): VRArmIK's arm checked to the number.

An independent transliteration of VRArmIK.cs (MIT, github.com/dabeschte/VRArmIK, refs/VRArmIK) in Python with Unity's
own semantics: three transforms in a hierarchy (upper arm, forearm as its child, hand as the forearm's child), each with
its own random start rotation (as a rig's bones have), set the way VRArmIK.cs sets them (setUpperArmRotation,
setLowerArmLocalRotation, arm.upperArm.rotation = ...), every step in its LateUpdate order, lengths in metres. The C++
port (src/vr/sh3vr_ik.cpp, vrarmik_elbow) works on the two rotations with the start rotations cancelled and in game
units; this file does neither, so a slip in that shortening or in the units shows here.

Use:
  python -I tools/vrarmik_check.py [log ...]   the game's "VR vk:" lines (SH3_VK_LOG=N) compared, every one
  python -I tools/vrarmik_check.py --poses     the poses alone: sanity, mirror (left vs right) and sweep (no jumps)

Pass: every logged elbow within 1 mm of this file's, every angle within 0.05 degrees.
"""
import math
import random
import re
import sys

KU = 490.0  # game units per metre (kUnitsPerMetre)

# ---- Unity's Vector3, Quaternion and Mathf (UnityCsReference semantics) ---------------------------------------------


def add(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def mul(a, k):
    return (a[0] * k, a[1] * k, a[2] * k)


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def cross(a, b):  # Vector3.Cross
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def mag(a):
    return math.sqrt(dot(a, a))


def normalized(a):  # Vector3.normalized (zero below 1e-5)
    m = mag(a)
    return mul(a, 1.0 / m) if m > 1e-5 else (0.0, 0.0, 0.0)


def v_angle(a, b):  # Vector3.Angle
    d = math.sqrt(dot(a, a) * dot(b, b))
    if d < 1e-15:
        return 0.0
    return math.degrees(math.acos(max(-1.0, min(1.0, dot(a, b) / d))))


def qmul(l, r):  # Quaternion * Quaternion (x, y, z, w)
    return (l[3] * r[0] + l[0] * r[3] + l[1] * r[2] - l[2] * r[1],
            l[3] * r[1] + l[1] * r[3] + l[2] * r[0] - l[0] * r[2],
            l[3] * r[2] + l[2] * r[3] + l[0] * r[1] - l[1] * r[0],
            l[3] * r[3] - l[0] * r[0] - l[1] * r[1] - l[2] * r[2])


def qinv(q):  # Quaternion.Inverse (unit)
    return (-q[0], -q[1], -q[2], q[3])


def qrot(q, v):  # Quaternion * Vector3
    x, y, z = q[0] * 2.0, q[1] * 2.0, q[2] * 2.0
    xx, yy, zz = q[0] * x, q[1] * y, q[2] * z
    xy, xz, yz = q[0] * y, q[0] * z, q[1] * z
    wx, wy, wz = q[3] * x, q[3] * y, q[3] * z
    return ((1.0 - (yy + zz)) * v[0] + (xy - wz) * v[1] + (xz + wy) * v[2],
            (xy + wz) * v[0] + (1.0 - (xx + zz)) * v[1] + (yz - wx) * v[2],
            (xz - wy) * v[0] + (yz + wx) * v[1] + (1.0 - (xx + yy)) * v[2])


def angle_axis(deg, axis):  # Quaternion.AngleAxis
    n = normalized(axis)
    if mag(n) < 0.5:
        return (0.0, 0.0, 0.0, 1.0)
    h = math.radians(deg) * 0.5
    s = math.sin(h)
    return (n[0] * s, n[1] * s, n[2] * s, math.cos(h))


def from_to(a, b):  # Quaternion.FromToRotation (the shortest arc)
    a, b = normalized(a), normalized(b)
    d = dot(a, b)
    if d < -0.999999:  # Moller-Hughes, as Unity: half a turn across the axis `a` lies least along (z on a tie)
        mx, my, mz = abs(a[0]), abs(a[1]), abs(a[2])
        w = ((1.0, 0.0, 0.0) if mx < mz else (0.0, 0.0, 1.0)) if mx < my else ((0.0, 1.0, 0.0) if my < mz else (0.0, 0.0, 1.0))
        return angle_axis(180.0, cross(a, w))
    c = cross(a, b)
    q = (c[0], c[1], c[2], 1.0 + d)
    m = math.sqrt(sum(k * k for k in q))
    return tuple(k / m for k in q)


def euler(x, y, z):  # Quaternion.Euler: z, then x, then y
    return qmul(angle_axis(y, (0, 1, 0)), qmul(angle_axis(x, (1, 0, 0)), angle_axis(z, (0, 0, 1))))


def clamp(v, lo, hi):
    return lo if v < lo else hi if v > hi else v


def clamp01(v):
    return clamp(v, 0.0, 1.0)


def sign(v):  # Mathf.Sign
    return 1.0 if v >= 0.0 else -1.0


def repeat(t, length):  # Mathf.Repeat
    return clamp(t - math.floor(t / length) * length, 0.0, length)


def delta_angle(a, b):  # Mathf.DeltaAngle
    d = repeat(b - a, 360.0)
    if d > 180.0:
        d -= 360.0
    return d


def lerp_angle(a, b, t):  # Mathf.LerpAngle
    d = repeat(b - a, 360.0)
    if d > 180.0:
        d -= 360.0
    return a + d * clamp01(t)


def to_signed_euler(a):  # VRArmIK Extensions.toSignedEulerAngle
    r = (a % 360.0 + 360.0) % 360.0
    return r - 360.0 if r > 180.0 else r


def axis_angle(v, forward, axis):  # VectorHelpers.axisAngle
    right = cross(axis, forward)
    forward = cross(right, axis)
    return math.degrees(math.atan2(dot(v, right), dot(v, forward)))


def get_angle_between(a, b, forward, axis):  # VectorHelpers.getAngleBetween
    return delta_angle(axis_angle(a, forward, axis), axis_angle(b, forward, axis))


UP, RIGHT, FWD, LEFT = (0.0, 1.0, 0.0), (1.0, 0.0, 0.0), (0.0, 0.0, 1.0), (-1.0, 0.0, 0.0)


def rand_quat(rng):
    q = tuple(rng.gauss(0.0, 1.0) for _ in range(4))
    m = math.sqrt(sum(k * k for k in q))
    return tuple(k / m for k in q)


# ---- VRArmIK.cs, transliterated ---------------------------------------------------------------------------------------


class VRArmIK:
    """One arm. The shoulder (ShoulderTransforms) at the origin with no turn: everything is in her chest's axes, x right,
    y up, z forward. The shoulder anchor at the upper arm, turned by `qa` (ShoulderPoser.rotateShoulderUp)."""

    def __init__(self, upper, lower, left, rng):
        self.left = left
        self.upper_len, self.lower_len = upper, lower
        self.arm_len = upper + lower  # ArmTransforms.armLength
        d = LEFT if left else RIGHT
        # Awake: the T pose, each bone with a rotation of its own (a rig's)
        self.ua0, self.la0, self.ha0 = rand_quat(rng), rand_quat(rng), rand_quat(rng)
        self.ua = self.ua0  # arm.upperArm.rotation (world)
        self.la_local = qmul(qinv(self.ua0), self.la0)  # arm.lowerArm.localRotation
        self.lower_local_pos = qrot(qinv(self.ua0), mul(d, upper))  # arm.lowerArm.localPosition
        self.hand_local_pos = qrot(qinv(self.la0), mul(d, lower))  # arm.hand.localPosition
        self.idelta = 0.0  # interpolatedDeltaElbow
        self.idelta_fwd = 0.0  # interpolatedDeltaElbowForward
        # OnEnable
        self.set_upper(( 0.0, 0.0, 0.0, 1.0))
        self.set_lower_world(self.la0)

    # the hierarchy
    def la(self):
        return qmul(self.ua, self.la_local)

    def lower_pos(self):
        return qrot(self.ua, self.lower_local_pos)

    def hand_pos(self):
        return add(self.lower_pos(), qrot(self.la(), self.hand_local_pos))

    def upper_rot(self):  # upperArmRotation
        return qmul(self.ua, qinv(self.ua0))

    def lower_rot(self):  # lowerArmRotation
        return qmul(self.la(), qinv(self.la0))

    def set_upper(self, q):  # setUpperArmRotation
        self.ua = qmul(q, self.ua0)

    def set_lower_world(self, rot):  # lowerArm.rotation = rot (a child: its local follows)
        self.la_local = qmul(qinv(self.ua), rot)

    def set_lower_local(self, q):  # setLowerArmLocalRotation
        self.set_lower_world(qmul(self.upper_rot(), qmul(q, self.la0)))

    def arm_dir(self):
        return LEFT if self.left else RIGHT

    def anchor_local(self, p):  # shoulderAnker.InverseTransformPoint(p)
        return qrot(qinv(self.qa), p)

    def update(self, tpos, trot, qa, dt, reset=False):
        self.tpos, self.trot, self.qa = tpos, trot, qa
        out = {}
        # calcElbowInnerAngle
        dist = mag(tpos)
        if dist > self.arm_len:
            inner = 0.0
        else:
            u, l = self.upper_len, self.lower_len
            inner = math.degrees(math.acos(clamp((u * u + l * l - dist * dist) / (2.0 * u * l), -1.0, 1.0)))
            inner = 180.0 - inner if self.left else 180.0 + inner
        next_lower = (0.0, inner, 0.0)
        out["inner"] = inner
        # rotateShoulder
        tdir = normalized(tpos)
        ey = (-1.0 if self.left else 1.0) * math.degrees(math.acos(clamp(
            (dist * dist + self.upper_len ** 2 - self.lower_len ** 2) / (2.0 * dist * self.upper_len), -1.0, 1.0)))
        self.set_upper(from_to(self.arm_dir(), tdir))
        self.ua = qmul(angle_axis(ey, qrot(self.lower_rot(), UP)), self.ua)
        self.set_lower_local(euler(*next_lower))
        # correctElbowRotation (beforePositioningSettings)
        lt = mul(self.anchor_local(tpos), 1.0 / self.arm_len)
        f = clamp01(clamp01((0.4 - lt[2]) / abs(0.4) * 0.5) * clamp01((lt[1] - 0.1) / abs(0.1)) *
                    clamp01(1.0 - lt[0] * (-1.0 if self.left else 1.0))) * -0.5
        shd = normalized(sub((0.0, 0.0, 0.0), self.hand_pos()))
        target_dir = add(UP, mul(add(self.arm_dir(), mul(FWD, -0.2)), f))  # shoulder.transform.rotation: none
        c = cross(shd, mul(target_dir, 1000.0))
        uau = qrot(self.upper_rot(), UP)
        etu = dot(uau, target_dir)
        ea = v_angle(c, uau) + (0.0 if self.left else 180.0)
        self.ua = qmul(angle_axis(ea * sign(etu), shd), self.ua)
        # positionElbow (getElbowTargetAngle)
        p = mul(self.anchor_local(self.hand_pos()), 1.0 / self.arm_len)
        a = -60.0 * p[1] + 135.0
        if p[1] > 0:
            a += 260.0 * (max(0.6 - p[2], 0.0) * max(p[1], 0.0))
        else:
            a += -100.0 * (max(0.6 - p[2], 0.0) * max(-p[1], 0.0))
        a += -50.0 * max(p[0] * (1.0 if self.left else -1.0) + 0.1, 0.0)
        if a < 13.0 + 10.0:
            k = 13.0 + 10.0 - a
            a = 13.0 + 10.0 * (1.0 - math.log(1.0 + k) * 3.0)
        if self.left:
            a *= -1.0
        out["base"] = a
        self.rotate_elbow(a)
        # correctElbowAfterPositioning (elbowCorrectionSettings)
        lt = mul(self.anchor_local(tpos), 1.0 / self.arm_len)
        shd = normalized(sub((0.0, 0.0, 0.0), self.hand_pos()))
        ep = (-0.3 if self.left else 0.3, -1.0, -2.0)
        td = normalized(ep)
        c = cross(shd, td)
        uau = qrot(self.upper_rot(), UP)
        dv = tpos
        dv = mul(normalized(dv), mag(dv))  # shoulder.transform.InverseTransformDirection: none
        w = clamp01(clamp01((0.5 - math.hypot(dv[0], dv[2]) / self.arm_len) / 0.5) * 2.0 +
                    clamp01((-dv[2] + 0.1) * 3.0)) * clamp01((0.1 - lt[1]) / 0.1)
        etu = dot(uau, td)
        ea2 = v_angle(c, uau) + (0.0 if self.left else 180.0)
        self.ua = qmul(angle_axis(to_signed_euler(ea2 * sign(etu)) * clamp(w, 0.0, 1.0), shd), self.ua)
        out["near"] = w
        out["elbow0"] = self.lower_pos()
        # rotateElbowWithHandRight (handSettings)
        hu = qrot(trot, UP)
        lr = self.lower_rot()
        fa = get_angle_between(qrot(lr, RIGHT), qrot(trot, RIGHT), qrot(lr, UP), qrot(lr, FWD))
        hu = qrot(angle_axis(-fa, qrot(lr, FWD)), hu)
        eta = get_angle_between(qrot(lr, UP), hu, qrot(lr, FWD), qrot(lr, self.arm_dir()))
        de = (eta + (-45.0 if self.left else 45.0)) / 180.0
        de = sign(de) * abs(de) ** 1.5 * 180.0 * -0.3
        # (the port's one addition: after a gap, or the first frame, the eased turn is set, not eased from 0)
        self.idelta = de if reset else lerp_angle(self.idelta, de, dt / 0.08)
        out["dr"] = self.idelta
        self.rotate_elbow(self.idelta)
        # rotateElbowWithHandFoward
        lr = self.lower_rot()
        hr = qrot(trot, self.arm_dir())
        etf = get_angle_between(qrot(lr, self.arm_dir()), hr, qrot(lr, UP), qrot(lr, FWD))
        df = etf / 180.0
        if abs(df) < 0.3:
            df = 0.0
        else:
            df = (df - sign(df) * 0.3) / (1.0 - 0.3)
        df = sign(df) * abs(df) ** 2.0 * 180.0
        self.idelta_fwd = df if reset else lerp_angle(self.idelta_fwd, df, dt / 0.08)
        sdf = to_signed_euler(self.idelta_fwd)
        out["df"] = sdf
        self.rotate_elbow(sdf * 1.0)
        out["elbow"] = self.lower_pos()
        out["hand"] = self.hand_pos()
        return out

    def rotate_elbow(self, angle):  # rotateElbow
        shd = normalized(sub((0.0, 0.0, 0.0), self.hand_pos()))
        self.set_upper(qmul(angle_axis(angle, shd), self.upper_rot()))


def shoulder_up(hand, arm_len, left):
    """ShoulderPoser.rotateShoulderUp (multiplier 30, limits 33 forward and up, 0 back): the anchor's turn."""
    fr = hand[2] / arm_len
    ur = hand[1] / arm_len
    if fr > 0.0:
        y = clamp((fr - 0.5) * 30.0, 0.0, 33.0)
    else:
        y = clamp(-(fr + 0.08) * 30.0 * 10.0, -0.0, 0.0)
    z = clamp(-(ur - 0.5) * 30.0, -33.0, 0.0)
    s = 1.0 if left else -1.0
    return euler(0.0, y * s, z * s)


# ---- the game's lines -------------------------------------------------------------------------------------------------

NUM = r"(-?[0-9.]+(?:e[-+]?[0-9]+)?|-?nan|-?inf)"
LINE = re.compile(r"VR vk: frame (\d+): (left|right): t {0} {0} {0} qh {0} {0} {0} {0} qa {0} {0} {0} {0} u {0} l {0} "
                  r"dt {0} ir {0} if {0} reset (\d) -> base {0} near {0} dr {0} df {0} elbow0 {0} {0} {0} "
                  r"elbow {0} {0} {0} kept {0}(?: collar {0} {0} {0} L {0} wrist (\d) {0})?".format(NUM))


def q_angle(a, b):
    """The angle between two turns in degrees (q and -q the same turn). Each is made whole first and the angle taken
    from the relative turn's own parts (atan2): the log's quaternions have 6 decimals, a length a little off 1, and
    acos of their dot near 1 turned that rounding into about 0.09 degrees (session 49, vr924)."""
    na = math.sqrt(sum(x * x for x in a))
    nb = math.sqrt(sum(x * x for x in b))
    ax, ay, az, aw = (x / na for x in a)
    bx, by, bz, bw = (x / nb for x in b)
    # conj(a) * b, (x, y, z, w)
    rw = aw * bw + ax * bx + ay * by + az * bz
    rx = aw * bx - ax * bw - ay * bz + az * by
    ry = aw * by + ax * bz - ay * bw - az * bx
    rz = aw * bz - ax * by + ay * bx - az * bw
    return math.degrees(2.0 * math.atan2(math.sqrt(rx * rx + ry * ry + rz * rz), abs(rw)))


def check_logs(paths):
    rng = random.Random(1)
    worst = {"elbow": (0.0, ""), "elbow0": (0.0, ""), "base": (0.0, ""), "near": (0.0, ""), "dr": (0.0, ""),
             "df": (0.0, "")}
    n = 0
    bad = 0
    edge = 0  # lines that differ only on a knife edge: a nudge of 0.05 mm to the hand makes them agree
    n_collar = bad_collar = 0
    worst_collar = 0.0
    for path in paths:
        with open(path, "r", encoding="utf-8", errors="replace") as fh:
            for raw in fh:
                m = LINE.search(raw)
                if not m:
                    continue
                g = m.groups()
                frame, side = int(g[0]), g[1]
                v = [float(x) for x in g[2:18]]  # t (3), qh (4), qa (4), u, l, dt, ir, if
                reset = g[18] == "1"
                r = [float(x) for x in g[19:30]]  # base, near, dr, df, elbow0 (3), elbow (3), kept
                # (session 49) the collar's input, when the line has it: ShoulderPoser.rotateShoulderUp again in
                # Python from the hand's place under the rest shoulder (chest axes) and the arm's length, against the
                # game's qa (the anchor's turn it fed the arm)
                if g[30] is not None:
                    off = (float(g[30]), float(g[31]), float(g[32]))
                    qa_py = shoulder_up(off, max(1.0, float(g[33])), side == "left")
                    d_qa = q_angle(qa_py, tuple(float(x) for x in g[9:13]))
                    n_collar += 1
                    if d_qa > 0.05:
                        bad_collar += 1
                        if bad_collar <= 8:
                            print("  COLLAR DIFFERS %s frame %d %s: %.4f deg" % (path.split("/")[-1], frame, side,
                                                                                d_qa))
                    worst_collar = max(worst_collar, d_qa)
                t = mul(tuple(v[0:3]), 1.0 / KU)
                qh, qa = tuple(v[3:7]), tuple(v[7:11])
                u, l, dt, ir0, if0 = v[11] / KU, v[12] / KU, v[13], v[14], v[15]
                arm = VRArmIK(u, l, side == "left", rng)
                arm.idelta, arm.idelta_fwd = ir0, if0
                o = arm.update(t, qh, qa, dt, reset)
                n += 1
                d_e = mag(sub(mul(o["elbow"], KU), tuple(r[7:10]))) / KU * 1000.0
                d_e0 = mag(sub(mul(o["elbow0"], KU), tuple(r[4:7]))) / KU * 1000.0
                diffs = {"elbow": d_e, "elbow0": d_e0, "base": abs(o["base"] - r[0]), "near": abs(o["near"] - r[1]),
                         "dr": abs(delta_angle(o["dr"], r[2])), "df": abs(delta_angle(o["df"], r[3]))}
                where = "%s frame %d %s" % (path.split("/")[-1], frame, side)
                fail = d_e > 1.0 or d_e0 > 1.0 or any(diffs[k] > 0.05 for k in ("base", "dr", "df")) or \
                    diffs["near"] > 0.001
                if fail:
                    # (session 49, the cross-check's point 6) the game sums in 32-bit floats, this in 64: on a knife
                    # edge (a clamp's or a sign's turning point, the deadzone's 0.3) the two may fall either side. A
                    # line whose Python answer, from the hand nudged 0.05 mm along any axis, meets the game's is told
                    # apart as such; every other is a real difference.
                    for ax_i in range(3):
                        for s in (-1.0, 1.0):
                            tn = list(t)
                            tn[ax_i] += s * 0.00005
                            arm_n = VRArmIK(u, l, side == "left", rng)
                            arm_n.idelta, arm_n.idelta_fwd = ir0, if0
                            on = arm_n.update(tuple(tn), qh, qa, dt, reset)
                            if mag(sub(mul(on["elbow"], KU), tuple(r[7:10]))) / KU * 1000.0 <= 1.0 and \
                                    mag(sub(mul(on["elbow0"], KU), tuple(r[4:7]))) / KU * 1000.0 <= 1.0:
                                fail = False
                    if not fail:
                        edge += 1
                        print("  ON A KNIFE EDGE %s: elbow %.3f mm off; a 0.05 mm nudge to the hand meets the game's"
                              % (where, d_e))
                if fail:
                    bad += 1
                    if bad <= 8:
                        print("  DIFFERS %s: elbow %.3f mm, elbow0 %.3f mm, base %.4f (%.3f vs %.3f), near %.4f, "
                              "dr %.4f (%.3f vs %.3f), df %.4f (%.3f vs %.3f)" %
                              (where, d_e, d_e0, diffs["base"], o["base"], r[0], diffs["near"], diffs["dr"], o["dr"],
                               r[2], diffs["df"], o["df"], r[3]))
                for k, d in diffs.items():
                    if d > worst[k][0]:
                        worst[k] = (d, where)
    print("VRArmIK check: %d lines from the game, %d differ, %d on a knife edge" % (n, bad, edge))
    for k in ("elbow", "elbow0"):
        print("  %-6s worst %.4f mm (%s)" % (k, worst[k][0], worst[k][1]))
    for k in ("base", "near", "dr", "df"):
        print("  %-6s worst %.5f (%s)" % (k, worst[k][0], worst[k][1]))
    if n_collar:
        print("  collar: %d lines, %d differ, worst %.5f deg" % (n_collar, bad_collar, worst_collar))
    ok = n > 0 and bad == 0 and bad_collar == 0
    print("RESULT: %s" % ("PASS" if ok else ("FAIL" if n else "NO LINES")))
    return ok


# ---- poses ------------------------------------------------------------------------------------------------------------


def hand_rot(along, back, left):
    """target.rotation from the hand's direction to the fingers and out of its back (the port's qh, sh3vr_ik.cpp): the
    drawn hand's turn from VRArmIK's palm-down T pose hand (RightArm.prefab, LeftArm.prefab): x along (right) or back
    along (left), y out of the back of the hand, z the thumb's side."""
    x = normalized(mul(along, -1.0) if left else along)
    b = normalized(back)
    y = normalized(sub(b, mul(x, dot(b, x))))
    z = cross(x, y)
    # rotation matrix columns x, y, z -> quaternion
    m00, m01, m02 = x[0], y[0], z[0]
    m10, m11, m12 = x[1], y[1], z[1]
    m20, m21, m22 = x[2], y[2], z[2]
    tr = m00 + m11 + m22
    if tr > 0:
        s = math.sqrt(tr + 1.0) * 2
        q = ((m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s, 0.25 * s)
    elif m00 > m11 and m00 > m22:
        s = math.sqrt(1.0 + m00 - m11 - m22) * 2
        q = (0.25 * s, (m01 + m10) / s, (m02 + m20) / s, (m21 - m12) / s)
    elif m11 > m22:
        s = math.sqrt(1.0 + m11 - m00 - m22) * 2
        q = ((m01 + m10) / s, 0.25 * s, (m12 + m21) / s, (m02 - m20) / s)
    else:
        s = math.sqrt(1.0 + m22 - m00 - m11) * 2
        q = ((m02 + m20) / s, (m12 + m21) / s, 0.25 * s, (m10 - m01) / s)
    return q


def mirror_v(v):
    return (-v[0], v[1], v[2])


def mirror_q(q):
    return (q[0], -q[1], -q[2], q[3])


def describe(o, t, left):
    e = o["elbow"]
    out = -e[0] if left else e[0]
    below = math.degrees(math.atan2(-e[1], math.hypot(e[0], e[2])))
    n = normalized(t)
    dn = sub((0, -1, 0), mul(n, dot((0, -1, 0), n)))
    ev = sub(e, mul(n, dot(e, n)))
    ou = sub(mirror_v(RIGHT) if left else RIGHT, mul(n, dot(mirror_v(RIGHT) if left else RIGHT, n)))
    sw = 0.0
    if mag(dn) > 1e-3 and mag(ev) > 1e-3:
        dn = normalized(dn)
        ou = sub(ou, mul(dn, dot(ou, dn)))
        sw = math.degrees(math.atan2(dot(ev, normalized(ou)), dot(ev, dn))) if mag(ou) > 1e-3 else 0.0
    reach = mag(sub(o["hand"], t)) * 1000.0
    return below, out * 100.0, sw, reach


def poses():
    rng = random.Random(7)
    u, l = 0.27, 0.255  # Heather's upper arm and forearm (about: build 343's log reads 0.268 and 0.256 m)
    L = u + l
    ok = True
    print("VRArmIK poses (her chest's axes: x right, y up, z forward; from the shoulder; metres):")
    cases = [
        ("one hand straight ahead, thumb up", False, (0.0, -0.05, 0.42), (0, 0.2, 1), (1, 0, 0)),
        ("rifle grip hand at the cheek", False, (-0.12, -0.12, 0.30), (0, 0, 1), (1, 0.3, 0)),
        ("support hand under a foregrip", True, (0.20, -0.20, 0.42), (0.35, 0.1, 1), (0, -1, 0)),
        ("support hand wrapped on a handgun", True, (0.18, -0.08, 0.40), (0.1, 0.25, 1), (-1, 0.2, 0)),
        ("handgun tipped up, support hand", True, (0.18, 0.02, 0.38), (0.1, 0.8, 0.6), (-1, 0.1, 0)),
        ("hands overhead", False, (0.05, 0.45, 0.12), (0, 1, 0.1), (1, 0, 0)),
        ("hand at the far shoulder", False, (-0.32, -0.02, 0.10), (-1, 0, 0.2), (0, 0, 1)),
        ("hand behind the hip", False, (0.08, -0.40, -0.18), (0, -1, -0.2), (1, 0, 0)),
        ("hand at full reach and past it", False, (0.0, 0.0, 0.60), (0, 0, 1), (1, 0, 0)),
        ("hand low at the side, relaxed", False, (0.03, -0.48, 0.05), (0, -1, 0), (1, 0, 0)),
    ]
    for name, left, t, along, back in cases:
        q = hand_rot(along, back, left)
        qa = shoulder_up(t, L, left)
        arm = VRArmIK(u, l, left, rng)
        o = arm.update(t, q, qa, 1.0 / 72.0, True)
        below, out, sw, reach = describe(o, t, left)
        e = o["elbow"]
        elen = mag(e) * 1000.0
        fa = mag(sub(o["hand"], e)) * 1000.0
        bad = abs(elen - u * 1000.0) > 0.1 or abs(fa - l * 1000.0) > 0.1 or any(x != x for x in e)
        if mag(t) <= L and reach > 0.1:
            bad = True
        if bad:
            ok = False
        print("  %-36s %s: elbow %.0f deg below level, %.1f cm out, %.0f deg round from down toward out; "
              "base %.0f, near %.2f, hand's roll %.0f, bend %.0f; hand %.1f mm off%s" %
              (name, "left" if left else "right", below, out, sw, o["base"], o["near"], o["dr"], o["df"], reach,
               "  BAD (bone lengths or reach)" if bad else ""))
    # the same poses mirrored: the left arm must make the right's elbow, mirrored
    worst = 0.0
    for i in range(2000):
        t = (rng.uniform(-0.35, 0.45), rng.uniform(-0.5, 0.5), rng.uniform(-0.25, 0.6))
        if mag(t) < 0.12:
            continue
        q = rand_quat(rng)
        qa = shoulder_up(t, L, False)
        a = VRArmIK(u, l, False, rng).update(t, q, qa, 1.0 / 72.0, True)
        b = VRArmIK(u, l, True, rng).update(mirror_v(t), mirror_q(q), mirror_q(qa), 1.0 / 72.0, True)
        d = mag(sub(mirror_v(a["elbow"]), b["elbow"])) * 1000.0
        worst = max(worst, d)
    print("  mirror: the left arm's elbow vs the right's mirrored, 2000 random poses: worst %.4f mm%s" %
          (worst, "" if worst < 0.5 else "  NOT MIRRORED"))
    if worst >= 0.5:
        ok = False
    # sweeps: the hand moved 5 mm a frame on paths in front of her; the elbow's largest move in one frame
    print("  sweeps, the hand 5 mm a frame (72 a second), its turn held: the elbow's largest move in a frame:")
    paths = [
        ("ahead, low to high", lambda k: (0.05, -0.45 + 0.9 * k, 0.40)),
        ("ahead, across the body", lambda k: (0.35 - 0.7 * k, -0.10, 0.38)),
        ("in toward the chest", lambda k: (0.05, -0.10, 0.55 - 0.45 * k)),
        ("across at the chest", lambda k: (0.30 - 0.6 * k, -0.15, 0.15)),
        ("around the side, high", lambda k: (0.30, 0.25, 0.45 - 0.6 * k)),
    ]
    for left in (False, True):
        for name, f in paths:
            step = 0.005 / max(1e-6, mag(sub(f(1.0), f(0.0))))
            pts = [f(0.0)]
            k = 0.0
            while k < 1.0:
                k += step
                pts.append(f(min(k, 1.0)))
            q = hand_rot((0, 0.2, 1), (-1, 0, 0) if left else (1, 0, 0), left)
            arm = VRArmIK(u, l, left, rng)
            prev = None
            big, where = 0.0, pts[0]
            big_in, where_in = 0.0, pts[0]
            for i, p in enumerate(pts):
                if left:
                    p = mirror_v(p)
                o = arm.update(p, q, shoulder_up(p, L, left), 1.0 / 72.0, i == 0)
                if prev is not None:
                    d = mag(sub(o["elbow"], prev)) * 1000.0
                    if d > big:
                        big, where = d, p
                    # (a held weapon keeps each hand 1 cm inside her reach, 0.999 of the arm: sh3vr_combat.cpp's fit)
                    if mag(p) < 0.999 * L - 0.01 and mag(prev_p) < 0.999 * L - 0.01 and d > big_in:
                        big_in, where_in = d, p
                prev, prev_p = o["elbow"], p
            flag = "" if big_in < 25.0 else "  JUMPS"
            if big_in >= 25.0:
                ok = False
            print("    %-5s %-26s %5.1f mm inside the held reach (hand at %.2f %.2f %.2f); %5.1f mm in all, at "
                  "%.0f%% of the arm%s" % ("left" if left else "right", name, big_in, where_in[0], where_in[1],
                                         where_in[2], big, mag(where) / L * 100.0, flag))
    print("  (in the last 1 cm of reach a straight arm's elbow moves fast as the hand comes in: the two bones' own "
          "geometry, the same for every arm of two rigid bones; a held weapon never takes a hand there)")
    print("RESULT: %s" % ("PASS" if ok else "FAIL"))
    return ok


def main(argv):
    if not argv or argv[0] == "--poses":
        return 0 if poses() else 1
    return 0 if check_logs(argv) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

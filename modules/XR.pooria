# XR.por — POORIA XR core math: vectors, quaternions, poses.
#
# Pure POORIA, no native calls. The same math exists in core/xr_math.c
# (used by the Android host); the two implementations are cross-checked
# by tests in both suites. Conventions match the C core: right-handed,
# Y up, quaternion (x, y, z, w), angles in radians.
#
# Orientation here is 3-DOF only. Nothing in this module claims
# positional tracking or SLAM — see docs/TRACKING.md.

use Math.

type Vec3 {
  x as Num,
  y as Num,
  z as Num
}

type Quat {
  x as Num,
  y as Num,
  z as Num,
  w as Num
}

# Flat pose record (position + rotation) so poses stay simple values
# that can be printed, stored in maps, and JSON-encoded.
type Pose {
  x as Num,
  y as Num,
  z as Num,
  qw as Num,
  qx as Num,
  qy as Num,
  qz as Num
}

function vec(x as Num, y as Num, z as Num) as Vec3
  return Vec3 { x: x, y: y, z: z }.
end

function vec_add(a as Vec3, b as Vec3) as Vec3
  return vec(a.x + b.x, a.y + b.y, a.z + b.z).
end

function vec_sub(a as Vec3, b as Vec3) as Vec3
  return vec(a.x - b.x, a.y - b.y, a.z - b.z).
end

function vec_scale(a as Vec3, s as Num) as Vec3
  return vec(a.x * s, a.y * s, a.z * s).
end

function vec_dot(a as Vec3, b as Vec3) as Num
  return a.x * b.x + a.y * b.y + a.z * b.z.
end

function vec_cross(a as Vec3, b as Vec3) as Vec3
  return vec(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x).
end

function vec_len(a as Vec3) as Num
  return Math.sqrt(vec_dot(a, a)).
end

function vec_norm(a as Vec3) as Vec3
  let l as Num be vec_len(a).
  if l < 0.000000000001 then
    return vec(0.0, 0.0, 0.0).
  end
  return vec_scale(a, 1.0 / l).
end

function vec_lerp(a as Vec3, b as Vec3, t as Num) as Vec3
  return vec_add(a, vec_scale(vec_sub(b, a), t)).
end

function quat_identity() as Quat
  return Quat { x: 0.0, y: 0.0, z: 0.0, w: 1.0 }.
end

function quat_normalize(q as Quat) as Quat
  let l as Num be Math.sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w).
  if l < 0.000000000001 then
    return quat_identity().
  end
  return Quat { x: q.x / l, y: q.y / l, z: q.z / l, w: q.w / l }.
end

function quat_from_axis_angle(axis as Vec3, radians as Num) as Quat
  let a as Vec3 be vec_norm(axis).
  let half as Num be 0.5 * radians.
  let s as Num be Math.sin(half).
  return Quat { x: a.x * s, y: a.y * s, z: a.z * s, w: Math.cos(half) }.
end

# Applies b first, then a.
function quat_mul(a as Quat, b as Quat) as Quat
  return Quat {
    x: a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
    y: a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
    z: a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
    w: a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z
  }.
end

function quat_conjugate(q as Quat) as Quat
  return Quat { x: 0.0 - q.x, y: 0.0 - q.y, z: 0.0 - q.z, w: q.w }.
end

function quat_rotate(q as Quat, v as Vec3) as Vec3
  let u as Vec3 be vec(q.x, q.y, q.z).
  let t as Vec3 be vec_cross(u, v).
  let combined as Vec3 be vec_add(vec_scale(t, q.w), vec_cross(u, t)).
  return vec_add(v, vec_scale(combined, 2.0)).
end

function quat_slerp(a as Quat, b as Quat, t as Num) as Quat
  let dot as Num be a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w.
  let bb as Quat be b.
  if dot < 0.0 then
    set bb to Quat { x: 0.0 - b.x, y: 0.0 - b.y, z: 0.0 - b.z, w: 0.0 - b.w }.
    set dot to 0.0 - dot.
  end
  if dot > 0.9995 then
    return quat_normalize(Quat {
      x: a.x + t * (bb.x - a.x),
      y: a.y + t * (bb.y - a.y),
      z: a.z + t * (bb.z - a.z),
      w: a.w + t * (bb.w - a.w)
    }).
  end
  let theta as Num be Math.atan2(Math.sqrt(Math.max_num(0.0, 1.0 - dot * dot)), dot).
  let s as Num be Math.sin(theta).
  let wa as Num be Math.sin((1.0 - t) * theta) / s.
  let wb as Num be Math.sin(t * theta) / s.
  return Quat { x: wa * a.x + wb * bb.x, y: wa * a.y + wb * bb.y, z: wa * a.z + wb * bb.z, w: wa * a.w + wb * bb.w }.
end

# asin(x) via atan2 (Math has no asin/acos natives).
function asin_num(x as Num) as Num
  let clamped as Num be Math.clamp(x, -1.0, 1.0).
  return Math.atan2(clamped, Math.sqrt(Math.max_num(0.0, 1.0 - clamped * clamped))).
end

# Pitch about X, then yaw about Y, then roll about Z (R = Ry * Rx * Rz).
function quat_from_euler(pitch as Num, yaw as Num, roll as Num) as Quat
  let qx as Quat be quat_from_axis_angle(vec(1.0, 0.0, 0.0), pitch).
  let qy as Quat be quat_from_axis_angle(vec(0.0, 1.0, 0.0), yaw).
  let qz as Quat be quat_from_axis_angle(vec(0.0, 0.0, 1.0), roll).
  return quat_mul(qy, quat_mul(qx, qz)).
end

# Returns [pitch, yaw, roll] as a List[Num].
function quat_to_euler(q as Quat) as List[Num]
  let n as Quat be quat_normalize(q).
  let pitch as Num be asin_num(2.0 * (n.w * n.x - n.y * n.z)).
  let yaw as Num be Math.atan2(2.0 * (n.y * n.w + n.x * n.z), 1.0 - 2.0 * (n.x * n.x + n.y * n.y)).
  let roll as Num be Math.atan2(2.0 * (n.x * n.y + n.z * n.w), 1.0 - 2.0 * (n.x * n.x + n.z * n.z)).
  return [pitch, yaw, roll].
end

function pose_identity() as Pose
  return Pose { x: 0.0, y: 0.0, z: 0.0, qw: 1.0, qx: 0.0, qy: 0.0, qz: 0.0 }.
end

function make_pose(x as Num, y as Num, z as Num, q as Quat) as Pose
  return Pose { x: x, y: y, z: z, qw: q.w, qx: q.x, qy: q.y, qz: q.z }.
end

function pose_with_euler(x as Num, y as Num, z as Num, pitch as Num, yaw as Num, roll as Num) as Pose
  return make_pose(x, y, z, quat_from_euler(pitch, yaw, roll)).
end

function pose_quat(p as Pose) as Quat
  return Quat { x: p.qx, y: p.qy, z: p.qz, w: p.qw }.
end

function pose_pos(p as Pose) as Vec3
  return vec(p.x, p.y, p.z).
end

function pose_lerp(a as Pose, b as Pose, t as Num) as Pose
  let mid as Vec3 be vec_lerp(pose_pos(a), pose_pos(b), t).
  let q as Quat be quat_slerp(pose_quat(a), pose_quat(b), t).
  return make_pose(mid.x, mid.y, mid.z, q).
end

function pose_forward(p as Pose) as Vec3
  return quat_rotate(pose_quat(p), vec(0.0, 0.0, -1.0)).
end

function pose_right(p as Pose) as Vec3
  return quat_rotate(pose_quat(p), vec(1.0, 0.0, 0.0)).
end

function pose_up(p as Pose) as Vec3
  return quat_rotate(pose_quat(p), vec(0.0, 1.0, 0.0)).
end

# Pose of a point in front of the camera at the given distance (metres),
# used to place virtual objects at a fixed depth in fallback mode.
function pose_in_front(p as Pose, distance as Num) as Pose
  let f as Vec3 be pose_forward(p).
  let target as Vec3 be vec_add(pose_pos(p), vec_scale(f, distance)).
  return make_pose(target.x, target.y, target.z, pose_quat(p)).
end

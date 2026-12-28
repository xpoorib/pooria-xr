# XR module tests. Run via tests/pooria/run_tests.sh (needs `por`).
use Math.
use "../../modules/XR".

let failures as Int be 0.

function check(cond as Bool, label as Text) as Void
  if not cond then
    print("FAIL: " + label).
    set failures to failures + 1.
  end
end

function near(a as Num, b as Num, eps as Num) as Bool
  return Math.abs_num(a - b) <= eps.
end

let q as Quat be XR.quat_from_axis_angle(XR.vec(0.0, 1.0, 0.0), Math.PI / 2.0).
let fwd as Vec3 be XR.quat_rotate(q, XR.vec(0.0, 0.0, -1.0)).
check(near(fwd.x, -1.0, 0.00001) and near(fwd.y, 0.0, 0.00001) and near(fwd.z, 0.0, 0.00001), "yaw 90 forward").

let mid as Quat be XR.quat_slerp(XR.quat_identity(), XR.quat_from_axis_angle(XR.vec(0.0, 1.0, 0.0), Math.PI / 2.0), 0.5).
let fwd45 as Vec3 be XR.quat_rotate(mid, XR.vec(0.0, 0.0, -1.0)).
check(near(fwd45.x, -0.70710678, 0.0001) and near(fwd45.z, -0.70710678, 0.0001), "slerp midpoint").

let euler as List[Num] be XR.quat_to_euler(XR.quat_from_euler(0.3, -0.7, 0.1)).
check(near(euler[0], 0.3, 0.00001) and near(euler[1], -0.7, 0.00001) and near(euler[2], 0.1, 0.00001), "euler roundtrip").

let pose as Pose be XR.pose_with_euler(1.0, 2.0, 3.0, 0.0, Math.PI / 2.0, 0.0).
let f2 as Vec3 be XR.pose_forward(pose).
check(near(f2.x, -1.0, 0.00001), "pose_forward").

let lerped as Pose be XR.pose_lerp(XR.pose_identity(), XR.make_pose(4.0, 0.0, 0.0, XR.quat_identity()), 0.25).
check(near(lerped.x, 1.0, 0.000001), "pose_lerp position").

let in_front as Pose be XR.pose_in_front(XR.pose_identity(), 2.0).
check(near(in_front.z, -2.0, 0.000001), "pose_in_front").

check(near(XR.vec_len(XR.vec_norm(XR.vec(3.0, 4.0, 0.0))), 1.0, 0.000001), "vec_norm").

if failures == 0 then
  print("ALL OK").
else
  print(to_text(failures) + " failures").
  raise "test failures".
end

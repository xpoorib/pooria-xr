# VR + Sync + Scene + Capability module tests.
use Math.
use Conversion.
use "../../modules/XR".
use "../../modules/VR".
use "../../modules/Sync".
use "../../modules/Scene".
use "../../modules/Capability".
use "../../modules/Ray".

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

# --- VR ---
let frame as StereoFrame be VR.stereo_frame(VR.default_config(), XR.pose_identity(), 1280.0, 720.0).
check(near(frame.left.pose.x, -0.032, 0.000001), "left eye offset").
check(near(frame.right.pose.x, 0.032, 0.000001), "right eye offset").
check(near(frame.left.viewport_w, 640.0, 0.000001) and near(frame.right.viewport_x, 640.0, 0.000001), "landscape split").
let portrait as StereoFrame be VR.stereo_frame(VR.default_config(), XR.pose_identity(), 720.0, 1280.0).
check(near(portrait.left.viewport_h, 640.0, 0.000001) and near(portrait.right.viewport_y, 640.0, 0.000001), "portrait split").

# --- Sync ---
let packet as Map[Any, Any] be Sync.encode_pose(7, 99, -3, XR.make_pose(1.5, -2.0, 3.25, XR.quat_identity()), 2.5, 123456).
check(Conversion.expect_int(packet["sequence"]) == 7, "packet sequence").
check(Conversion.expect_int(packet["entity"]) == -3, "packet entity").
let decoded as Pose be Sync.decode_pose(packet).
check(near(decoded.x, 1.5, 0.000001) and near(decoded.z, 3.25, 0.000001), "packet decode").
check(Sync.is_newer(8, 7), "newer").
check(not Sync.is_newer(7, 7), "same is not newer").
check(not Sync.is_newer(6, 7), "older is not newer").
check(Sync.is_newer(0, 4294967295), "sequence wrap-around").
let mid as Pose be Sync.interpolate_pose(XR.pose_identity(), XR.make_pose(4.0, 0.0, 0.0, XR.quat_identity()), 0.5).
check(near(mid.x, 2.0, 0.000001), "sync interpolation").

# Snapshot: stale packet for the same entity is dropped.
let state as Map[Any, Any] be {}.
set state to Sync.apply_snapshot(state, [Sync.encode_pose(5, 1, 1, XR.make_pose(1.0, 0.0, 0.0, XR.quat_identity()), 1.0, 100)]).
set state to Sync.apply_snapshot(state, [Sync.encode_pose(4, 1, 1, XR.make_pose(9.0, 0.0, 0.0, XR.quat_identity()), 1.0, 200)]).
let entry as List[Any] be Conversion.expect_list(state[1]).
check(Conversion.expect_int(entry[0]) == 5, "stale snapshot dropped").

# --- Scene ---
let entities as List[Any] be [].
set entities to Scene.add(entities, Scene.make_entity(1, "cube", "cube", 0.0, 0.0, -5.0, 2.0, 1.0, 0.0, 0.0)).
set entities to Scene.add(entities, Scene.make_entity(1, "dup", "cube", 0.0, 0.0, -5.0, 2.0, 0.0, 1.0, 0.0)).
check(len(entities) == 1, "duplicate id rejected").
set entities to Scene.add(entities, Scene.make_entity(2, "ball", "sphere", 0.0, 0.0, -5.0, 2.0, 0.0, 0.0, 1.0)).
check(Scene.find_index(entities, 2) == 1, "find entity").
check(Scene.count_visible(entities) == 2, "count visible").
let ray as Ray be Ray.make_ray(XR.vec(0.0, 0.0, 0.0), XR.vec(0.0, 0.0, -1.0)).
let hit as List[Any] be Scene.raycast(entities, ray).
check(Conversion.expect_int(hit[0]) == 1, "scene raycast nearest").
set entities to Scene.set_visible(entities, 1, false).
let hit2 as List[Any] be Scene.raycast(entities, ray).
check(Conversion.expect_int(hit2[0]) == 2, "hidden entity skipped").
set entities to Scene.remove_by_id(entities, 2).
check(len(entities) == 1, "remove entity").

# --- Capability ---
let probe as Probe be Probe {
  has_camera: true, has_accelerometer: true, has_gyroscope: true, has_rotation_vector: true,
  has_magnetometer: false, arcore_installed: false, arcore_certified: false,
  openxr_runtime: false, stereo_display: true, has_gps: false
}.
let sel as Selection be Capability.select(probe).
check(sel.backend == "marker" and not sel.can_do_6dof and sel.can_do_orientation, "marker selection").
set probe.arcore_installed to true.
let sel2 as Selection be Capability.select(probe).
check(sel2.backend == "arcore" and sel2.can_do_6dof, "arcore selection").
set probe.openxr_runtime to true.
check(Capability.select(probe).backend == "openxr", "openxr priority").
check(Capability.tracking_claim("fallback-sensor") == "3-DOF orientation only (no positional tracking, no SLAM)", "honest claim").

if failures == 0 then
  print("ALL OK").
else
  print(to_text(failures) + " failures").
  raise "test failures".
end

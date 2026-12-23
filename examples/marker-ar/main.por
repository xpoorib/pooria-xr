# Marker-based AR experience — POORIA XR example.
#
# Desktop simulation: a scripted frame sequence feeds decoded marker
# ids (as the host's C detector would produce) into the Marker state
# machine. The cube anchors to marker 42 once locked; losing the marker
# hides it again. Print, then run:  por run examples/marker-ar/main.por
# On Android: choose Marker AR and hold the printed marker in frame.

use "../../modules/XR".
use "../../modules/Marker".
use "../../modules/Scene".

let state as MarkerState be Marker.make_state(42).
let entities as List[Any] be [].
set entities to Scene.add(entities, Scene.make_entity(1, "marker-cube", "cube", 0.0, 0.0, -1.0, 0.3, 1.0, 0.6, 0.1)).

# Simulated frames: nothing, nothing, marker, marker, lost, marker, marker.
let frames as List[Int] be [-1, -1, 42, 42, -1, 42, 42].
for frame in frames do
  set state to Marker.update(state, frame, 2, 2).
  if state.locked then
    set entities to Scene.set_visible(entities, 1, true).
    print("frame: marker 42 LOCKED — cube visible").
  else
    set entities to Scene.set_visible(entities, 1, false).
    print("frame: marker 42 not locked — cube hidden").
  end
end

# Estimated pose from corner samples (affine estimate, see Marker.por).
let corners as List[Vec3] be [Vec3 { x: 60.0, y: 40.0, z: 0.0 }, Vec3 { x: 100.0, y: 40.0, z: 0.0 }, Vec3 { x: 100.0, y: 80.0, z: 0.0 }, Vec3 { x: 60.0, y: 80.0, z: 0.0 }].
let pose as Pose be Marker.pose_from_corners(corners, 100.0, 80.0, 60.0, 0.1).
set entities to Scene.set_pose(entities, 1, pose).
print("cube placed at estimated pose z=" + to_text(pose.z) + " (affine estimate; host uses homography)").
print("visible entities: " + to_text(Scene.count_visible(entities))).

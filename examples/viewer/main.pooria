# Virtual object viewer — POORIA XR example.
#
# Desktop simulation of the Android viewer: a head pose sequence drives
# a scene of primitives placed in front of the camera. Tap cycles the
# selected object. Run:  por run examples/viewer/main.por
# The Android host renders the same scene from examples/viewer/scene.json.

use JSON.
use "../../modules/XR".
use "../../modules/Scene".

let entities as List[Any] be [].
set entities to Scene.add(entities, Scene.make_entity(1, "cube", "cube", 0.0, 0.0, -2.0, 0.5, 1.0, 0.2, 0.2)).
set entities to Scene.add(entities, Scene.make_entity(2, "ball", "sphere", 0.6, 0.2, -2.0, 0.6, 0.2, 0.4, 1.0)).
set entities to Scene.add(entities, Scene.make_entity(3, "table", "plane", 0.0, -0.6, -2.5, 2.0, 0.2, 0.8, 0.2)).

let selected as Int be 1.
let head as Pose be XR.pose_with_euler(0.0, 0.0, 0.0, 0.0, 0.0, 0.0).

# Simulated sensor frames: yaw sweeps left then right.
let frames as List[Num] be [-0.4, -0.2, 0.0, 0.2, 0.4].
for yaw in frames do
  set head to XR.pose_with_euler(0.0, 0.0, 0.0, 0.0, yaw, 0.0).
  print("head yaw " + to_text(yaw) + " forward (" + to_text(XR.pose_forward(head).x) + ", " + to_text(XR.pose_forward(head).z) + ")").
end

# Tap cycles selection.
set selected to 2.
set selected to 3.
print("selected: " + to_text(selected)).

# Place the selected object 1.5 m in front of the current head pose.
let target as Pose be XR.pose_in_front(head, 1.5).
set entities to Scene.set_pose(entities, selected, target).
print("moved entity " + to_text(selected) + " to z=" + to_text(target.z)).
print("visible entities: " + to_text(Scene.count_visible(entities))).
print(JSON.stringify(entities)).

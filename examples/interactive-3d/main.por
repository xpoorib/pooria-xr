# Interactive 3D AR demo — POORIA XR example.
#
# Tap selects the object under the tap (raycast from the head pose),
# dragging moves it left/right, pinch scales it. The simulation scripts
# three taps and one drag so the interaction logic is testable headless:
#   por run examples/interactive-3d/main.por
# On Android: choose Interactive 3D and tap / drag / pinch on objects.

use Conversion.
use "../../modules/XR".
use "../../modules/Scene".
use "../../modules/Ray".

let entities as List[Any] be [].
set entities to Scene.add(entities, Scene.make_entity(1, "red-cube", "cube", -0.5, 0.0, -2.0, 0.5, 1.0, 0.2, 0.2)).
set entities to Scene.add(entities, Scene.make_entity(2, "blue-ball", "sphere", 0.5, 0.0, -2.0, 0.6, 0.2, 0.4, 1.0)).
set entities to Scene.add(entities, Scene.make_entity(3, "green-table", "plane", 0.0, -0.6, -2.5, 2.0, 0.2, 0.8, 0.2)).

let head as Pose be XR.pose_identity().
let selected as Int be -1.

# Tap toward the ball (right of centre).
let right_ray as Ray be Ray.make_ray(XR.vec(0.0, 0.0, 0.0), XR.vec(0.5, 0.0, -2.0)).
let hit as List[Any] be Scene.raycast(entities, right_ray).
set selected to Conversion.expect_int(hit[0]).
print("tap right: selected " + to_text(selected) + " at t=" + to_text(Conversion.expect_num(hit[1]))).

# Tap toward the left cube.
let left_ray as Ray be Ray.make_ray(XR.vec(0.0, 0.0, 0.0), XR.vec(-0.5, 0.0, -2.0)).
set selected to Conversion.expect_int(Scene.raycast(entities, left_ray)[0]).
print("tap left: selected " + to_text(selected)).

# Tap toward empty space: no selection.
let miss_ray as Ray be Ray.make_ray(XR.vec(0.0, 0.0, 0.0), XR.vec(0.0, 1.0, 0.0)).
set selected to Conversion.expect_int(Scene.raycast(entities, miss_ray)[0]).
print("tap up: selected " + to_text(selected) + " (expected -1)").

# Drag the cube right by 0.25 m.
let cube as Map[Any, Any] be Conversion.expect_map(entities[0]).
let dragged as Pose be XR.make_pose(Conversion.expect_num(cube["x"]) + 0.25, Conversion.expect_num(cube["y"]), Conversion.expect_num(cube["z"]), XR.quat_identity()).
set entities to Scene.set_pose(entities, 1, dragged).
print("dragged cube 1 to x=" + to_text(dragged.x)).
print("visible entities: " + to_text(Scene.count_visible(entities))).

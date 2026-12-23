# Mobile VR scene — POORIA XR example.
#
# Split-screen stereo: each head pose produces left/right eye poses and
# viewports. The Android host renders both eyes side by side (landscape)
# into one OpenGL surface. Run:  por run examples/mobile-vr/main.por

use "../../modules/XR".
use "../../modules/VR".

let cfg as StereoConfig be VR.default_config().
let heads as List[Num] be [-0.3, 0.0, 0.3].
for yaw in heads do
  let head as Pose be XR.pose_with_euler(0.0, 0.0, 0.0, 0.0, yaw, 0.0).
  let frame as StereoFrame be VR.stereo_frame(cfg, head, 1280.0, 720.0).
  print("yaw " + to_text(yaw) + " left eye (" + to_text(frame.left.pose.x) + ", " + to_text(frame.left.pose.z) + ") viewport " + to_text(frame.left.viewport_x) + "x" + to_text(frame.left.viewport_y) + " " + to_text(frame.left.viewport_w) + "x" + to_text(frame.left.viewport_h)).
  print("yaw " + to_text(yaw) + " right eye (" + to_text(frame.right.pose.x) + ", " + to_text(frame.right.pose.z) + ") viewport " + to_text(frame.right.viewport_x) + "x" + to_text(frame.right.viewport_y) + " " + to_text(frame.right.viewport_w) + "x" + to_text(frame.right.viewport_h)).
end

# Scene contents: a floating ring of spheres the user turns their head to find.
print("scene: 6 spheres on a 2 m ring, 1 m in front of the head pose origin").

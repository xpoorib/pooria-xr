# VR.por — stereo / split-screen mobile VR math (mirrors core/xr_vr.c).
# Symmetric frustums, eyes offset in world space by IPD/2. No positional
# tracking: the head pose comes from orientation sensors only.

use Math.
use "XR".

type StereoConfig {
  ipd_m as Num,
  fov_y_deg as Num,
  near_plane as Num,
  far_plane as Num,
  split_vertical as Bool
}

type EyeFrame {
  pose as Pose,
  viewport_x as Num,
  viewport_y as Num,
  viewport_w as Num,
  viewport_h as Num
}

type StereoFrame {
  left as EyeFrame,
  right as EyeFrame
}

function default_config() as StereoConfig
  return StereoConfig { ipd_m: 0.064, fov_y_deg: 60.0, near_plane: 0.05, far_plane: 100.0, split_vertical: true }.
end

# Vertical FOV -> half-angle tangent helper (hosts use this for clipping).
function tan_half_fov(cfg as StereoConfig) as Num
  return Math.tan(cfg.fov_y_deg * Math.PI / 360.0).
end

function stereo_frame(cfg as StereoConfig, head as Pose, screen_w as Num, screen_h as Num) as StereoFrame
  let right_vec as Vec3 be XR.pose_right(head).
  let half_ipd as Num be cfg.ipd_m / 2.0.
  let left_pos as Vec3 be XR.vec_sub(XR.pose_pos(head), XR.vec_scale(right_vec, half_ipd)).
  let right_pos as Vec3 be XR.vec_add(XR.pose_pos(head), XR.vec_scale(right_vec, half_ipd)).
  let left_pose as Pose be XR.make_pose(left_pos.x, left_pos.y, left_pos.z, XR.pose_quat(head)).
  let right_pose as Pose be XR.make_pose(right_pos.x, right_pos.y, right_pos.z, XR.pose_quat(head)).
  let left as EyeFrame be EyeFrame { pose: left_pose, viewport_x: 0.0, viewport_y: 0.0, viewport_w: 0.0, viewport_h: 0.0 }.
  let right as EyeFrame be EyeFrame { pose: right_pose, viewport_x: 0.0, viewport_y: 0.0, viewport_w: 0.0, viewport_h: 0.0 }.
  if cfg.split_vertical and screen_w >= screen_h then
    let half as Num be screen_w / 2.0.
    set left to EyeFrame { pose: left_pose, viewport_x: 0.0, viewport_y: 0.0, viewport_w: half, viewport_h: screen_h }.
    set right to EyeFrame { pose: right_pose, viewport_x: half, viewport_y: 0.0, viewport_w: half, viewport_h: screen_h }.
  else
    let half as Num be screen_h / 2.0.
    set left to EyeFrame { pose: left_pose, viewport_x: 0.0, viewport_y: 0.0, viewport_w: screen_w, viewport_h: half }.
    set right to EyeFrame { pose: right_pose, viewport_x: 0.0, viewport_y: half, viewport_w: screen_w, viewport_h: half }.
  end
  return StereoFrame { left: left, right: right }.
end

# Convenience: left/right eye poses for a head pose with default config.
function eye_poses(head as Pose) as List[Pose]
  let frame as StereoFrame be stereo_frame(default_config(), head, 1280.0, 720.0).
  return [frame.left.pose, frame.right.pose].
end

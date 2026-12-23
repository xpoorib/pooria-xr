# Capability.por — runtime capability detection (mirrors core/xr_capability.c).
# The host fills the probe from real APIs; this module only decides.
# It never upgrades a backend beyond what the probe reported.

type Probe {
  has_camera as Bool,
  has_accelerometer as Bool,
  has_gyroscope as Bool,
  has_rotation_vector as Bool,
  has_magnetometer as Bool,
  arcore_installed as Bool,
  arcore_certified as Bool,
  openxr_runtime as Bool,
  stereo_display as Bool,
  has_gps as Bool
}

type Selection {
  backend as Text,
  can_do_6dof as Bool,
  can_do_positional as Bool,
  can_do_orientation as Bool,
  uses_camera as Bool,
  reason as Text
}

function select(probe as Probe) as Selection
  if probe.openxr_runtime then
    return Selection {
      backend: "openxr", can_do_6dof: true, can_do_positional: true,
      can_do_orientation: true, uses_camera: false,
      reason: "OpenXR runtime detected; using OpenXR as the primary backend"
    }.
  end
  if probe.arcore_installed then
    let reason as Text be "ARCore installed on a certified device".
    if not probe.arcore_certified then
      set reason to "ARCore installed (device not on the certified list; ARCore may still run in limited mode)".
    end
    return Selection {
      backend: "arcore", can_do_6dof: true, can_do_positional: true,
      can_do_orientation: true, uses_camera: true, reason: reason
    }.
  end
  if probe.has_camera and (probe.has_accelerometer or probe.has_gyroscope or probe.has_rotation_vector) then
    return Selection {
      backend: "marker", can_do_6dof: false, can_do_positional: false,
      can_do_orientation: true, uses_camera: true,
      reason: "camera + motion sensors present, no ARCore/OpenXR: marker + orientation AR"
    }.
  end
  if probe.has_accelerometer or probe.has_gyroscope or probe.has_rotation_vector then
    return Selection {
      backend: "fallback-sensor", can_do_6dof: false, can_do_positional: false,
      can_do_orientation: true, uses_camera: probe.has_camera,
      reason: "motion sensors only: orientation-only fallback"
    }.
  end
  return Selection {
    backend: "fallback-sensor", can_do_6dof: false, can_do_positional: false,
    can_do_orientation: false, uses_camera: false,
    reason: "no sensors or camera available"
  }.
end

function tracking_claim(backend as Text) as Text
  if backend == "arcore" then
    return "6-DOF positional + orientation (ARCore SLAM)".
  end
  if backend == "openxr" then
    return "6-DOF positional + orientation (OpenXR runtime)".
  end
  if backend == "marker" then
    return "marker-relative pose while the marker is visible (not SLAM)".
  end
  return "3-DOF orientation only (no positional tracking, no SLAM)".
end

# Sensor.por — orientation-only sensor helpers (3-DOF, no position).
#
# These helpers work on raw accelerometer / gyroscope samples. They
# deliberately do NOT integrate position: double-integrating a phone
# accelerometer drifts metres in seconds, so XR never does that.
# The fused estimate lives in core/xr_sensor.c; this module covers the
# POORIA-side state (smoothing, tilt, shake, drift bookkeeping).

use Math.
use "XR".

# Roll/pitch from gravity alone. Returns [pitch, yaw, roll] with yaw
# always 0.0 (unobservable from gravity). Convention: level device
# reads (0, g, 0); pitch = atan2(-z, y), roll = atan2(x, y).
function tilt_from_gravity(accel as Vec3) as List[Num]
  let pitch as Num be Math.atan2(0.0 - accel.z, accel.y).
  let roll as Num be Math.atan2(accel.x, accel.y).
  return [pitch, 0.0, roll].
end

function gravity_orientation(accel as Vec3) as Quat
  let euler as List[Num] be tilt_from_gravity(accel).
  return XR.quat_from_euler(euler[0], euler[1], euler[2]).
end

# One gyro step: rotate the current orientation by rate * dt about the
# gyro axis (world frame). The caller owns drift bookkeeping.
function gyro_step(orientation as Quat, gyro_rad_s as Vec3, dt_seconds as Num) as Quat
  if dt_seconds <= 0.0 or dt_seconds > 0.25 then
    return orientation.
  end
  let mag as Num be XR.vec_len(gyro_rad_s).
  if mag < 0.000000001 then
    return orientation.
  end
  let delta as Quat be XR.quat_from_axis_angle(gyro_rad_s, mag * dt_seconds).
  return XR.quat_mul(delta, orientation).
end

# Exponential smoothing of a scalar sample. alpha in (0, 1]: 1 = no smoothing.
function smooth(prev as Num, sample as Num, alpha as Num) as Num
  let a as Num be Math.clamp(alpha, 0.01, 1.0).
  return prev + a * (sample - prev).
end

function smooth_vec(prev as Vec3, sample as Vec3, alpha as Num) as Vec3
  return XR.vec(smooth(prev.x, sample.x, alpha), smooth(prev.y, sample.y, alpha), smooth(prev.z, sample.z, alpha)).
end

function accel_magnitude(accel as Vec3) as Num
  return XR.vec_len(accel).
end

# True when the device is being shaken (magnitude well above gravity).
function is_shaking(accel as Vec3, threshold_m_s2 as Num) as Bool
  let threshold as Num be threshold_m_s2.
  if threshold <= 0.0 then
    set threshold to 19.6133.
  end
  return accel_magnitude(accel) > threshold.
end

# Yaw is unobservable from gravity and gyro-only yaw drifts. This returns
# the accumulated gyro rotation magnitude so hosts can warn / re-centre.
function drift_degrees(total_angle_rad as Num) as Num
  return total_angle_rad * 180.0 / Math.PI.
end

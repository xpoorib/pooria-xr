# Sensor module tests.
use Math.
use "../../modules/XR".
use "../../modules/Sensor".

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

let level as List[Num] be Sensor.tilt_from_gravity(XR.vec(0.0, 9.81, 0.0)).
check(near(level[0], 0.0, 0.000001) and near(level[2], 0.0, 0.000001), "level tilt").

let pitched as List[Num] be Sensor.tilt_from_gravity(XR.vec(0.0, 0.0, 9.81)).
check(near(pitched[0], -Math.PI / 2.0, 0.000001), "pitched tilt").

check(near(Sensor.smooth(0.0, 10.0, 0.5), 5.0, 0.000001), "smooth half").

let stepped as Quat be XR.quat_identity().
let steps as Int be 0.
while steps < 10 do
  set stepped to Sensor.gyro_step(stepped, XR.vec(0.0, Math.PI / 2.0, 0.0), 0.1).
  set steps to steps + 1.
end
check(near(stepped.y, Math.sin(Math.PI / 4.0), 0.00001), "gyro step 90 deg in 10 steps").

# Bad dt is rejected (returns input unchanged).
let same as Quat be Sensor.gyro_step(XR.quat_identity(), XR.vec(0.0, 1.0, 0.0), 1.0).
check(near(same.w, 1.0, 0.000001), "gyro bad dt rejected").

check(Sensor.is_shaking(XR.vec(0.0, 30.0, 0.0), 0.0), "shake detection").
check(not Sensor.is_shaking(XR.vec(0.0, 9.81, 0.0), 0.0), "no shake when level").

check(near(Sensor.drift_degrees(Math.PI), 180.0, 0.000001), "drift conversion").

if failures == 0 then
  print("ALL OK").
else
  print(to_text(failures) + " failures").
  raise "test failures".
end

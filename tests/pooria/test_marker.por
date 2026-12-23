# Marker module tests.
use Conversion.
use "../../modules/XR".
use "../../modules/Marker".

let failures as Int be 0.

function check(cond as Bool, label as Text) as Void
  if not cond then
    print("FAIL: " + label).
    set failures to failures + 1.
  end
end

function near(a as Num, b as Num, eps as Num) as Bool
  let d as Num be a - b.
  if d < 0.0 then
    set d to 0.0 - d.
  end
  return d <= eps.
end

let bits as List[Any] be Marker.pattern_from_id(42).
check(len(bits) == 25, "pattern length").
check(Marker.id_from_pattern(bits) == 42, "id roundtrip 42").
check(Marker.id_from_pattern(Marker.pattern_from_id(16777215)) == 16777215, "id roundtrip max").
check(Marker.id_from_pattern(Marker.pattern_from_id(0)) == 0, "id roundtrip 0").

# Corrupting the parity bit must be rejected.
let bad as List[Any] be bits.
set bad[24] to 1 - Conversion.expect_int(bad[24]).
check(Marker.id_from_pattern(bad) == -1, "parity rejection").
check(Marker.hamming(bits, bits) == 0, "hamming self").
check(Marker.hamming(bits, Marker.pattern_from_id(43)) >= 1, "hamming distinct").

let state as MarkerState be Marker.make_state(42).
set state to Marker.update(state, 42, 2, 2).
check(not state.locked, "not locked after one sighting").
set state to Marker.update(state, 42, 2, 2).
check(state.locked, "locked after two sightings").
set state to Marker.update(state, -1, 2, 2).
check(state.locked, "still locked after one miss").
set state to Marker.update(state, -1, 2, 2).
check(not state.locked, "unlocked after two misses").

# Affine pose estimate: marker centred, 40px wide, focal 100, size 0.1m
# -> distance = 100 * 0.1 / 40 = 0.25m.
let corners as List[Vec3] be [XR.vec(60.0, 40.0, 0.0), XR.vec(100.0, 40.0, 0.0), XR.vec(100.0, 80.0, 0.0), XR.vec(60.0, 80.0, 0.0)].
let pose as Pose be Marker.pose_from_corners(corners, 100.0, 80.0, 60.0, 0.1).
check(near(pose.z, 0.25, 0.0001), "pose estimate distance").
check(near(pose.x, 0.0, 0.0001) and near(pose.y, 0.0, 0.0001), "pose estimate centred").

if failures == 0 then
  print("ALL OK").
else
  print(to_text(failures) + " failures").
  raise "test failures".
end

# Marker.por — printed-marker logic for ARCore-independent marker AR.
#
# Marker format (identical to core/xr_marker.c): black border + 5x5 bit
# grid. Bits 0..23 encode a 24-bit id; bit 24 is an even-parity bit.
# This module decodes ids from a host-supplied bit grid and tracks the
# LOST -> SEEN -> LOCKED state machine. Corner sampling and homography
# pose live in the C core (core/xr_marker.c); pose_from_corners here is
# a documented affine ESTIMATE for game logic only.

use Math.
use Collections.
use "XR".

fix GRID as Int be 5.

# Bits for an id, row-major top-left first; last bit is even parity.
# (POORIA has no shift operators, so the place value doubles each step.)
function pattern_from_id(id as Int) as List[Any]
  let bits as List[Any] be [].
  let parity as Int be 0.
  let place as Int be 1.
  let i as Int be 0.
  while i < 24 do
    let bit as Int be (id / place) % 2.
    if bit != 0 then
      set parity to 1 - parity.
    end
    set bits to Collections.push(bits, bit).
    set place to place * 2.
    set i to i + 1.
  end
  set bits to Collections.push(bits, parity).
  return bits.
end

# Decode a 25-bit grid. Returns -1 when the parity check fails.
function id_from_pattern(bits as List[Any]) as Int
  if len(bits) != 25 then
    return -1.
  end
  let parity as Int be 0.
  let i as Int be 0.
  while i < 24 do
    if bits[i] != 0 then
      set parity to 1 - parity.
    end
    set i to i + 1.
  end
  if parity != bits[24] then
    return -1.
  end
  let id as Int be 0.
  let place as Int be 1.
  let j as Int be 0.
  while j < 24 do
    if bits[j] != 0 then
      set id to id + place.
    end
    set place to place * 2.
    set j to j + 1.
  end
  return id.
end

function hamming(a as List[Any], b as List[Any]) as Int
  let distance as Int be 0.
  let n as Int be Math.iabs(len(a) - len(b)).
  if n != 0 then
    return 999.
  end
  let i as Int be 0.
  while i < len(a) do
    if a[i] != b[i] then
      set distance to distance + 1.
    end
    set i to i + 1.
  end
  return distance.
end

# Tracking state for one marker id.
type MarkerState {
  id as Int,
  seen_count as Int,
  missed_count as Int,
  locked as Bool
}

function make_state(id as Int) as MarkerState
  return MarkerState { id: id, seen_count: 0, missed_count: 0, locked: false }.
end

# Feed one frame result: decoded id, or -1 when no marker was seen.
# Locks after `lock_after` consecutive sightings; unlocks after
# `unlock_after` consecutive misses. Returns the updated state.
function update(state as MarkerState, decoded_id as Int, lock_after as Int, unlock_after as Int) as MarkerState
  let next as MarkerState be state.
  if decoded_id == state.id then
    set next.seen_count to state.seen_count + 1.
    set next.missed_count to 0.
    if next.seen_count >= lock_after then
      set next.locked to true.
    end
  else
    set next.missed_count to state.missed_count + 1.
    set next.seen_count to 0.
    if next.missed_count >= unlock_after then
      set next.locked to false.
    end
  end
  return next.
end

# Affine pose ESTIMATE from four image corners (TL, TR, BR, BL in
# image coordinates, x right, y down). Position uses the centroid and
# the mean edge length with the camera focal length; yaw/pitch come
# from the top/left edge angles. The C core's homography pose is the
# accurate path — use this only for game rules that need "roughly
# where is it".
function pose_from_corners(corners as List[Vec3], focal_px as Num, image_center_x as Num, image_center_y as Num, marker_size_m as Num) as Pose
  let tl as Vec3 be corners[0].
  let tr as Vec3 be corners[1].
  let br as Vec3 be corners[2].
  let bl as Vec3 be corners[3].
  let cx as Num be (tl.x + tr.x + br.x + bl.x) / 4.0.
  let cy as Num be (tl.y + tr.y + br.y + bl.y) / 4.0.
  let top_len as Num be XR.vec_len(XR.vec_sub(tr, tl)).
  let left_len as Num be XR.vec_len(XR.vec_sub(bl, tl)).
  let pixel_size as Num be Math.max_num(top_len, left_len).
  let distance as Num be focal_px * marker_size_m / Math.max_num(pixel_size, 0.001).
  let x as Num be (cx - image_center_x) * distance / focal_px.
  let y as Num be 0.0 - (cy - image_center_y) * distance / focal_px.
  let yaw as Num be Math.atan2(0.0 - (tr.y - tl.y), tr.x - tl.x).
  let pitch as Num be Math.atan2(0.0 - (bl.x - tl.x), bl.y - tl.y).
  return XR.pose_with_euler(x, y, distance, pitch, yaw, 0.0).
end

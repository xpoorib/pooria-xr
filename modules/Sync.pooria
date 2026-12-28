# Sync.por — multiplayer pose synchronisation at the POORIA layer.
#
# Packets are plain Maps (JSON-serialisable via JSON.stringify). The
# Android host uses the fixed binary packet in core/xr_sync.c on the
# hot path; this module carries the same ordering/interpolation rules
# for POORIA game logic and for tests. Server-authoritative: a packet
# is accepted only when its sequence is newer (RFC 1982 serial
# comparison, wrap-around safe).

use Math.
use Conversion.
use Collections.
use "XR".

# Returns a packet Map. Pose fields are flattened (x, y, z, qw, qx, qy, qz).
function encode_pose(sequence as Int, session_id as Int, entity_id as Int, pose as Pose, scale as Num, timestamp_ms as Int) as Map[Any, Any]
  return {
    "type": "pose",
    "sequence": sequence,
    "session": session_id,
    "entity": entity_id,
    "x": pose.x,
    "y": pose.y,
    "z": pose.z,
    "qw": pose.qw,
    "qx": pose.qx,
    "qy": pose.qy,
    "qz": pose.qz,
    "scale": scale,
    "ts": timestamp_ms
  }.
end

function decode_pose(packet as Map[Any, Any]) as Pose
  return Pose {
    x: Conversion.expect_num(packet["x"]),
    y: Conversion.expect_num(packet["y"]),
    z: Conversion.expect_num(packet["z"]),
    qw: Conversion.expect_num(packet["qw"]),
    qx: Conversion.expect_num(packet["qx"]),
    qy: Conversion.expect_num(packet["qy"]),
    qz: Conversion.expect_num(packet["qz"])
  }.
end

function packet_sequence(packet as Map[Any, Any]) as Int
  return Conversion.expect_int(packet["sequence"]).
end

function packet_entity(packet as Map[Any, Any]) as Int
  return Conversion.expect_int(packet["entity"]).
end

# True when `incoming` is newer than `current` in the 32-bit sequence
# space (handles wrap-around: 0 is newer than 4294967295).
function is_newer(incoming as Int, current as Int) as Bool
  let diff as Int be incoming - current.
  if diff < 0 then
    set diff to diff + 4294967296.
  end
  return diff > 0 and diff < 2147483648.
end

function interpolate_pose(start_pose as Pose, end_pose as Pose, t as Num) as Pose
  return XR.pose_lerp(start_pose, end_pose, Math.clamp(t, 0.0, 1.0)).
end

# Apply a batch of packets to a Map entity -> [sequence, pose_map].
# Stale packets for an entity are dropped. Returns the updated state.
function apply_snapshot(state as Map[Any, Any], packets as List[Map[Any, Any]]) as Map[Any, Any]
  let next as Map[Any, Any] be state.
  for packet in packets do
    let entity as Int be packet_entity(packet).
    let seq as Int be packet_sequence(packet).
    if not Collections.has(next, entity) then
      set next[entity] to [seq, packet].
    else
      let current as List[Any] be Conversion.expect_list(next[entity]).
      if is_newer(seq, Conversion.expect_int(current[0])) then
        set next[entity] to [seq, packet].
      end
    end
  end
  return next.
end

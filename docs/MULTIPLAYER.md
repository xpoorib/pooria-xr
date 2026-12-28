# Multiplayer XR synchronisation

Status: **protocol implemented and tested; transport is the host's
choice**. The MVP ships no server.

## Protocol

- **C hot path** (`core/xr_sync.c`): 64-byte fixed packets —
  magic, sequence, session id, entity id, position, rotation,
  scale, timestamp, CRC-16. Corrupt packets fail the CRC check and
  are dropped.
- **POORIA layer** (`modules/Sync.pooria`): the same rules as JSON Maps
  for game logic and tests.

## Ordering rules

- **Server-authoritative.** Only newer sequence numbers are accepted
  (RFC 1982 serial-number comparison, wrap-around safe).
- **Stale packets are dropped** per entity, not per connection.
- **Interpolation** between the last two accepted poses uses
  position lerp + quaternion slerp (`xr_pose_lerp` /
  `Sync.interpolate_pose`). Render at 60 FPS, sync at 10–20 Hz.

## Transport

Any byte stream works: WebSocket, TCP, or UDP (with the sequence
number providing ordering). POORIA's `Net`/`HTTP` modules can carry
JSON packets for demos; production builds should use the binary
packet over WebSocket. The sync module is transport-agnostic by
design — it only encodes, validates, orders, and interpolates.

## Honesty note

No server, matchmaking, or anti-cheat ships in the MVP. The
examples are single-player. Sync packets contain entity poses only —
no images or device identifiers (see [PRIVACY.md](PRIVACY.md)).

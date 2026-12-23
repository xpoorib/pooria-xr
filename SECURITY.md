# Security

## Reporting

Please report security issues privately via GitHub Security Advisories
for this repository rather than opening a public issue.

## Threat model notes

- **Camera data**: frames are processed in memory on-device only;
  never stored or transmitted (see [docs/PRIVACY.md](docs/PRIVACY.md)).
- **Sync packets**: CRC-16 validated before use; sequence ordering
  prevents stale-packet replay within a session. Transport security
  (TLS) is the transport's responsibility.
- **Marker decoding**: parity-checked; malformed frames are rejected,
  never trusted. Marker ids are public identifiers, not secrets.
- **Dependencies**: the Android host has zero third-party
  dependencies. The POORIA compiler is fetched at a pinned commit.

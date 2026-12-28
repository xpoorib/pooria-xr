# Privacy

POORIA XR is designed so that camera use is local, visible, and
revocable.

## Principles

1. **On-device only.** Camera frames are processed in memory for the
   live preview and marker scanning. Frames are never written to
   disk, never uploaded, and never shared. The only network
   permission is present for future multiplayer sync; the MVP makes
   no network calls.
2. **Runtime permission, on demand.** `CAMERA` is requested only when a
   camera mode starts. Denial leaves VR and sensor modes fully
   usable.
3. **Visible and pausable.** The camera is a `TextureView` the user
   can see, and the **Pause camera** button stops the capture session
   immediately. Pausing also disables marker scanning.
4. **No identifiers.** The app collects no analytics, no location
   (GPS is not requested), and no advertising IDs. `allowBackup` is
   disabled in the manifest.
5. **Minimal sensors.** Only accelerometer, gyroscope, and the fused
   rotation vector are read, and only while the app is in the
   foreground. No microphone, no contacts, no storage permissions.

## What leaves the device

Nothing in the MVP. Multiplayer sync (`modules/Sync.pooria`,
`core/xr_sync.c`) moves pose packets over a transport the developer
chooses; those packets contain entity poses and timestamps only —
no images, no device identifiers.

## Play Store / Myket notes

- Declare `CAMERA` with the reason "live AR preview and on-device
  marker detection". Trim `INTERNET` before publishing if the build
  does not use it.
- Ship a privacy policy URL if any future build adds sync or
  persistence. The MVP needs none beyond this document.

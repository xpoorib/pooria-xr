/* xr_marker.h — ARCore-independent, printed-marker tracking.
 *
 * Marker format: a black square border around a 5x5 bit grid. Bits 0..23
 * encode a 24-bit marker id (row-major, top-left first); bit 24 is an even
 * parity bit over bits 0..23. A white cell reads as 1, a black cell as 0.
 * Any detection that fails border validation or parity is rejected — the
 * caller must treat "no marker" as a normal state, never as a crash.
 *
 * Corners are image coordinates (x right, y down), order TL, TR, BR, BL.
 * Pose estimation is a planar homography decomposition; it assumes the
 * marker is planar and roughly fronto-parallel enough for the corner
 * refinement to hold. It is NOT SLAM and NOT general 6-DOF tracking:
 * pose is only valid while the marker is visible.
 */
#ifndef XR_MARKER_H
#define XR_MARKER_H

#include "xr_math.h"

#define XR_MARKER_CELLS 5
#define XR_MARKER_BITS (XR_MARKER_CELLS * XR_MARKER_CELLS)

typedef struct {
    int id;
    XrPose pose;        /* marker pose in camera space */
    float confidence;   /* 0..1: border strength + parity margin */
} XrMarkerDetection;

void xr_marker_pattern_from_id(unsigned int id, unsigned char out_bits[XR_MARKER_BITS]);
int  xr_marker_id_from_pattern(const unsigned char bits[XR_MARKER_BITS], unsigned int *out_id);

/* Sample the 5x5 grid from an 8-bit grayscale image given quad corners.
 * Returns 1 on success. White (>=128) -> 1, black -> 0. */
int xr_marker_sample_grid(const unsigned char *gray, int width, int height,
                          const XrVec3 corners[4], unsigned char out_bits[XR_MARKER_BITS]);
int xr_marker_validate_border(const unsigned char *gray, int width, int height,
                              const XrVec3 corners[4]);

/* Solve the planar homography for a marker of the given physical size
 * (metres) from image corners to marker-plane coordinates and decompose
 * it into a camera-space pose. Returns 1 on success. */
int xr_marker_pose(const XrVec3 corners[4], float fx, float fy, float cx, float cy,
                   float marker_size_m, XrPose *out_pose);

/* Full scan of a grayscale frame. Returns 1 when a valid marker was found. */
int xr_marker_scan(const unsigned char *gray, int width, int height,
                   float fx, float fy, float cx, float cy,
                   float marker_size_m, XrMarkerDetection *out);

#endif

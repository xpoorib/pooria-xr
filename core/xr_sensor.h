/* xr_sensor.h — orientation-only (3-DOF) sensor fusion.
 *
 * HONESTY CONTRACT (see docs/TRACKING.md): accelerometer + gyroscope +
 * rotation-vector sensors give ORIENTATION ONLY. They do not provide
 * positional (6-DOF) tracking, drift-free world anchoring, or SLAM.
 * Gyro integration drifts; the accelerometer only corrects roll/pitch
 * (gravity direction) and must never be trusted for yaw. Position is
 * always the caller-supplied anchor / fixed origin in this module.
 */
#ifndef XR_SENSOR_H
#define XR_SENSOR_H

#include "xr_math.h"

typedef struct {
    XrQuat orientation;      /* current estimate, device frame */
    float gyro_bias[3];     /* estimated bias, rad/s (zero-order; updated by caller policy) */
    float drift_degrees;     /* accumulated gyro-only rotation since last absolute reset */
    int initialized;
} XrSensorState;

typedef struct {
    float gain;              /* complementary-filter weight for gyro (0..1, ~0.98 typical) */
    float accel_deadband;   /* ignore accel correction if |a| deviates this much from g */
    float smoothing;        /* EMA alpha for gyro samples, 1.0 = no smoothing */
} XrSensorConfig;

void xr_sensor_init(XrSensorState *state, const XrSensorConfig *config);
void xr_sensor_reset_orientation(XrSensorState *state, XrQuat absolute);
void xr_sensor_update(XrSensorState *state, const XrSensorConfig *config,
                      XrVec3 accel_m_s2, XrVec3 gyro_rad_s, float dt_seconds);
void xr_sensor_set_rotation_vector(XrSensorState *state, float x, float y, float z, float w);
XrQuat xr_sensor_orientation(const XrSensorState *state);
/* Orientation implied by gravity alone (level = identity-ish). Roll/pitch only. */
XrQuat xr_sensor_orientation_from_gravity(XrVec3 accel_m_s2);
float xr_sensor_accel_magnitude(XrVec3 accel_m_s2);
int xr_sensor_is_shaking(XrVec3 accel_m_s2, float threshold_m_s2);

#endif

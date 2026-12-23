#include "xr_sensor.h"

#define G_M_S2 9.80665f

void xr_sensor_init(XrSensorState *state, const XrSensorConfig *config) {
    (void)config;
    state->orientation = xr_quat_identity();
    state->gyro_bias[0] = state->gyro_bias[1] = state->gyro_bias[2] = 0.0f;
    state->drift_degrees = 0.0f;
    state->initialized = 1;
}

void xr_sensor_reset_orientation(XrSensorState *state, XrQuat absolute) {
    state->orientation = xr_quat_normalize(absolute);
    state->drift_degrees = 0.0f;
    state->initialized = 1;
}

void xr_sensor_set_rotation_vector(XrSensorState *state, float x, float y, float z, float w) {
    /* Android TYPE_ROTATION_VECTOR: xyzw with w possibly negative in some
     * drivers; normalising + taking the shortest arc keeps this safe. */
    XrQuat q = { x, y, z, w };
    state->orientation = xr_quat_normalize(q);
    state->drift_degrees = 0.0f;
    state->initialized = 1;
}

XrQuat xr_sensor_orientation(const XrSensorState *state) { return state->orientation; }

XrQuat xr_sensor_orientation_from_gravity(XrVec3 accel_m_s2) {
    /* Roll/pitch only: rotate -Y (device up when level) to the gravity
     * direction. Yaw is unobservable from gravity and is left at zero. */
    float len = xr_vec3_len(accel_m_s2);
    if (len < 1e-6f) return xr_quat_identity();
    XrVec3 up = xr_vec3(0.0f, 1.0f, 0.0f);
    XrVec3 gravity_dir = xr_vec3_scale(accel_m_s2, 1.0f / len);
    XrVec3 axis = xr_vec3_cross(up, gravity_dir);
    float axis_len = xr_vec3_len(axis);
    if (axis_len < 1e-6f) {
        /* Parallel: either level (identity) or upside down (180 deg about X). */
        if (gravity_dir.y > 0.0f) return xr_quat_identity();
        return xr_quat_from_axis_angle(xr_vec3(1, 0, 0), M_PI);
    }
    float angle = acosf(fmaxf(-1.0f, fminf(1.0f, xr_vec3_dot(up, gravity_dir))));
    return xr_quat_from_axis_angle(xr_vec3_scale(axis, 1.0f / axis_len), angle);
}

void xr_sensor_update(XrSensorState *state, const XrSensorConfig *config,
                      XrVec3 accel_m_s2, XrVec3 gyro_rad_s, float dt_seconds) {
    if (!state->initialized || dt_seconds <= 0.0f || dt_seconds > 0.25f) return;
    float gain = (config && config->gain > 0.0f && config->gain <= 1.0f) ? config->gain : 0.98f;
    float smooth = (config && config->smoothing > 0.0f && config->smoothing <= 1.0f) ? config->smoothing : 1.0f;
    XrVec3 gyro = xr_vec3(gyro_rad_s.x * smooth, gyro_rad_s.y * smooth, gyro_rad_s.z * smooth);
    gyro.x -= state->gyro_bias[0];
    gyro.y -= state->gyro_bias[1];
    gyro.z -= state->gyro_bias[2];

    XrVec3 axis = xr_vec3_norm(gyro);
    float mag = xr_vec3_len(gyro);
    XrQuat predicted = state->orientation;
    if (mag > 1e-9f) predicted = xr_quat_mul(xr_quat_from_axis_angle(axis, mag * dt_seconds), state->orientation);
    state->drift_degrees += mag * dt_seconds * (180.0f / (float)M_PI);

    /* Accelerometer correction (roll/pitch only). Skipped when the sample
     * is not close to 1g — linear acceleration would corrupt the tilt.
     * The correction rotates the predicted orientation about the
     * HORIZONTAL axis perpendicular to gravity, so yaw (unobservable
     * from gravity) is never damped by the filter. */
    float deadband = (config && config->accel_deadband > 0.0f) ? config->accel_deadband : 0.15f;
    float a_mag = xr_vec3_len(accel_m_s2);
    float deviation = a_mag > 0.0f ? fabsf(a_mag / G_M_S2 - 1.0f) : 1.0f;
    if (deviation <= deadband && a_mag > 1e-6f) {
        XrVec3 world_up = xr_vec3(0.0f, 1.0f, 0.0f);
        /* Measured "up" expressed in the world frame via the prediction. */
        XrVec3 measured_world = xr_quat_rotate(predicted, xr_vec3_scale(accel_m_s2, 1.0f / a_mag));
        XrVec3 axis = xr_vec3_cross(world_up, measured_world);
        float axis_len = xr_vec3_len(axis);
        if (axis_len > 1e-6f) {
            float angle = acosf(fmaxf(-1.0f, fminf(1.0f, xr_vec3_dot(world_up, measured_world))));
            float corrected_angle = angle * (1.0f - gain);
            XrQuat correction = xr_quat_from_axis_angle(xr_vec3_scale(axis, 1.0f / axis_len), corrected_angle);
            state->orientation = xr_quat_mul(correction, predicted);
        } else {
            state->orientation = predicted;
        }
    } else {
        state->orientation = predicted;
    }
    state->orientation = xr_quat_normalize(state->orientation);
}

float xr_sensor_accel_magnitude(XrVec3 accel_m_s2) { return xr_vec3_len(accel_m_s2); }

int xr_sensor_is_shaking(XrVec3 accel_m_s2, float threshold_m_s2) {
    if (threshold_m_s2 <= 0.0f) threshold_m_s2 = 2.0f * G_M_S2;
    return xr_vec3_len(accel_m_s2) > threshold_m_s2;
}

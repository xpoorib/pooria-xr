#include "xr_math.h"

XrVec3 xr_vec3(float x, float y, float z) { XrVec3 v = { x, y, z }; return v; }
XrVec3 xr_vec3_add(XrVec3 a, XrVec3 b) { return xr_vec3(a.x + b.x, a.y + b.y, a.z + b.z); }
XrVec3 xr_vec3_sub(XrVec3 a, XrVec3 b) { return xr_vec3(a.x - b.x, a.y - b.y, a.z - b.z); }
XrVec3 xr_vec3_scale(XrVec3 a, float s) { return xr_vec3(a.x * s, a.y * s, a.z * s); }
XrVec3 xr_vec3_lerp(XrVec3 a, XrVec3 b, float t) { return xr_vec3_add(a, xr_vec3_scale(xr_vec3_sub(b, a), t)); }
float xr_vec3_dot(XrVec3 a, XrVec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
XrVec3 xr_vec3_cross(XrVec3 a, XrVec3 b) {
    return xr_vec3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
float xr_vec3_len(XrVec3 a) { return sqrtf(xr_vec3_dot(a, a)); }
XrVec3 xr_vec3_norm(XrVec3 a) {
    float l = xr_vec3_len(a);
    if (l < 1e-12f) return xr_vec3(0.0f, 0.0f, 0.0f);
    return xr_vec3_scale(a, 1.0f / l);
}

XrQuat xr_quat_identity(void) { XrQuat q = { 0.0f, 0.0f, 0.0f, 1.0f }; return q; }
XrQuat xr_quat_normalize(XrQuat q) {
    float l = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (l < 1e-12f) return xr_quat_identity();
    XrQuat r = { q.x / l, q.y / l, q.z / l, q.w / l };
    return r;
}
XrQuat xr_quat_from_axis_angle(XrVec3 axis, float radians) {
    XrVec3 a = xr_vec3_norm(axis);
    float half = 0.5f * radians, s = sinf(half);
    XrQuat q = { a.x * s, a.y * s, a.z * s, cosf(half) };
    return q;
}
XrQuat xr_quat_mul(XrQuat a, XrQuat b) {
    XrQuat r;
    r.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
    r.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
    r.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
    r.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
    return r;
}
XrQuat xr_quat_conjugate(XrQuat q) { XrQuat r = { -q.x, -q.y, -q.z, q.w }; return r; }
XrVec3 xr_quat_rotate(XrQuat q, XrVec3 v) {
    XrVec3 u = xr_vec3(q.x, q.y, q.z);
    XrVec3 t = xr_vec3_cross(u, v);
    return xr_vec3_add(v, xr_vec3_scale(xr_vec3_add(xr_vec3_scale(t, q.w), xr_vec3_cross(u, t)), 2.0f));
}
XrQuat xr_quat_slerp(XrQuat a, XrQuat b, float t) {
    float dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    XrQuat bb = b;
    if (dot < 0.0f) { dot = -dot; bb.x = -b.x; bb.y = -b.y; bb.z = -b.z; bb.w = -b.w; }
    if (dot > 0.9995f) {
        XrQuat r = { a.x + t * (bb.x - a.x), a.y + t * (bb.y - a.y),
                     a.z + t * (bb.z - a.z), a.w + t * (bb.w - a.w) };
        return xr_quat_normalize(r);
    }
    float theta = acosf(dot > 1.0f ? 1.0f : dot);
    float s = sinf(theta);
    float wa = sinf((1.0f - t) * theta) / s;
    float wb = sinf(t * theta) / s;
    XrQuat r = { wa * a.x + wb * bb.x, wa * a.y + wb * bb.y,
                 wa * a.z + wb * bb.z, wa * a.w + wb * bb.w };
    return r;
}
XrQuat xr_quat_from_euler(float pitch, float yaw, float roll) {
    XrQuat qx = xr_quat_from_axis_angle(xr_vec3(1, 0, 0), pitch);
    XrQuat qy = xr_quat_from_axis_angle(xr_vec3(0, 1, 0), yaw);
    XrQuat qz = xr_quat_from_axis_angle(xr_vec3(0, 0, 1), roll);
    return xr_quat_mul(qy, xr_quat_mul(qx, qz));
}
void xr_quat_to_euler(XrQuat q, float *pitch, float *yaw, float *roll) {
    q = xr_quat_normalize(q);
    float sin_pitch = 2.0f * (q.w * q.x - q.y * q.z);
    if (sin_pitch > 1.0f) sin_pitch = 1.0f;
    if (sin_pitch < -1.0f) sin_pitch = -1.0f;
    *pitch = asinf(sin_pitch);
    *yaw = atan2f(2.0f * (q.y * q.w + q.x * q.z), 1.0f - 2.0f * (q.x * q.x + q.y * q.y));
    *roll = atan2f(2.0f * (q.x * q.y + q.z * q.w), 1.0f - 2.0f * (q.x * q.x + q.z * q.z));
}
XrQuat xr_quat_look_at(XrVec3 from, XrVec3 to, XrVec3 up) {
    XrVec3 fwd = xr_vec3_norm(xr_vec3_sub(to, from));
    if (xr_vec3_len(fwd) < 1e-12f) return xr_quat_identity();
    XrVec3 right = xr_vec3_norm(xr_vec3_cross(fwd, up));
    if (xr_vec3_len(right) < 1e-12f) right = xr_vec3(1, 0, 0);
    XrVec3 true_up = xr_vec3_cross(right, fwd);
    /* Rotation matrix with columns (right, up, -fwd) -> quaternion. */
    float m[9] = { right.x, true_up.x, -fwd.x,
                   right.y, true_up.y, -fwd.y,
                   right.z, true_up.z, -fwd.z };
    float tr = m[0] + m[4] + m[8];
    XrQuat q;
    if (tr > 0.0f) {
        float s = sqrtf(tr + 1.0f) * 2.0f;
        q.w = 0.25f * s; q.x = (m[7] - m[5]) / s; q.y = (m[2] - m[6]) / s; q.z = (m[3] - m[1]) / s;
    } else if (m[0] > m[4] && m[0] > m[8]) {
        float s = sqrtf(1.0f + m[0] - m[4] - m[8]) * 2.0f;
        q.w = (m[7] - m[5]) / s; q.x = 0.25f * s; q.y = (m[1] + m[3]) / s; q.z = (m[2] + m[6]) / s;
    } else if (m[4] > m[8]) {
        float s = sqrtf(1.0f + m[4] - m[0] - m[8]) * 2.0f;
        q.w = (m[2] - m[6]) / s; q.x = (m[1] + m[3]) / s; q.y = 0.25f * s; q.z = (m[5] + m[7]) / s;
    } else {
        float s = sqrtf(1.0f + m[8] - m[0] - m[4]) * 2.0f;
        q.w = (m[3] - m[1]) / s; q.x = (m[2] + m[6]) / s; q.y = (m[5] + m[7]) / s; q.z = 0.25f * s;
    }
    return xr_quat_normalize(q);
}

XrMat4 xr_mat4_identity(void) {
    XrMat4 m; for (int i = 0; i < 16; i++) m.m[i] = 0.0f; m.m[0] = m.m[5] = m.m[10] = m.m[15] = 1.0f; return m;
}
XrMat4 xr_mat4_perspective(float fov_y, float aspect, float near_p, float far_p) {
    XrMat4 m; for (int i = 0; i < 16; i++) m.m[i] = 0.0f;
    float f = 1.0f / tanf(fov_y * 0.5f);
    m.m[0] = f / aspect; m.m[5] = f;
    m.m[10] = (far_p + near_p) / (near_p - far_p);
    m.m[11] = -1.0f;
    m.m[14] = (2.0f * far_p * near_p) / (near_p - far_p);
    return m;
}
XrMat4 xr_mat4_off_axis(float left, float right, float bottom, float top, float near_p, float far_p) {
    XrMat4 m; for (int i = 0; i < 16; i++) m.m[i] = 0.0f;
    float w = right - left, h = top - bottom;
    m.m[0] = 2.0f * near_p / w; m.m[5] = 2.0f * near_p / h;
    m.m[8] = (right + left) / w; m.m[9] = (top + bottom) / h;
    m.m[10] = (far_p + near_p) / (near_p - far_p); m.m[11] = -1.0f;
    m.m[14] = (2.0f * far_p * near_p) / (near_p - far_p);
    return m;
}
XrMat4 xr_mat4_mul(XrMat4 a, XrMat4 b) {
    XrMat4 r; for (int i = 0; i < 16; i++) r.m[i] = 0.0f;
    for (int col = 0; col < 4; col++)
        for (int row = 0; row < 4; row++) {
            float s = 0.0f;
            for (int k = 0; k < 4; k++) s += a.m[k * 4 + row] * b.m[col * 4 + k];
            r.m[col * 4 + row] = s;
        }
    return r;
}
XrMat4 xr_mat4_from_pose(XrPose pose) {
    /* View matrix: inverse of (pos, rot) rigid transform. */
    XrQuat inv = xr_quat_conjugate(xr_quat_normalize(pose.rot));
    XrVec3 x = xr_quat_rotate(inv, xr_vec3(1, 0, 0));
    XrVec3 y = xr_quat_rotate(inv, xr_vec3(0, 1, 0));
    XrVec3 z = xr_quat_rotate(inv, xr_vec3(0, 0, 1));
    XrMat4 m = xr_mat4_identity();
    m.m[0] = x.x; m.m[1] = y.x; m.m[2] = z.x;
    m.m[4] = x.y; m.m[5] = y.y; m.m[6] = z.y;
    m.m[8] = x.z; m.m[9] = y.z; m.m[10] = z.z;
    m.m[12] = -(x.x * pose.pos.x + x.y * pose.pos.y + x.z * pose.pos.z);
    m.m[13] = -(y.x * pose.pos.x + y.y * pose.pos.y + y.z * pose.pos.z);
    m.m[14] = -(z.x * pose.pos.x + z.y * pose.pos.y + z.z * pose.pos.z);
    return m;
}
XrPose xr_pose_identity(void) { XrPose p; p.pos = xr_vec3(0, 0, 0); p.rot = xr_quat_identity(); return p; }
XrPose xr_pose_lerp(XrPose a, XrPose b, float t) {
    XrPose r; r.pos = xr_vec3_lerp(a.pos, b.pos, t); r.rot = xr_quat_slerp(a.rot, b.rot, t); return r;
}
XrVec3 xr_pose_forward(XrPose p) { return xr_quat_rotate(p.rot, xr_vec3(0, 0, -1)); }
XrVec3 xr_pose_right(XrPose p) { return xr_quat_rotate(p.rot, xr_vec3(1, 0, 0)); }
XrVec3 xr_pose_up(XrPose p) { return xr_quat_rotate(p.rot, xr_vec3(0, 1, 0)); }

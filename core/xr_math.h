/* xr_math.h — minimal, dependency-free 3D math for POORIA XR.
 *
 * Conventions: right-handed coordinates, Y up, quaternion (x, y, z, w),
 * column-major 4x4 matrices (m[col*4 + row]). Angles in radians unless a
 * name says otherwise. All functions are pure except where noted.
 *
 * This is the shared math layer used by the Android host (via JNI) and by
 * the POORIA modules (re-implemented in .pooria and cross-checked against the
 * C tests). It deliberately has no rendering, camera, or OS dependencies.
 */
#ifndef XR_MATH_H
#define XR_MATH_H

#include <math.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct { float x, y, z; } XrVec3;
typedef struct { float x, y, z, w; } XrQuat;
typedef struct { float m[16]; } XrMat4; /* column-major */
typedef struct { XrVec3 pos; XrQuat rot; } XrPose;

XrVec3 xr_vec3(float x, float y, float z);
XrVec3 xr_vec3_add(XrVec3 a, XrVec3 b);
XrVec3 xr_vec3_sub(XrVec3 a, XrVec3 b);
XrVec3 xr_vec3_scale(XrVec3 a, float s);
XrVec3 xr_vec3_lerp(XrVec3 a, XrVec3 b, float t);
float  xr_vec3_dot(XrVec3 a, XrVec3 b);
XrVec3 xr_vec3_cross(XrVec3 a, XrVec3 b);
float  xr_vec3_len(XrVec3 a);
XrVec3 xr_vec3_norm(XrVec3 a);

XrQuat xr_quat_identity(void);
XrQuat xr_quat_normalize(XrQuat q);
XrQuat xr_quat_from_axis_angle(XrVec3 axis, float radians);
XrQuat xr_quat_mul(XrQuat a, XrQuat b); /* apply b first, then a */
XrQuat xr_quat_conjugate(XrQuat q);
XrVec3 xr_quat_rotate(XrQuat q, XrVec3 v);
XrQuat xr_quat_slerp(XrQuat a, XrQuat b, float t);
XrQuat xr_quat_from_euler(float pitch, float yaw, float roll); /* P then Y then R (YXZ) */
void   xr_quat_to_euler(XrQuat q, float *pitch, float *yaw, float *roll);
XrQuat xr_quat_look_at(XrVec3 from, XrVec3 to, XrVec3 up);

XrMat4 xr_mat4_identity(void);
XrMat4 xr_mat4_perspective(float fov_y_radians, float aspect, float near_plane, float far_plane);
XrMat4 xr_mat4_off_axis(float left, float right, float bottom, float top, float near_plane, float far_plane);
XrMat4 xr_mat4_from_pose(XrPose pose);   /* world -> local (inverse rigid) */
XrMat4 xr_mat4_mul(XrMat4 a, XrMat4 b);
XrPose xr_pose_identity(void);
XrPose xr_pose_lerp(XrPose a, XrPose b, float t); /* pos lerp + quat slerp */
XrVec3 xr_pose_forward(XrPose pose);   /* -Z in world space */
XrVec3 xr_pose_right(XrPose pose);     /* +X in world space */
XrVec3 xr_pose_up(XrPose pose);        /* +Y in world space */

#ifdef __cplusplus
}
#endif
#endif

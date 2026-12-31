/* POORIA XR core tests. Run: make -C core test. No dependencies. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "xr_math.h"
#include "xr_sensor.h"
#include "xr_ray.h"
#include "xr_marker.h"
#include "xr_capability.h"
#include "xr_vr.h"
#include "xr_sync.h"
#include "xr_scene.h"
#include "xr_backend.h"

static int failures = 0;
static int checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define NEAR(a, b, eps) (fabsf((a) - (b)) <= (eps))
#define NEAR_V(a, b, eps) (NEAR((a).x, (b).x, eps) && NEAR((a).y, (b).y, eps) && NEAR((a).z, (b).z, eps))
static int quat_same_sign(XrQuat a, XrQuat b, float eps) {
    float d = fabsf(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w);
    return fabsf(d - 1.0f) <= eps;
}
#define NEAR_Q(a, b, eps) quat_same_sign((a), (b), (eps))

static void test_math(void) {
    XrVec3 v = xr_vec3_norm(xr_vec3(3, 4, 0));
    CHECK(NEAR(xr_vec3_len(v), 1.0f, 1e-6f));
    CHECK(NEAR_V(xr_vec3_cross(xr_vec3(1, 0, 0), xr_vec3(0, 1, 0)), xr_vec3(0, 0, 1), 1e-6f));
    XrQuat q = xr_quat_from_axis_angle(xr_vec3(0, 1, 0), M_PI / 2.0f);
    CHECK(NEAR_V(xr_quat_rotate(q, xr_vec3(0, 0, -1)), xr_vec3(-1, 0, 0), 1e-5f));
    XrQuat mid = xr_quat_slerp(xr_quat_identity(), xr_quat_from_axis_angle(xr_vec3(0, 1, 0), M_PI / 2.0f), 0.5f);
    /* 45 degrees about Y: forward should tilt toward -X. */
    CHECK(NEAR_V(xr_quat_rotate(mid, xr_vec3(0, 0, -1)),
                 xr_vec3(-0.70710678f, 0.0f, -0.70710678f), 1e-4f));
    float p, y, r;
    xr_quat_to_euler(xr_quat_from_euler(0.3f, -0.7f, 0.1f), &p, &y, &r);
    CHECK(NEAR(p, 0.3f, 1e-5f) && NEAR(y, -0.7f, 1e-5f) && NEAR(r, 0.1f, 1e-5f));
    XrQuat look = xr_quat_look_at(xr_vec3(0, 0, 0), xr_vec3(1, 0, 0), xr_vec3(0, 1, 0));
    CHECK(NEAR_V(xr_quat_rotate(look, xr_vec3(0, 0, -1)), xr_vec3(1, 0, 0), 1e-5f));
    XrPose pl = xr_pose_lerp(xr_pose_identity(), (XrPose){ xr_vec3(2, 0, 0), xr_quat_identity() }, 0.25f);
    CHECK(NEAR(pl.pos.x, 0.5f, 1e-6f));
    XrMat4 view = xr_mat4_from_pose((XrPose){ xr_vec3(1, 0, 0), xr_quat_identity() });
    CHECK(NEAR(view.m[12], -1.0f, 1e-6f));
    { XrQuat qn = xr_quat_normalize((XrQuat){ 2.0f, 0.0f, 0.0f, 0.0f });
      CHECK(NEAR(qn.x, 1.0f, 1e-6f) && NEAR(qn.w, 0.0f, 1e-6f)); }
}

static void test_sensor(void) {
    XrSensorState st;
    XrSensorConfig cfg = { 0.98f, 0.15f, 1.0f };
    xr_sensor_init(&st, &cfg);
    /* Level device: gravity-only orientation is identity. */
    XrQuat q = xr_sensor_orientation_from_gravity(xr_vec3(0, 9.81f, 0));
    CHECK(NEAR_Q(q, xr_quat_identity(), 1e-5f));
    /* Pitch 90 deg (gravity along +Z). */
    q = xr_sensor_orientation_from_gravity(xr_vec3(0, 0, 9.81f));
    CHECK(NEAR(xr_vec3_len(xr_quat_rotate(q, xr_vec3(0, 1, 0))), 1.0f, 1e-5f));
    /* Gyro-only integration: 90 deg/s for 1 s about Y. */
    xr_sensor_init(&st, &cfg);
    for (int i = 0; i < 100; i++)
        xr_sensor_update(&st, &cfg, xr_vec3(0, 9.81f, 0), xr_vec3(0, M_PI / 2.0f, 0), 0.01f);
    XrVec3 fwd = xr_quat_rotate(xr_sensor_orientation(&st), xr_vec3(0, 0, -1));
    CHECK(NEAR_V(fwd, xr_vec3(-1, 0, 0), 1e-3f));
    CHECK(st.drift_degrees > 80.0f && st.drift_degrees < 100.0f);
    /* Bad dt rejected, state unchanged. */
    XrQuat before = xr_sensor_orientation(&st);
    xr_sensor_update(&st, &cfg, xr_vec3(0, 9.81f, 0), xr_vec3(0, 1, 0), 1.0f);
    CHECK(NEAR_Q(xr_sensor_orientation(&st), before, 1e-6f));
    /* Rotation-vector set normalises. */
    xr_sensor_set_rotation_vector(&st, 0, 0, 0, 2.0f);
    CHECK(NEAR_Q(xr_sensor_orientation(&st), xr_quat_identity(), 1e-6f));
    CHECK(xr_sensor_is_shaking(xr_vec3(0, 30, 0), 0) == 1);
    CHECK(xr_sensor_is_shaking(xr_vec3(0, 9.81f, 0), 0) == 0);
}

static void test_ray(void) {
    XrRay ray = xr_ray_make(xr_vec3(0, 0, 0), xr_vec3(0, 0, -1));
    XrHit h = xr_ray_sphere(ray, xr_vec3(0, 0, -5), 1.0f);
    CHECK(h.hit && NEAR(h.t, 4.0f, 1e-5f));
    CHECK(!xr_ray_sphere(ray, xr_vec3(3, 0, -5), 1.0f).hit);
    h = xr_ray_plane(ray, xr_vec3(0, 0, -3), xr_vec3(0, 0, 1));
    CHECK(h.hit && NEAR(h.t, 3.0f, 1e-5f));
    h = xr_ray_aabb(ray, xr_vec3(-1, -1, -6), xr_vec3(1, 1, -4));
    CHECK(h.hit && NEAR(h.t, 4.0f, 1e-5f));
    h = xr_ray_triangle(ray, xr_vec3(-1, -1, -5), xr_vec3(1, -1, -5), xr_vec3(0, 1, -5));
    CHECK(h.hit && NEAR(h.t, 5.0f, 1e-5f));
    /* Double-sided by design (MVP): reversed winding still hits. */
    CHECK(xr_ray_triangle(ray, xr_vec3(1, -1, -5), xr_vec3(-1, -1, -5), xr_vec3(0, 1, -5)).hit);
    XrHit hits[2]; hits[0] = xr_ray_sphere(ray, xr_vec3(0, 0, -9), 1.0f);
    hits[1] = xr_ray_sphere(ray, xr_vec3(0, 0, -5), 1.0f);
    CHECK(xr_ray_nearest(hits, 2).t == 4.0f);
}

static void test_marker_template(void) {
    unsigned char bits[XR_MARKER_BITS], back[XR_MARKER_BITS];
    unsigned int id = 0;
    xr_marker_pattern_from_id(0x123456u, bits);
    CHECK(xr_marker_id_from_pattern(bits, &id) && id == 0x123456u);
    /* Flip the parity bit: must reject. */
    memcpy(back, bits, sizeof(bits)); back[24] ^= 1;
    CHECK(!xr_marker_id_from_pattern(back, &id));
    xr_marker_pattern_from_id(0, bits);
    CHECK(xr_marker_id_from_pattern(bits, &id) && id == 0);
    xr_marker_pattern_from_id(16777215u, bits);
    CHECK(xr_marker_id_from_pattern(bits, &id) && id == 16777215u);
}

/* Render a marker into a grayscale buffer with an affine transform
 * (rotation + uniform scale + translation). Marker space: x in [-1,1],
 * y in [-1,1] with y up; border occupies |x|>0.85 or |y|>0.85. */
static void render_marker(unsigned char *img, int w, int h, unsigned int id,
                          float cx, float cy, float size_px, float angle_rad) {
    unsigned char bits[XR_MARKER_BITS];
    xr_marker_pattern_from_id(id, bits);
    float ca = cosf(angle_rad), sa = sinf(angle_rad);
    float s = 2.0f / size_px;
    for (int py = 0; py < h; py++)
        for (int px = 0; px < w; px++) {
            float dx = (px - cx) * s, dy = (py - cy) * s;
            /* Marker coords: mx right, my up (row 0 at my=+1). The image
             * offset for (mx, my) is R(angle) * (mx, -my), so the inverse
             * used here is mx = ca*dx + sa*dy, my = sa*dx - ca*dy. */
            float mx = ca * dx + sa * dy;
            float my = sa * dx - ca * dy;
            if (fabsf(mx) > 1.0f || fabsf(my) > 1.0f) continue;
            int dark;
            if (fabsf(mx) > 0.85f || fabsf(my) > 0.85f) dark = 1;
            else {
                int col = (int)((mx + 1.0f) / 2.0f * 5.0f);
                int row = (int)((1.0f - my) / 2.0f * 5.0f);
                if (col > 4) col = 4;
                if (row > 4) row = 4;
                dark = !bits[row * 5 + col];
            }
            img[py * w + px] = dark ? 0 : 255;
        }
}

static void test_marker_scan(void) {
    const int W = 160, H = 120;
    unsigned char *img = (unsigned char *)malloc((size_t)W * H);
    memset(img, 255, (size_t)W * H);
    render_marker(img, W, H, 0xABCDEFu, 80, 60, 80.0f, 0.0f);
    XrMarkerDetection det;
    int ok = xr_marker_scan(img, W, H, 300.0f, 300.0f, 80.0f, 60.0f, 0.1f, &det);
    CHECK(ok);
    if (ok) CHECK(det.id == (int)0xABCDEF);
    /* Rotated 20 degrees. */
    memset(img, 255, (size_t)W * H);
    render_marker(img, W, H, 42u, 80, 60, 80.0f, 20.0f * (float)M_PI / 180.0f);
    ok = xr_marker_scan(img, W, H, 300.0f, 300.0f, 80.0f, 60.0f, 0.1f, &det);
    CHECK(ok);
    if (ok) CHECK(det.id == 42);
    /* Blank frame: no detection, no crash. */
    memset(img, 255, (size_t)W * H);
    CHECK(!xr_marker_scan(img, W, H, 300.0f, 300.0f, 80.0f, 60.0f, 0.1f, &det));
    /* Noise frame: no detection. */
    for (int i = 0; i < W * H; i++) img[i] = (unsigned char)((i * 37) % 256);
    CHECK(!xr_marker_scan(img, W, H, 300.0f, 300.0f, 80.0f, 60.0f, 0.1f, &det));
    free(img);
}

static XrVec3 project_point(XrVec3 p, float fx, float fy, float cx, float cy, XrPose cam) {
    XrVec3 local = xr_quat_rotate(xr_quat_conjugate(cam.rot), xr_vec3_sub(p, cam.pos));
    return xr_vec3(fx * local.x / local.z + cx, fy * local.y / local.z + cy, 0.0f);
}

static void test_marker_pose(void) {
    float fx = 400.0f, fy = 400.0f, cx = 320.0f, cy = 240.0f;
    XrPose cam; cam.pos = xr_vec3(0, 0.15f, 0.55f);
    cam.rot = xr_quat_from_euler(-0.25f, 0.1f, 0.0f);
    float half = 0.05f;
    XrVec3 plane[4] = { xr_vec3(-half, half, 0), xr_vec3(half, half, 0),
                        xr_vec3(half, -half, 0), xr_vec3(-half, -half, 0) };
    XrVec3 corners[4];
    for (int i = 0; i < 4; i++) corners[i] = project_point(plane[i], fx, fy, cx, cy, cam);
    XrPose recovered;
    CHECK(xr_marker_pose(corners, fx, fy, cx, cy, 0.1f, &recovered));
    /* Recovered pose is in camera space: it should place the marker centre
     * at approximately -cam.pos rotated into the camera frame. */
    XrVec3 expected = xr_quat_rotate(xr_quat_conjugate(cam.rot), xr_vec3_sub(xr_vec3(0, 0, 0), cam.pos));
    CHECK(NEAR_V(recovered.pos, expected, 0.01f));
    /* And the recovered forward should point roughly toward the marker. */
    XrVec3 fwd = xr_quat_rotate(recovered.rot, xr_vec3(0, 0, -1));
    CHECK(NEAR(fwd.z, -1.0f, 0.1f));
    /* Degenerate input rejected. */
    XrVec3 bad[4] = { {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0} };
    CHECK(!xr_marker_pose(bad, fx, fy, cx, cy, 0.1f, &recovered));
}

static void test_capability(void) {
    XrDeviceProbe p; memset(&p, 0, sizeof(p));
    p.has_camera = 1; p.has_accelerometer = 1; p.has_gyroscope = 1;
    XrBackendSelection s = xr_capability_select(&p);
    CHECK(s.kind == XR_BACKEND_MARKER && !s.can_do_6dof && s.can_do_orientation);
    p.arcore_installed = 1; p.arcore_certified = 0;
    s = xr_capability_select(&p);
    /* Installed but uncertified: backend selected, 6-DOF NOT claimed. */
    CHECK(s.kind == XR_BACKEND_ARCORE && !s.can_do_6dof && s.can_do_orientation);
    p.arcore_certified = 1;
    s = xr_capability_select(&p);
    CHECK(s.kind == XR_BACKEND_ARCORE && s.can_do_6dof && s.can_do_positional);
    p.openxr_runtime = 1; p.openxr_positional = 0;
    s = xr_capability_select(&p);
    /* Runtime present but no positional space reported: orientation only. */
    CHECK(s.kind == XR_BACKEND_OPENXR && !s.can_do_6dof && s.can_do_orientation);
    p.openxr_positional = 1;
    s = xr_capability_select(&p);
    CHECK(s.kind == XR_BACKEND_OPENXR && s.can_do_6dof && s.can_do_positional);
    CHECK(strcmp(xr_backend_name(XR_BACKEND_ARKIT), "arkit") == 0);
    CHECK(strstr(xr_backend_tracking_claim(XR_BACKEND_OPENXR), "runtime-dependent") != NULL);
    CHECK(strstr(xr_backend_tracking_claim(XR_BACKEND_ARCORE), "certified") != NULL);
    memset(&p, 0, sizeof(p));
    s = xr_capability_select(&p);
    CHECK(s.kind == XR_BACKEND_FALLBACK_SENSOR && !s.can_do_orientation);
    CHECK(strcmp(xr_backend_tracking_claim(XR_BACKEND_FALLBACK_SENSOR),
                 "3-DOF orientation only (no positional tracking, no SLAM)") == 0);
}

static void test_vr(void) {
    XrStereoConfig cfg; xr_stereo_default_config(&cfg);
    XrStereoFrame f = xr_stereo_frame(&cfg, xr_pose_identity(), 1280.0f, 720.0f);
    CHECK(NEAR(f.left_eye.pos.x, -0.032f, 1e-5f));
    CHECK(NEAR(f.right_eye.pos.x, 0.032f, 1e-5f));
    CHECK(NEAR(f.left_viewport_w, 640.0f, 1e-5f) && NEAR(f.right_viewport_x, 640.0f, 1e-5f));
    CHECK(NEAR(f.left_proj.m[0], 1.7320508f / 0.75f, 1e-4f));
    XrStereoFrame g = xr_stereo_frame(&cfg, xr_pose_identity(), 720.0f, 1280.0f);
    CHECK(NEAR(g.left_viewport_h, 640.0f, 1e-5f) && NEAR(g.right_viewport_y, 640.0f, 1e-5f));
}

static void test_sync(void) {
    XrSyncPose pose;
    memset(&pose, 0, sizeof(pose));
    pose.sequence = 7; pose.session_id = 99; pose.entity_id = -3;
    pose.position = xr_vec3(1.5f, -2.0f, 3.25f);
    pose.rotation = xr_quat_from_axis_angle(xr_vec3(0, 1, 0), 0.5f);
    pose.scale = 2.5f; pose.timestamp_ms = 123456;
    unsigned char buf[XR_SYNC_PACKET_SIZE];
    CHECK(xr_sync_encode(&pose, buf));
    XrSyncPose back;
    CHECK(xr_sync_decode(buf, &back));
    CHECK(back.sequence == 7 && back.session_id == 99 && back.entity_id == -3);
    CHECK(NEAR_V(back.position, pose.position, 1e-6f));
    CHECK(NEAR(back.scale, 2.5f, 1e-6f) && back.timestamp_ms == 123456);
    buf[10] ^= 0xFF; /* corruption must fail CRC */
    CHECK(!xr_sync_decode(buf, &back));
    CHECK(xr_sync_is_newer(8, 7) && !xr_sync_is_newer(7, 7) && !xr_sync_is_newer(6, 7));
    CHECK(xr_sync_is_newer(0u, 0xFFFFFFFFu)); /* wrap-around */
    XrPose mid = xr_sync_interpolate(xr_pose_identity(), (XrPose){ xr_vec3(4, 0, 0), xr_quat_identity() }, 0.5f);
    CHECK(NEAR(mid.pos.x, 2.0f, 1e-6f));
}

static void test_scene(void) {
    XrScene sc; xr_scene_init(&sc);
    XrEntity e; memset(&e, 0, sizeof(e));
    e.id = 1; e.shape = XR_SHAPE_SPHERE; e.pose = (XrPose){ xr_vec3(0, 0, -5), xr_quat_identity() };
    e.scale = 2.0f; e.visible = 1;
    CHECK(xr_scene_add(&sc, &e));
    CHECK(!xr_scene_add(&sc, &e)); /* duplicate id */
    int hit_id = -1;
    CHECK(xr_scene_raycast(&sc, xr_ray_make(xr_vec3(0, 0, 0), xr_vec3(0, 0, -1)), &hit_id) && hit_id == 1);
    CHECK(!xr_scene_raycast(&sc, xr_ray_make(xr_vec3(0, 0, 0), xr_vec3(1, 0, 0)), &hit_id));
    xr_scene_set_visible(&sc, 1, 0);
    CHECK(!xr_scene_raycast(&sc, xr_ray_make(xr_vec3(0, 0, 0), xr_vec3(0, 0, -1)), &hit_id));
    CHECK(xr_scene_remove(&sc, 1) && !xr_scene_find(&sc, 1));
}

static void test_backend(void) {
    XrBackend b = xr_backend_fallback_create();
    CHECK(b.init(&b));
    xr_backend_fallback_feed_rotation_vector(&b, 0, 0, 0, 1);
    CHECK(b.is_tracking(&b));
    CHECK(NEAR_Q(b.pose(&b).rot, xr_quat_identity(), 1e-6f));
    CHECK(NEAR_V(b.pose(&b).pos, xr_vec3(0, 0, 0), 1e-6f));
    /* Two fallback instances own independent state (no shared static). */
    XrBackend other = xr_backend_fallback_create();
    CHECK(other.init(&other));
    xr_backend_fallback_feed_rotation_vector(&b, 0, 0.70710678f, 0, 0.70710678f);
    CHECK(!NEAR_Q(b.pose(&b).rot, xr_quat_identity(), 1e-3f));
    CHECK(!other.is_tracking(&other));
    CHECK(NEAR_Q(other.pose(&other).rot, xr_quat_identity(), 1e-6f));
    /* Shutdown frees state; pose stays safe; re-init works. */
    CHECK(b.shutdown(&b));
    CHECK(NEAR_Q(b.pose(&b).rot, xr_quat_identity(), 1e-6f));
    CHECK(b.init(&b));
    CHECK(b.shutdown(&b));
    CHECK(other.shutdown(&other));
    XrBackend stub = xr_backend_arcore_stub_create();
    CHECK(!stub.init(&stub)); /* SDK not linked: must fail loudly */
    CHECK(!stub.is_tracking(&stub));
    XrBackend oxr_stub = xr_backend_openxr_stub_create();
    CHECK(oxr_stub.kind == XR_BACKEND_OPENXR);
    CHECK(!oxr_stub.init(&oxr_stub)); /* stub path: use xr_openxr_create for the real backend */
    XrBackend arkit = xr_backend_arkit_stub_create();
    CHECK(arkit.kind == XR_BACKEND_ARKIT); /* regression: was FALLBACK_SENSOR */
    CHECK(!arkit.init(&arkit));
}

int main(void) {
    test_math(); test_sensor(); test_ray(); test_marker_template();
    test_marker_scan(); test_marker_pose(); test_capability();
    test_vr(); test_sync(); test_scene(); test_backend();
    printf("xr_core: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

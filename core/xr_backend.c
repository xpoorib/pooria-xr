#include "xr_backend.h"
#include "xr_sensor.h"
#include <stdlib.h>

typedef struct {
    XrSensorState sensor;
    XrPose last_pose;
    int tracking;
} FallbackData;

static int fallback_init(XrBackend *b) {
    FallbackData *d = (FallbackData *)b->user_data;
    if (!d) { /* re-init after shutdown freed the state */
        d = (FallbackData *)malloc(sizeof(*d));
        if (!d) return 0;
        b->user_data = d;
    }
    XrSensorConfig cfg = { 0.98f, 0.15f, 1.0f };
    xr_sensor_init(&d->sensor, &cfg);
    d->last_pose = xr_pose_identity();
    d->tracking = 0;
    return 1;
}
static int fallback_shutdown(XrBackend *b) {
    if (!b) return 0;
    free(b->user_data); /* each create() owns its state; shutdown frees it */
    b->user_data = 0;
    return 1;
}
static int fallback_update(XrBackend *b, float dt_seconds) {
    FallbackData *d = (FallbackData *)b->user_data;
    (void)dt_seconds;
    if (!d) return 0;
    d->last_pose.rot = xr_sensor_orientation(&d->sensor);
    d->last_pose.pos = xr_vec3(0, 0, 0); /* orientation-only: no position */
    d->tracking = 1;
    return 1;
}
static XrPose fallback_pose(XrBackend *b) {
    FallbackData *d = (FallbackData *)b->user_data;
    return d ? d->last_pose : xr_pose_identity();
}
static int fallback_is_tracking(XrBackend *b) {
    FallbackData *d = (FallbackData *)b->user_data;
    return d ? d->tracking : 0;
}

XrBackend xr_backend_fallback_create(void) {
    XrBackend b;
    b.kind = XR_BACKEND_FALLBACK_SENSOR;
    b.name = "fallback-sensor";
    b.init = fallback_init;
    b.shutdown = fallback_shutdown;
    b.update = fallback_update;
    b.pose = fallback_pose;
    b.is_tracking = fallback_is_tracking;
    b.user_data = (FallbackData *)calloc(1, sizeof(FallbackData));
    return b;
}

int xr_backend_fallback_feed(XrBackend *backend, XrVec3 accel, XrVec3 gyro, float dt_seconds) {
    if (!backend || !backend->user_data) return 0;
    XrSensorConfig cfg = { 0.98f, 0.15f, 1.0f };
    FallbackData *d = (FallbackData *)backend->user_data;
    xr_sensor_update(&d->sensor, &cfg, accel, gyro, dt_seconds);
    return backend->update(backend, dt_seconds);
}

int xr_backend_fallback_feed_rotation_vector(XrBackend *backend, float x, float y, float z, float w) {
    if (!backend || !backend->user_data) return 0;
    FallbackData *d = (FallbackData *)backend->user_data;
    xr_sensor_set_rotation_vector(&d->sensor, x, y, z, w);
    return backend->update(backend, 0.0f);
}

/* ---- unsupported stubs ---- */

static int stub_init(XrBackend *b) { (void)b; return 0; } /* SDK not linked */
static int stub_shutdown(XrBackend *b) { (void)b; return 1; }
static int stub_update(XrBackend *b, float dt) { (void)b; (void)dt; return 0; }
static XrPose stub_pose(XrBackend *b) { (void)b; return xr_pose_identity(); }
static int stub_tracking(XrBackend *b) { (void)b; return 0; }

static XrBackend make_stub(XrBackendKind kind, const char *name) {
    XrBackend b;
    b.kind = kind; b.name = name;
    b.init = stub_init; b.shutdown = stub_shutdown; b.update = stub_update;
    b.pose = stub_pose; b.is_tracking = stub_tracking; b.user_data = 0;
    return b;
}
XrBackend xr_backend_arcore_stub_create(void) { return make_stub(XR_BACKEND_ARCORE, "arcore-stub"); }
XrBackend xr_backend_openxr_stub_create(void) { return make_stub(XR_BACKEND_OPENXR, "openxr-stub"); }
XrBackend xr_backend_arkit_stub_create(void) { return make_stub(XR_BACKEND_ARKIT, "arkit-stub"); }

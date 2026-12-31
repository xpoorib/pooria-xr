/* xr_backend.h — backend interface (vtable), fallback and stubs.
 *
 * The fallback backend reports orientation from injected sensor samples
 * and a fixed origin. The OpenXR backend (xr_openxr.h) is a real
 * implementation behind this same vtable, loaded dynamically from an
 * OpenXR loader at runtime; it is validated against a deterministic
 * mock loader in CI and has NOT been validated on hardware yet (see
 * docs/OPENXR.md). ARCore / ARKit remain explicit UNSUPPORTED stubs
 * below, so a build can never silently pretend to have SLAM it does
 * not have.
 */
#ifndef XR_BACKEND_H
#define XR_BACKEND_H

#include "xr_math.h"
#include "xr_capability.h"

typedef struct XrBackend {
    XrBackendKind kind;
    const char *name;
    int (*init)(struct XrBackend *backend);
    int (*shutdown)(struct XrBackend *backend);
    int (*update)(struct XrBackend *backend, float dt_seconds); /* 1 on new pose */
    XrPose (*pose)(struct XrBackend *backend);
    int (*is_tracking)(struct XrBackend *backend);
    void *user_data;
} XrBackend;

/* Fallback (sensor orientation + fixed origin). Feed samples with the
 * xr_sensor_* API through the backend's user_data state. */
XrBackend xr_backend_fallback_create(void);
int xr_backend_fallback_feed(XrBackend *backend, XrVec3 accel, XrVec3 gyro, float dt_seconds);
int xr_backend_fallback_feed_rotation_vector(XrBackend *backend, float x, float y, float z, float w);

/* Stubs: init() returns 0 and pose() returns identity. They exist so
 * capability-selected code paths compile and fail loudly at runtime. */
XrBackend xr_backend_arcore_stub_create(void);
XrBackend xr_backend_openxr_stub_create(void);
XrBackend xr_backend_arkit_stub_create(void);

#endif

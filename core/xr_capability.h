/* xr_capability.h — runtime capability detection and backend selection.
 * Pure decision logic: the host fills XrDeviceProbe from real APIs
 * (PackageManager, SensorManager, CameraManager, OpenXR loader); this
 * module only decides. Nothing here claims a capability the probe did
 * not report.
 */
#ifndef XR_CAPABILITY_H
#define XR_CAPABILITY_H

typedef struct {
    int has_camera;            /* CameraManager reports a back camera */
    int has_accelerometer;
    int has_gyroscope;
    int has_rotation_vector;   /* fused rotation-vector sensor */
    int has_magnetometer;
    int arcore_installed;      /* com.google.ar.core present AND Play Services for AR ok */
    int arcore_certified;      /* device appears on Google's ARCore supported list */
    int openxr_runtime;        /* an OpenXR runtime was found (loader probe) */
    int openxr_positional;     /* runtime reports a positional reference space
                                  (LOCAL_FLOOR/LOCAL/STAGE) AND position-valid
                                  poses; set only from an actual session probe
                                  (xr_openxr_is_positional), never assumed */
    int stereo_display;        /* split-screen VR possible (any phone: yes) */
    int has_gps;               /* for location-aware scenes only; not tracking */
} XrDeviceProbe;

typedef enum {
    XR_BACKEND_FALLBACK_SENSOR = 0, /* camera + orientation only: 3-DOF */
    XR_BACKEND_MARKER,              /* printed-marker pose while visible */
    XR_BACKEND_ARCORE,               /* only when arcore_installed */
    XR_BACKEND_OPENXR,              /* only when openxr_runtime */
    XR_BACKEND_ARKIT                /* iOS; stub until an Apple host exists */
} XrBackendKind;

typedef struct {
    XrBackendKind kind;
    int can_do_6dof;        /* true only for ARCore / OpenXR with SLAM */
    int can_do_positional;  /* true only for ARCore / OpenXR */
    int can_do_orientation; /* true for every backend with sensors */
    int uses_camera;
    const char *reason;      /* human-readable selection reason */
} XrBackendSelection;

XrBackendSelection xr_capability_select(const XrDeviceProbe *probe);
const char *xr_backend_name(XrBackendKind kind);
const char *xr_backend_tracking_claim(XrBackendKind kind);

#endif

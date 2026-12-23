#include "xr_capability.h"

const char *xr_backend_name(XrBackendKind kind) {
    switch (kind) {
        case XR_BACKEND_ARCORE: return "arcore";
        case XR_BACKEND_OPENXR: return "openxr";
        case XR_BACKEND_MARKER: return "marker";
        default: return "fallback-sensor";
    }
}

const char *xr_backend_tracking_claim(XrBackendKind kind) {
    switch (kind) {
        case XR_BACKEND_ARCORE: return "6-DOF positional + orientation (ARCore SLAM)";
        case XR_BACKEND_OPENXR: return "6-DOF positional + orientation (OpenXR runtime)";
        case XR_BACKEND_MARKER: return "marker-relative pose while the marker is visible (not SLAM)";
        default: return "3-DOF orientation only (no positional tracking, no SLAM)";
    }
}

XrBackendSelection xr_capability_select(const XrDeviceProbe *probe) {
    XrBackendSelection sel;
    sel.kind = XR_BACKEND_FALLBACK_SENSOR;
    sel.can_do_6dof = 0;
    sel.can_do_positional = 0;
    sel.can_do_orientation = 0;
    sel.uses_camera = 0;
    sel.reason = "no sensors or camera available";
    if (!probe) return sel;

    if (probe->openxr_runtime) {
        sel.kind = XR_BACKEND_OPENXR;
        sel.can_do_6dof = 1; sel.can_do_positional = 1;
        sel.can_do_orientation = 1; sel.uses_camera = 0;
        sel.reason = "OpenXR runtime detected; using OpenXR as the primary backend";
        return sel;
    }
    if (probe->arcore_installed) {
        sel.kind = XR_BACKEND_ARCORE;
        sel.can_do_6dof = 1; sel.can_do_positional = 1;
        sel.can_do_orientation = 1; sel.uses_camera = 1;
        sel.reason = probe->arcore_certified
            ? "ARCore installed on a certified device"
            : "ARCore installed (device not on the certified list; ARCore may still run in limited mode)";
        return sel;
    }
    if (probe->has_camera && (probe->has_accelerometer || probe->has_gyroscope || probe->has_rotation_vector)) {
        sel.kind = XR_BACKEND_MARKER;
        sel.can_do_orientation = 1; sel.uses_camera = 1;
        sel.reason = "camera + motion sensors present, no ARCore/OpenXR: marker + orientation AR";
        return sel;
    }
    if (probe->has_accelerometer || probe->has_gyroscope || probe->has_rotation_vector) {
        sel.kind = XR_BACKEND_FALLBACK_SENSOR;
        sel.can_do_orientation = 1; sel.uses_camera = probe->has_camera;
        sel.reason = "motion sensors only: orientation-only fallback (no camera) or orientation overlay";
        return sel;
    }
    return sel;
}

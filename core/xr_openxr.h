/* xr_openxr.h — real OpenXR backend behind the XrBackend vtable.
 *
 * The loader is loaded dynamically (dlopen) at init time, so this file
 * needs no link-time OpenXR loader library; the vendored Khronos headers
 * in vendor/openxr/include provide the types. The host supplies any
 * graphics binding (OpenGL / OpenGL ES / Vulkan ...) as an opaque
 * XrSessionCreateInfo `next` chain, because that struct is
 * platform/graphics-API specific and must not be baked into core.
 *
 * Validation status (2026-12-31): built and exercised against the
 * deterministic mock loader in core/tests (make test). It has NOT been
 * run against a real OpenXR runtime or HMD in this repository's CI.
 * No device compatibility is claimed. See docs/OPENXR.md.
 *
 * Coordinate conventions match core (OpenXR is also right-handed,
 * Y-up, -Z forward, quaternion x,y,z,w), so poses convert 1:1.
 * Single-threaded: drive init/frame/input from one thread, as the
 * OpenXR session requires.
 */
#ifndef XR_OPENXR_H
#define XR_OPENXR_H

#include "xr_backend.h"
#include <openxr/openxr.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Swapchain image struct written by the runtime is graphics-API
 * specific (e.g. XrSwapchainImageOpenGLKHR {type,next,image}). The
 * backend allocates stride-sized slots; the host tells it the runtime's
 * XrStructureType and stride, and reads images back with
 * xr_openxr_swapchain_image_data(). */
typedef enum {
    XR_OPENXR_GRAPHICS_NONE = 0,    /* headless (XR_MND_headless) */
    XR_OPENXR_GRAPHICS_OPENGL,      /* XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_KHR */
    XR_OPENXR_GRAPHICS_OPENGL_ES,   /* XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR */
    XR_OPENXR_GRAPHICS_CUSTOM       /* host sets the two fields below */
} XrOpenXrGraphicsApi;

typedef struct {
    const char *loader_path;    /* NULL: env POORIA_XR_OPENXR_LOADER, else
                                   "libopenxr_loader.so.1" then ".so" */
    const char *application_name;           /* NULL -> "pooria-xr" */
    uint32_t    api_version;                /* 0 -> XR_API_VERSION_1_0 */
    const char *const *enabled_extensions;  /* filtered to what the runtime
                                               actually supports */
    uint32_t    enabled_extension_count;
    const void *graphics_binding; /* XrGraphicsBinding* next-chain for the
                                     session; host-owned, must outlive the
                                     session. NULL selects headless mode. */
    XrOpenXrGraphicsApi graphics_api;
    XrStructureType swapchain_image_type;   /* CUSTOM only */
    uint32_t        swapchain_image_stride; /* CUSTOM only; 0 -> default */
    XrViewConfigurationType view_config_type; /* 0 (UNKNOWN) -> PRIMARY_STEREO */
    XrReferenceSpaceType preferred_reference_space; /* 0 (UNKNOWN) -> prefer
                                                       LOCAL_FLOOR, LOCAL, STAGE */
    int64_t preferred_swapchain_format;     /* 0 -> first enumerated format;
                                               for GL pass the GL enum value */
    float near_plane;   /* 0 -> 0.05f, used for off-axis projections */
    float far_plane;    /* 0 -> 100.0f */
} XrOpenXrConfig;

typedef struct {
    int runtime_present;        /* instance created and HMD system found */
    int has_stereo_view_config; /* PRIMARY_STEREO enumerated */
    XrVersion runtime_version;  /* version reported by xrCreateInstance */
    XrSystemId system_id;
} XrOpenXrProbeResult;

/* Honest runtime probe: actually loads the loader, creates an instance
 * and asks for the HMD system. Returns 1 only if a runtime answered.
 * Feeds XrDeviceProbe.openxr_runtime. Positional capability is NOT
 * probed here (that needs a session); use xr_openxr_is_positional()
 * after init for XrDeviceProbe.openxr_positional. */
int xr_openxr_runtime_probe(const char *loader_path, XrOpenXrProbeResult *out);

/* Create (does not init) an OpenXR backend. Call init(), then either
 * the XrBackend vtable (update/pose) or the explicit frame API below.
 * shutdown() releases all OpenXR handles and may be called repeatedly;
 * xr_openxr_destroy() additionally frees the backend state. */
XrBackend xr_openxr_create(const XrOpenXrConfig *config);
void      xr_openxr_destroy(XrBackend *backend);

/* --- explicit frame lifecycle (use instead of vtable update) --- */

#define XR_OPENXR_MAX_VIEWS 4

typedef struct {
    XrTime   predicted_display_time;
    XrDuration predicted_display_period;
    int      should_render;    /* mirror of XrFrameState.shouldRender */
    uint32_t view_count;
    const XrView *views;       /* valid until xr_openxr_end_frame() */
    XrViewStateFlags view_state_flags;
    XrMat4 projections[XR_OPENXR_MAX_VIEWS]; /* off-axis, from each view fov */
    XrPose head_pose;          /* views[0]; pos is (0,0,0) unless the
                                  runtime reported POSITION_VALID */
    int head_orientation_valid;
    int head_position_valid;
} XrOpenXrFrame;

/* One frame step: poll events (begin the session once READY, end it
 * once STOPPING), xrWaitFrame, xrBeginFrame, and xrLocateViews when
 * the runtime wants rendering. Returns 1 when a frame was begun and
 * must be closed with xr_openxr_end_frame(); 0 when the session is not
 * begun yet (keep calling) or on error (see xr_openxr_last_result).
 * If should_render is 0, skip drawing but still call end_frame. */
int xr_openxr_begin_frame(XrBackend *backend, XrOpenXrFrame *out_frame);

/* Render into the acquired swapchain image between acquire and
 * release. For GL the image id is the uint32_t at offset
 * sizeof(XrStructureType)+sizeof(void*) in the slot returned by
 * xr_openxr_swapchain_image_data(). */
int xr_openxr_acquire_view_image(XrBackend *backend, uint32_t view_index,
                                 XrSwapchainSubImage *out_sub_image);
int xr_openxr_release_view_image(XrBackend *backend, uint32_t view_index,
                                 const XrSwapchainSubImage *sub_image);
const void *xr_openxr_swapchain_image_data(XrBackend *backend, uint32_t view_index,
                                           uint32_t image_index);

/* End the frame with a projection layer built from the located views
 * and the per-view acquired sub-images. Views that were not acquired
 * are dropped from the layer; if none were acquired the frame still
 * ends with zero layers (correct for should_render==0 frames). */
int xr_openxr_end_frame(XrBackend *backend);

/* Pump xrPollEvent once. Returns 1 if an event was handled. Session
 * state transitions (READY -> begin, STOPPING/LOSS_PENDING -> end,
 * EXITING -> exit_requested) are applied here and inside begin_frame. */
int xr_openxr_poll_events(XrBackend *backend);
int xr_openxr_exit_requested(XrBackend *backend);
XrSessionState xr_openxr_session_state(XrBackend *backend);
XrResult xr_openxr_last_result(XrBackend *backend);
XrReferenceSpaceType xr_openxr_reference_space_type(XrBackend *backend);
XrSpace xr_openxr_reference_space(XrBackend *backend);
uint32_t xr_openxr_view_count(XrBackend *backend);
int64_t xr_openxr_swapchain_format(XrBackend *backend);
/* 1 only when the chosen reference space is positional (LOCAL_FLOOR,
 * LOCAL or STAGE) and a position-valid pose has been observed. This is
 * the value a host should report as XrDeviceProbe.openxr_positional. */
int xr_openxr_is_positional(XrBackend *backend);

/* --- actions / input --- */

int xr_openxr_create_action_set(XrBackend *backend, const char *name,
                                const char *localized_name, uint32_t priority,
                                XrActionSet *out_set);
int xr_openxr_create_action(XrBackend *backend, XrActionSet set, const char *name,
                            const char *localized_name, XrActionType action_type,
                            const XrPath *subaction_paths, uint32_t count_subaction_paths,
                            XrAction *out_action);
int xr_openxr_suggest_bindings(XrBackend *backend,
                               const XrInteractionProfileSuggestedBinding *bindings);
int xr_openxr_sync_actions(XrBackend *backend, const XrActiveActionSet *sets, uint32_t count);
int xr_openxr_create_action_space(XrBackend *backend, XrAction action, XrPath subaction_path,
                                  XrSpace *out_space);
/* time==0 uses the last predicted display time. location_flags (may be
 * NULL) receives the raw XrSpaceLocationFlags from xrLocateSpace. */
int xr_openxr_get_action_pose(XrBackend *backend, XrAction action, XrPath subaction_path,
                              XrSpace action_space, XrSpace base_space, XrTime time,
                              XrPose *out_pose, int *out_is_active, uint32_t *out_location_flags);
int xr_openxr_get_action_float(XrBackend *backend, XrAction action, XrPath subaction_path,
                               float *out_value, int *out_is_active);
int xr_openxr_get_action_boolean(XrBackend *backend, XrAction action, XrPath subaction_path,
                                 int *out_value, int *out_is_active);
int xr_openxr_string_to_path(XrBackend *backend, const char *path_string, XrPath *out_path);
int xr_openxr_destroy_action(XrBackend *backend, XrAction action);
int xr_openxr_destroy_action_set(XrBackend *backend, XrActionSet set);
int xr_openxr_destroy_space(XrBackend *backend, XrSpace space);

/* FOV -> core off-axis projection (near != 0). Exposed for hosts/tests. */
void xr_openxr_fov_projection(const XrFovf *fov, float near_plane, float far_plane,
                              XrMat4 *out_projection);

#ifdef __cplusplus
}
#endif
#endif

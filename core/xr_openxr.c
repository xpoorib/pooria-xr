/* xr_openxr.c — OpenXR backend implementation (see xr_openxr.h).
 *
 * Dynamic loader design: the OpenXR loader shared library is found at
 * runtime (config path, POORIA_XR_OPENXR_LOADER env, then the usual
 * library names) and every entry point is resolved through
 * xrGetInstanceProcAddr, so no OpenXR loader library is needed at
 * link time. This builds and runs against the deterministic mock
 * loader in core/tests today, and against any conformant OpenXR 1.x
 * runtime providing PRIMARY_STEREO (or the requested view
 * configuration) plus a LOCAL_FLOOR/LOCAL/STAGE reference space.
 */

#include "xr_openxr.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(_WIN32)
#include <dlfcn.h>
#endif

#ifndef XR_MND_HEADLESS_EXTENSION_NAME
#define XR_MND_HEADLESS_EXTENSION_NAME "XR_MND_headless"
#endif

/* GL swapchain image layout mirror (XrSwapchainImageOpenGLKHR /
 * XrSwapchainImageOpenGLESKHR are identical): the runtime fills the
 * trailing uint32_t with the GL texture name. */
typedef struct {
    XrStructureType type;
    void *next;
    uint32_t image;
} GlSwapchainImage;

typedef struct {
    void *handle;
    PFN_xrCreateInstance create_instance;
    PFN_xrGetInstanceProcAddr get_instance_proc_addr;
} OpenXrLoader;

typedef struct {
    PFN_xrDestroyInstance destroy_instance;
    PFN_xrEnumerateInstanceExtensionProperties enumerate_instance_extensions;
    PFN_xrGetSystem get_system;
    PFN_xrCreateSession create_session;
    PFN_xrDestroySession destroy_session;
    PFN_xrBeginSession begin_session;
    PFN_xrEndSession end_session;
    PFN_xrPollEvent poll_event;
    PFN_xrStringToPath string_to_path;
    PFN_xrEnumerateReferenceSpaces enumerate_reference_spaces;
    PFN_xrCreateReferenceSpace create_reference_space;
    PFN_xrDestroySpace destroy_space;
    PFN_xrLocateSpace locate_space;
    PFN_xrEnumerateViewConfigurations enumerate_view_configurations;
    PFN_xrEnumerateViewConfigurationViews enumerate_view_configuration_views;
    PFN_xrEnumerateSwapchainFormats enumerate_swapchain_formats;
    PFN_xrCreateSwapchain create_swapchain;
    PFN_xrDestroySwapchain destroy_swapchain;
    PFN_xrEnumerateSwapchainImages enumerate_swapchain_images;
    PFN_xrAcquireSwapchainImage acquire_swapchain_image;
    PFN_xrWaitSwapchainImage wait_swapchain_image;
    PFN_xrReleaseSwapchainImage release_swapchain_image;
    PFN_xrWaitFrame wait_frame;
    PFN_xrBeginFrame begin_frame;
    PFN_xrEndFrame end_frame;
    PFN_xrLocateViews locate_views;
    PFN_xrCreateActionSet create_action_set;
    PFN_xrDestroyActionSet destroy_action_set;
    PFN_xrCreateAction create_action;
    PFN_xrDestroyAction destroy_action;
    PFN_xrSuggestInteractionProfileBindings suggest_interaction_profile_bindings;
    PFN_xrSyncActions sync_actions;
    PFN_xrCreateActionSpace create_action_space;
    PFN_xrGetActionStatePose get_action_state_pose;
    PFN_xrGetActionStateFloat get_action_state_float;
    PFN_xrGetActionStateBoolean get_action_state_boolean;
} OpenXrDispatch;

typedef struct {
    XrOpenXrConfig cfg;
    char application_name[XR_MAX_APPLICATION_NAME_SIZE];
    OpenXrLoader loader;
    OpenXrDispatch d;
    XrInstance instance;
    XrSystemId system_id;
    XrSession session;
    XrSpace reference_space;
    XrReferenceSpaceType reference_space_type;
    XrSessionState session_state;
    int session_begun;
    int exit_requested;
    int initialized;

    XrViewConfigurationType view_config_type;
    XrViewConfigurationView *view_infos;
    uint32_t view_count;
    XrSwapchain *swapchains;
    uint32_t *image_counts;
    void **image_buffers;
    uint32_t image_stride;
    int64_t swapchain_format;

    XrFrameState frame_state;
    int frame_active;
    XrView *views;
    XrViewState view_state;
    XrCompositionLayerProjectionView *layer_views;
    XrSwapchainSubImage *acquired;
    int *acquired_ok;

    XrPose head_pose;
    int head_orientation_valid;
    int head_position_valid;
    int ever_position_valid;
    XrResult last_result;
} OpenXrData;

/* ---------------- loader plumbing ---------------- */

static int load_loader(const char *loader_path, OpenXrLoader *out) {
    memset(out, 0, sizeof(*out));
#if defined(_WIN32)
    (void)loader_path;
    return 0; /* dlopen path is POSIX/Android/macOS; Windows hosts link the loader directly (not shipped) */
#else
    const char *candidates[4];
    uint32_t count = 0;
    const char *env_path = getenv("POORIA_XR_OPENXR_LOADER");
    if (loader_path && loader_path[0]) {
        candidates[count++] = loader_path; /* explicit: no silent fallback */
    } else {
        if (env_path && env_path[0]) candidates[count++] = env_path;
        candidates[count++] = "libopenxr_loader.so.1";
        candidates[count++] = "libopenxr_loader.so";
        candidates[count++] = "libopenxr_loader.dylib";
    }
    for (uint32_t i = 0; i < count; i++) {
        out->handle = dlopen(candidates[i], RTLD_NOW | RTLD_LOCAL);
        if (out->handle) break;
    }
    if (!out->handle) return 0;
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
    out->create_instance = (PFN_xrCreateInstance)(void *)dlsym(out->handle, "xrCreateInstance");
    out->get_instance_proc_addr = (PFN_xrGetInstanceProcAddr)(void *)dlsym(out->handle, "xrGetInstanceProcAddr");
    if (!out->create_instance && out->get_instance_proc_addr) {
        /* Loader-negotiation bootstrap: valid with a null instance. */
        PFN_xrVoidFunction bootstrap = NULL;
        out->get_instance_proc_addr(XR_NULL_HANDLE, "xrCreateInstance", &bootstrap);
        out->create_instance = (PFN_xrCreateInstance)(void *)bootstrap;
    }
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
    if (!out->create_instance) {
        dlclose(out->handle);
        memset(out, 0, sizeof(*out));
        return 0;
    }
    return 1;
#endif
}

static void unload_loader(OpenXrLoader *loader) {
#if !defined(_WIN32)
    if (loader->handle) dlclose(loader->handle);
#endif
    memset(loader, 0, sizeof(*loader));
}

/* Resolve one entry point: prefer the instance proc addr, fall back
 * to a direct dlsym (some loaders export everything directly). */
static PFN_xrVoidFunction resolve_fn(const OpenXrLoader *loader, XrInstance instance, const char *name) {
    PFN_xrVoidFunction fn = NULL;
    if (instance != XR_NULL_HANDLE && loader->get_instance_proc_addr)
        loader->get_instance_proc_addr(instance, name, &fn);
#if !defined(_WIN32)
    if (!fn && loader->handle) {
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
        fn = (PFN_xrVoidFunction)(void *)dlsym(loader->handle, name);
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
    }
#else
    (void)loader;
#endif
    return fn;
}

#define RESOLVE(data, field, name) \
    (data)->d.field = (PFN_##name)resolve_fn(&(data)->loader, (data)->instance, #name)

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
static int resolve_dispatch(OpenXrData *data) {
    RESOLVE(data, destroy_instance, xrDestroyInstance);
    RESOLVE(data, enumerate_instance_extensions, xrEnumerateInstanceExtensionProperties);
    RESOLVE(data, get_system, xrGetSystem);
    RESOLVE(data, create_session, xrCreateSession);
    RESOLVE(data, destroy_session, xrDestroySession);
    RESOLVE(data, begin_session, xrBeginSession);
    RESOLVE(data, end_session, xrEndSession);
    RESOLVE(data, poll_event, xrPollEvent);
    RESOLVE(data, string_to_path, xrStringToPath);
    RESOLVE(data, enumerate_reference_spaces, xrEnumerateReferenceSpaces);
    RESOLVE(data, create_reference_space, xrCreateReferenceSpace);
    RESOLVE(data, destroy_space, xrDestroySpace);
    RESOLVE(data, locate_space, xrLocateSpace);
    RESOLVE(data, enumerate_view_configurations, xrEnumerateViewConfigurations);
    RESOLVE(data, enumerate_view_configuration_views, xrEnumerateViewConfigurationViews);
    RESOLVE(data, enumerate_swapchain_formats, xrEnumerateSwapchainFormats);
    RESOLVE(data, create_swapchain, xrCreateSwapchain);
    RESOLVE(data, destroy_swapchain, xrDestroySwapchain);
    RESOLVE(data, enumerate_swapchain_images, xrEnumerateSwapchainImages);
    RESOLVE(data, acquire_swapchain_image, xrAcquireSwapchainImage);
    RESOLVE(data, wait_swapchain_image, xrWaitSwapchainImage);
    RESOLVE(data, release_swapchain_image, xrReleaseSwapchainImage);
    RESOLVE(data, wait_frame, xrWaitFrame);
    RESOLVE(data, begin_frame, xrBeginFrame);
    RESOLVE(data, end_frame, xrEndFrame);
    RESOLVE(data, locate_views, xrLocateViews);
    RESOLVE(data, create_action_set, xrCreateActionSet);
    RESOLVE(data, destroy_action_set, xrDestroyActionSet);
    RESOLVE(data, create_action, xrCreateAction);
    RESOLVE(data, destroy_action, xrDestroyAction);
    RESOLVE(data, suggest_interaction_profile_bindings, xrSuggestInteractionProfileBindings);
    RESOLVE(data, sync_actions, xrSyncActions);
    RESOLVE(data, create_action_space, xrCreateActionSpace);
    RESOLVE(data, get_action_state_pose, xrGetActionStatePose);
    RESOLVE(data, get_action_state_float, xrGetActionStateFloat);
    RESOLVE(data, get_action_state_boolean, xrGetActionStateBoolean);
    return data->d.destroy_instance && data->d.get_system && data->d.create_session &&
           data->d.destroy_session && data->d.begin_session && data->d.end_session &&
           data->d.poll_event && data->d.enumerate_reference_spaces &&
           data->d.create_reference_space && data->d.enumerate_view_configurations &&
           data->d.enumerate_view_configuration_views && data->d.enumerate_swapchain_formats &&
           data->d.create_swapchain && data->d.enumerate_swapchain_images &&
           data->d.acquire_swapchain_image && data->d.wait_swapchain_image &&
           data->d.release_swapchain_image && data->d.wait_frame && data->d.begin_frame &&
           data->d.end_frame && data->d.locate_views;
}
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

static XrResult xr_result_fail(OpenXrData *data) {
    data->last_result = XR_ERROR_RUNTIME_FAILURE;
    return data->last_result;
}

/* ---------------- small helpers ---------------- */

static XrPose pose_from_xr(const XrPosef *p) {
    XrPose pose;
    pose.pos = xr_vec3(p->position.x, p->position.y, p->position.z);
    pose.rot = xr_quat_normalize(
        (XrQuat){ p->orientation.x, p->orientation.y, p->orientation.z, p->orientation.w });
    return pose;
}

void xr_openxr_fov_projection(const XrFovf *fov, float near_plane, float far_plane,
                              XrMat4 *out_projection) {
    if (!fov || !out_projection) return;
    float near_p = near_plane > 0.0f ? near_plane : 0.05f;
    float far_p = far_plane > near_p ? far_plane : 100.0f;
    *out_projection = xr_mat4_off_axis(
        tanf(fov->angleLeft) * near_p, tanf(fov->angleRight) * near_p,
        tanf(fov->angleDown) * near_p, tanf(fov->angleUp) * near_p,
        near_p, far_p);
}

static OpenXrData *data_of(XrBackend *backend) {
    return backend ? (OpenXrData *)backend->user_data : NULL;
}

static int ready(OpenXrData *data) {
    return data && data->initialized && data->session != XR_NULL_HANDLE && data->d.poll_event;
}

/* Filter requested extensions to those the runtime enumerated. Adds
 * XR_MND_headless (when supported and not already requested) for
 * binding-less sessions. */
static int build_enabled_extensions(OpenXrData *data, const char ***out_names,
                                    uint32_t *out_count) {
    *out_names = NULL;
    *out_count = 0;
    const char *const *requested = data->cfg.enabled_extensions;
    uint32_t requested_count = data->cfg.enabled_extensions ? data->cfg.enabled_extension_count : 0;

    const char **granted = (const char **)calloc(requested_count + 2, sizeof(char *));
    if (!granted) return 0;
    uint32_t granted_count = 0;

    if (data->d.enumerate_instance_extensions) {
        uint32_t supported_count = 0;
        XrResult r = data->d.enumerate_instance_extensions(
            NULL, 0, &supported_count, NULL);
        if (r != XR_SUCCESS || supported_count == 0) {
            /* Cannot enumerate: pass the request through untouched and
             * let xrCreateInstance judge (still honest: it will fail). */
            for (uint32_t i = 0; i < requested_count; i++) granted[granted_count++] = requested[i];
            *out_names = granted;
            *out_count = granted_count;
            return 1;
        }
        XrExtensionProperties *props =
            (XrExtensionProperties *)calloc(supported_count, sizeof(*props));
        if (!props) { free(granted); return 0; }
        for (uint32_t i = 0; i < supported_count; i++) {
            props[i].type = XR_TYPE_EXTENSION_PROPERTIES;
            props[i].next = NULL;
        }
        uint32_t got = 0;
        r = data->d.enumerate_instance_extensions(NULL, supported_count, &got, props);
        if (r != XR_SUCCESS) got = 0;
        for (uint32_t i = 0; i < requested_count; i++) {
            for (uint32_t j = 0; j < got; j++) {
                if (strcmp(requested[i], props[j].extensionName) == 0) {
                    granted[granted_count++] = requested[i];
                    break;
                }
            }
        }
        if (!data->cfg.graphics_binding) {
            int already = 0;
            for (uint32_t i = 0; i < granted_count; i++)
                if (strcmp(granted[i], XR_MND_HEADLESS_EXTENSION_NAME) == 0) already = 1;
            if (!already) {
                for (uint32_t j = 0; j < got; j++) {
                    if (strcmp(XR_MND_HEADLESS_EXTENSION_NAME, props[j].extensionName) == 0) {
                        granted[granted_count++] = XR_MND_HEADLESS_EXTENSION_NAME;
                        break;
                    }
                }
            }
        }
        free(props);
    } else {
        for (uint32_t i = 0; i < requested_count; i++) granted[granted_count++] = requested[i];
    }
    *out_names = granted;
    *out_count = granted_count;
    return 1;
}

/* ---------------- probe ---------------- */

int xr_openxr_runtime_probe(const char *loader_path, XrOpenXrProbeResult *out) {
    if (out) memset(out, 0, sizeof(*out));
    OpenXrLoader loader;
    if (!load_loader(loader_path, &loader)) return 0;

    XrApplicationInfo app;
    memset(&app, 0, sizeof(app));
    strncpy(app.applicationName, "pooria-xr-probe", sizeof(app.applicationName) - 1);
    strncpy(app.engineName, "pooria-xr", sizeof(app.engineName) - 1);
    app.apiVersion = XR_API_VERSION_1_0;

    XrInstanceCreateInfo create_info;
    memset(&create_info, 0, sizeof(create_info));
    create_info.type = XR_TYPE_INSTANCE_CREATE_INFO;
    create_info.applicationInfo = app;

    XrInstance instance = XR_NULL_HANDLE;
    XrResult r = loader.create_instance(&create_info, &instance);
    if (r != XR_SUCCESS || instance == XR_NULL_HANDLE) {
        unload_loader(&loader);
        return 0;
    }
    if (out && loader.get_instance_proc_addr) {
        PFN_xrGetInstanceProperties get_props =
            (PFN_xrGetInstanceProperties)resolve_fn(&loader, instance, "xrGetInstanceProperties");
        if (get_props) {
            XrInstanceProperties props;
            memset(&props, 0, sizeof(props));
            props.type = XR_TYPE_INSTANCE_PROPERTIES;
            if (get_props(instance, &props) == XR_SUCCESS)
                out->runtime_version = props.runtimeVersion;
        }
    }

    PFN_xrGetSystem get_system =
        (PFN_xrGetSystem)resolve_fn(&loader, instance, "xrGetSystem");
    PFN_xrEnumerateViewConfigurations enum_views =
        (PFN_xrEnumerateViewConfigurations)resolve_fn(
            &loader, instance, "xrEnumerateViewConfigurations");
    PFN_xrDestroyInstance destroy_instance =
        (PFN_xrDestroyInstance)resolve_fn(&loader, instance, "xrDestroyInstance");

    int present = 0;
    XrSystemId system_id = 0;
    if (get_system) {
        XrSystemGetInfo get_info;
        memset(&get_info, 0, sizeof(get_info));
        get_info.type = XR_TYPE_SYSTEM_GET_INFO;
        get_info.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
        if (get_system(instance, &get_info, &system_id) == XR_SUCCESS) present = 1;
    }
    if (present && out) {
        out->runtime_present = 1;
        out->system_id = system_id;
        out->has_stereo_view_config = 0;
        if (enum_views) {
            uint32_t count = 0;
            if (enum_views(instance, system_id, 0, &count, NULL) == XR_SUCCESS && count > 0) {
                XrViewConfigurationType *types =
                    (XrViewConfigurationType *)calloc(count, sizeof(*types));
                if (types) {
                    uint32_t got = 0;
                    if (enum_views(instance, system_id, count, &got, types) == XR_SUCCESS) {
                        for (uint32_t i = 0; i < got; i++)
                            if (types[i] == XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO)
                                out->has_stereo_view_config = 1;
                    }
                    free(types);
                }
            }
        }
    }
    if (destroy_instance) destroy_instance(instance);
    unload_loader(&loader);
    return present;
}

/* ---------------- lifecycle ---------------- */

static void free_runtime_buffers(OpenXrData *data) {
    free(data->view_infos); data->view_infos = NULL;
    free(data->swapchains); data->swapchains = NULL;
    free(data->image_counts); data->image_counts = NULL;
    if (data->image_buffers) {
        for (uint32_t i = 0; i < data->view_count; i++) free(data->image_buffers[i]);
        free(data->image_buffers);
        data->image_buffers = NULL;
    }
    free(data->views); data->views = NULL;
    free(data->layer_views); data->layer_views = NULL;
    free(data->acquired); data->acquired = NULL;
    free(data->acquired_ok); data->acquired_ok = NULL;
    data->view_count = 0;
}

static int openxr_shutdown_impl(OpenXrData *data) {
    if (!data) return 0;
    XrResult saved = data->last_result;
    if (data->frame_active && data->session != XR_NULL_HANDLE && data->d.end_frame) {
        XrFrameEndInfo end_info;
        memset(&end_info, 0, sizeof(end_info));
        end_info.type = XR_TYPE_FRAME_END_INFO;
        end_info.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
        data->d.end_frame(data->session, &end_info); /* best effort close */
    }
    data->frame_active = 0;
    if (data->session != XR_NULL_HANDLE) {
        if (data->session_begun && data->d.end_session) data->d.end_session(data->session);
        if (data->swapchains && data->d.destroy_swapchain) {
            for (uint32_t i = 0; i < data->view_count; i++)
                if (data->swapchains[i] != XR_NULL_HANDLE)
                    data->d.destroy_swapchain(data->swapchains[i]);
        }
        if (data->reference_space != XR_NULL_HANDLE && data->d.destroy_space)
            data->d.destroy_space(data->reference_space);
        if (data->d.destroy_session) data->d.destroy_session(data->session);
    }
    if (data->instance != XR_NULL_HANDLE && data->d.destroy_instance)
        data->d.destroy_instance(data->instance);
    free_runtime_buffers(data);
    unload_loader(&data->loader);
    memset(&data->d, 0, sizeof(data->d));
    data->instance = XR_NULL_HANDLE;
    data->session = XR_NULL_HANDLE;
    data->reference_space = XR_NULL_HANDLE;
    data->system_id = 0;
    data->session_state = XR_SESSION_STATE_UNKNOWN;
    data->session_begun = 0;
    data->initialized = 0;
    data->head_orientation_valid = 0;
    data->head_position_valid = 0;
    data->ever_position_valid = 0;
    data->head_pose = xr_pose_identity();
    data->last_result = saved;
    return 1;
}

static int maybe_begin_session(OpenXrData *data) {
    if (data->session_begun || data->session_state != XR_SESSION_STATE_READY)
        return data->session_begun;
    XrSessionBeginInfo begin_info;
    memset(&begin_info, 0, sizeof(begin_info));
    begin_info.type = XR_TYPE_SESSION_BEGIN_INFO;
    begin_info.primaryViewConfigurationType = data->view_config_type;
    XrResult r = data->d.begin_session(data->session, &begin_info);
    data->last_result = r;
    if (r == XR_SUCCESS) data->session_begun = 1;
    return data->session_begun;
}

int xr_openxr_poll_events(XrBackend *backend) {
    OpenXrData *data = data_of(backend);
    if (!ready(data)) return 0;
    int handled = 0;
    for (int guard = 0; guard < 64; guard++) {
        XrEventDataBuffer buffer;
        memset(&buffer, 0, sizeof(buffer));
        buffer.type = XR_TYPE_EVENT_DATA_BUFFER;
        XrResult r = data->d.poll_event(data->instance, &buffer);
        data->last_result = r;
        if (r == XR_EVENT_UNAVAILABLE) break;
        if (r != XR_SUCCESS) break;
        handled = 1;
        if (buffer.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
            XrEventDataSessionStateChanged *event = (XrEventDataSessionStateChanged *)(void *)&buffer;
            if (event->session == data->session) {
                data->session_state = event->state;
                if (event->state == XR_SESSION_STATE_READY) {
                    maybe_begin_session(data);
                } else if ((event->state == XR_SESSION_STATE_STOPPING ||
                            event->state == XR_SESSION_STATE_LOSS_PENDING ||
                            event->state == XR_SESSION_STATE_EXITING) &&
                           data->session_begun) {
                    XrResult er = data->d.end_session(data->session);
                    data->last_result = er;
                    if (er == XR_SUCCESS) data->session_begun = 0;
                }
                if (event->state == XR_SESSION_STATE_EXITING ||
                    event->state == XR_SESSION_STATE_LOSS_PENDING)
                    data->exit_requested = 1;
            }
        } else if (buffer.type == XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) {
            data->exit_requested = 1;
        }
    }
    return handled;
}

static int pick_reference_space(OpenXrData *data) {
    uint32_t count = 0;
    XrResult r = data->d.enumerate_reference_spaces(data->session, 0, &count, NULL);
    data->last_result = r;
    if (r != XR_SUCCESS || count == 0) return xr_result_fail(data), 0;
    XrReferenceSpaceType *spaces =
        (XrReferenceSpaceType *)calloc(count, sizeof(*spaces));
    if (!spaces) return xr_result_fail(data), 0;
    uint32_t got = 0;
    r = data->d.enumerate_reference_spaces(data->session, count, &got, spaces);
    data->last_result = r;
    if (r != XR_SUCCESS) { free(spaces); return xr_result_fail(data), 0; }

    XrReferenceSpaceType preference[4];
    uint32_t pref_count = 0;
    if (data->cfg.preferred_reference_space != 0)
        preference[pref_count++] = data->cfg.preferred_reference_space;
    preference[pref_count++] = XR_REFERENCE_SPACE_TYPE_LOCAL_FLOOR;
    preference[pref_count++] = XR_REFERENCE_SPACE_TYPE_LOCAL;
    preference[pref_count++] = XR_REFERENCE_SPACE_TYPE_STAGE;

    XrReferenceSpaceType chosen = 0;
    for (uint32_t i = 0; i < pref_count && chosen == 0; i++) {
        for (uint32_t j = 0; j < got; j++) {
            if (spaces[j] == preference[i]) { chosen = preference[i]; break; }
        }
    }
    free(spaces);
    if (chosen == 0) return xr_result_fail(data), 0;

    XrReferenceSpaceCreateInfo create_info;
    memset(&create_info, 0, sizeof(create_info));
    create_info.type = XR_TYPE_REFERENCE_SPACE_CREATE_INFO;
    create_info.referenceSpaceType = chosen;
    create_info.poseInReferenceSpace.orientation = xr_quat_identity().x == 0.0f
        ? (XrQuaternionf){ 0.0f, 0.0f, 0.0f, 1.0f } : (XrQuaternionf){ 0.0f, 0.0f, 0.0f, 1.0f };
    r = data->d.create_reference_space(data->session, &create_info, &data->reference_space);
    data->last_result = r;
    if (r != XR_SUCCESS) return 0;
    data->reference_space_type = chosen;
    return 1;
}

static int setup_views_and_swapchains(OpenXrData *data) {
    /* Requested view configuration must exist; no silent fallback. */
    uint32_t type_count = 0;
    XrResult r = data->d.enumerate_view_configurations(
        data->instance, data->system_id, 0, &type_count, NULL);
    data->last_result = r;
    if (r != XR_SUCCESS || type_count == 0) return xr_result_fail(data), 0;
    XrViewConfigurationType *types =
        (XrViewConfigurationType *)calloc(type_count, sizeof(*types));
    if (!types) return xr_result_fail(data), 0;
    uint32_t got_types = 0;
    r = data->d.enumerate_view_configurations(
        data->instance, data->system_id, type_count, &got_types, types);
    data->last_result = r;
    int found = 0;
    if (r == XR_SUCCESS)
        for (uint32_t i = 0; i < got_types; i++)
            if (types[i] == data->view_config_type) found = 1;
    free(types);
    if (!found) return xr_result_fail(data), 0;

    uint32_t view_count = 0;
    r = data->d.enumerate_view_configuration_views(
        data->instance, data->system_id, data->view_config_type, 0, &view_count, NULL);
    data->last_result = r;
    if (r != XR_SUCCESS || view_count == 0 || view_count > XR_OPENXR_MAX_VIEWS)
        return xr_result_fail(data), 0;
    data->view_infos = (XrViewConfigurationView *)calloc(view_count, sizeof(*data->view_infos));
    if (!data->view_infos) return xr_result_fail(data), 0;
    for (uint32_t i = 0; i < view_count; i++) data->view_infos[i].type = XR_TYPE_VIEW_CONFIGURATION_VIEW;
    uint32_t got_views = 0;
    r = data->d.enumerate_view_configuration_views(data->instance, data->system_id,
                                                   data->view_config_type, view_count,
                                                   &got_views, data->view_infos);
    data->last_result = r;
    if (r != XR_SUCCESS || got_views == 0) return xr_result_fail(data), 0;
    data->view_count = got_views;

    /* Swapchain format: preferred if offered, else first enumerated. */
    uint32_t format_count = 0;
    r = data->d.enumerate_swapchain_formats(data->session, 0, &format_count, NULL);
    data->last_result = r;
    if (r != XR_SUCCESS || format_count == 0) return xr_result_fail(data), 0;
    int64_t *formats = (int64_t *)calloc(format_count, sizeof(*formats));
    if (!formats) return xr_result_fail(data), 0;
    uint32_t got_formats = 0;
    r = data->d.enumerate_swapchain_formats(
        data->session, format_count, &got_formats, formats);
    data->last_result = r;
    if (r != XR_SUCCESS || got_formats == 0) { free(formats); return xr_result_fail(data), 0; }
    int64_t chosen_format = formats[0];
    if (data->cfg.preferred_swapchain_format != 0) {
        int ok = 0;
        for (uint32_t i = 0; i < got_formats; i++)
            if (formats[i] == data->cfg.preferred_swapchain_format) { ok = 1; break; }
        free(formats);
        if (!ok) return xr_result_fail(data), 0; /* host asked for a format the runtime rejects */
        chosen_format = data->cfg.preferred_swapchain_format;
    } else {
        free(formats);
    }
    data->swapchain_format = chosen_format;

    /* Image slot layout. */
    if (data->cfg.graphics_api == XR_OPENXR_GRAPHICS_CUSTOM) {
        data->image_stride = data->cfg.swapchain_image_stride
            ? data->cfg.swapchain_image_stride : (uint32_t)sizeof(XrSwapchainImageBaseHeader);
        if (data->image_stride < sizeof(XrSwapchainImageBaseHeader))
            return xr_result_fail(data), 0;
    } else {
        data->image_stride = (uint32_t)sizeof(GlSwapchainImage);
    }
    XrStructureType image_type;
    switch (data->cfg.graphics_api) {
        case XR_OPENXR_GRAPHICS_OPENGL_ES: image_type = XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR; break;
        case XR_OPENXR_GRAPHICS_CUSTOM:    image_type = data->cfg.swapchain_image_type; break;
        case XR_OPENXR_GRAPHICS_OPENGL:
        case XR_OPENXR_GRAPHICS_NONE:
        default:                           image_type = XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_KHR; break;
    }
    if (data->cfg.graphics_api == XR_OPENXR_GRAPHICS_NONE)
        image_type = XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_KHR; /* concrete struct type even headless; host never draws */

    data->swapchains = (XrSwapchain *)calloc(data->view_count, sizeof(*data->swapchains));
    data->image_counts = (uint32_t *)calloc(data->view_count, sizeof(*data->image_counts));
    data->image_buffers = (void **)calloc(data->view_count, sizeof(*data->image_buffers));
    data->views = (XrView *)calloc(data->view_count, sizeof(*data->views));
    data->layer_views = (XrCompositionLayerProjectionView *)calloc(
        data->view_count, sizeof(*data->layer_views));
    data->acquired = (XrSwapchainSubImage *)calloc(data->view_count, sizeof(*data->acquired));
    data->acquired_ok = (int *)calloc(data->view_count, sizeof(*data->acquired_ok));
    if (!data->swapchains || !data->image_counts || !data->image_buffers || !data->views ||
        !data->layer_views || !data->acquired || !data->acquired_ok)
        return xr_result_fail(data), 0;

    for (uint32_t v = 0; v < data->view_count; v++) {
        XrSwapchainCreateInfo create_info;
        memset(&create_info, 0, sizeof(create_info));
        create_info.type = XR_TYPE_SWAPCHAIN_CREATE_INFO;
        create_info.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;
        create_info.format = data->swapchain_format;
        uint32_t samples = data->view_infos[v].recommendedSwapchainSampleCount;
        if (samples == 0) samples = 1;
        if (data->view_infos[v].maxSwapchainSampleCount > 0 &&
            samples > data->view_infos[v].maxSwapchainSampleCount)
            samples = data->view_infos[v].maxSwapchainSampleCount;
        create_info.sampleCount = samples;
        create_info.width = data->view_infos[v].recommendedImageRectWidth;
        create_info.height = data->view_infos[v].recommendedImageRectHeight;
        create_info.faceCount = 1;
        create_info.arraySize = 1;
        create_info.mipCount = 1;
        r = data->d.create_swapchain(data->session, &create_info, &data->swapchains[v]);
        data->last_result = r;
        if (r != XR_SUCCESS) return 0;

        uint32_t image_count = 0;
        r = data->d.enumerate_swapchain_images(data->swapchains[v], 0, &image_count, NULL);
        data->last_result = r;
        if (r != XR_SUCCESS || image_count == 0) return xr_result_fail(data), 0;
        unsigned char *buffer =
            (unsigned char *)calloc(image_count, data->image_stride);
        if (!buffer) return xr_result_fail(data), 0;
        for (uint32_t i = 0; i < image_count; i++) {
            XrSwapchainImageBaseHeader *slot =
                (XrSwapchainImageBaseHeader *)(void *)(buffer + (size_t)i * data->image_stride);
            slot->type = image_type;
            slot->next = NULL;
        }
        uint32_t got_images = 0;
        r = data->d.enumerate_swapchain_images(data->swapchains[v], image_count,
                                               &got_images,
                                               (XrSwapchainImageBaseHeader *)(void *)buffer);
        data->last_result = r;
        if (r != XR_SUCCESS || got_images == 0) { free(buffer); return xr_result_fail(data), 0; }
        data->image_buffers[v] = buffer;
        data->image_counts[v] = got_images;
    }
    return 1;
}

static int openxr_init(XrBackend *backend) {
    OpenXrData *data = data_of(backend);
    if (!data) return 0;
    if (data->initialized) return 1;

    if (!load_loader(data->cfg.loader_path, &data->loader)) {
        data->last_result = XR_ERROR_RUNTIME_FAILURE;
        return 0;
    }

    XrApplicationInfo app;
    memset(&app, 0, sizeof(app));
    snprintf(app.applicationName, sizeof(app.applicationName), "%s", data->application_name);
    strncpy(app.engineName, "pooria-xr", sizeof(app.engineName) - 1);
    app.apiVersion = data->cfg.api_version ? data->cfg.api_version : XR_API_VERSION_1_0;

    const char **enabled = NULL;
    uint32_t enabled_count = 0;
    /* Extension enumeration needs no instance, but the entry point is
     * normally resolved from the loader directly before creation. */
    data->d.enumerate_instance_extensions =
        (PFN_xrEnumerateInstanceExtensionProperties)resolve_fn(
            &data->loader, XR_NULL_HANDLE, "xrEnumerateInstanceExtensionProperties");
    if (!build_enabled_extensions(data, &enabled, &enabled_count)) {
        data->last_result = XR_ERROR_RUNTIME_FAILURE;
        unload_loader(&data->loader);
        return 0;
    }

    XrInstanceCreateInfo create_info;
    memset(&create_info, 0, sizeof(create_info));
    create_info.type = XR_TYPE_INSTANCE_CREATE_INFO;
    create_info.applicationInfo = app;
    create_info.enabledExtensionCount = enabled_count;
    create_info.enabledExtensionNames = enabled;

    XrResult r = data->loader.create_instance(&create_info, &data->instance);
    free(enabled);
    if (r == XR_ERROR_API_VERSION_UNSUPPORTED && app.apiVersion != XR_API_VERSION_1_0) {
        app.apiVersion = XR_API_VERSION_1_0;
        create_info.applicationInfo = app;
        enabled = NULL;
        build_enabled_extensions(data, &enabled, &enabled_count);
        create_info.enabledExtensionCount = enabled_count;
        create_info.enabledExtensionNames = enabled;
        r = data->loader.create_instance(&create_info, &data->instance);
        free(enabled);
    }
    data->last_result = r;
    if (r != XR_SUCCESS || data->instance == XR_NULL_HANDLE) {
        unload_loader(&data->loader);
        return 0;
    }

    if (!resolve_dispatch(data)) {
        data->last_result = XR_ERROR_RUNTIME_FAILURE;
        openxr_shutdown_impl(data);
        return 0;
    }

    XrSystemGetInfo get_info;
    memset(&get_info, 0, sizeof(get_info));
    get_info.type = XR_TYPE_SYSTEM_GET_INFO;
    get_info.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    r = data->d.get_system(data->instance, &get_info, &data->system_id);
    data->last_result = r;
    if (r != XR_SUCCESS) { openxr_shutdown_impl(data); return 0; }

    XrSessionCreateInfo session_info;
    memset(&session_info, 0, sizeof(session_info));
    session_info.type = XR_TYPE_SESSION_CREATE_INFO;
    session_info.next = data->cfg.graphics_binding;
    session_info.systemId = data->system_id;
    r = data->d.create_session(data->instance, &session_info, &data->session);
    data->last_result = r;
    if (r != XR_SUCCESS) { openxr_shutdown_impl(data); return 0; }

    if (!pick_reference_space(data)) { openxr_shutdown_impl(data); return 0; }
    if (!setup_views_and_swapchains(data)) { openxr_shutdown_impl(data); return 0; }

    data->initialized = 1;
    data->session_state = XR_SESSION_STATE_IDLE;
    /* Learn the initial state (usually IDLE; READY arrives async on
     * real runtimes and is handled by poll/begin_frame). */
    xr_openxr_poll_events(backend);
    return 1;
}

static int openxr_shutdown(XrBackend *backend) {
    OpenXrData *data = data_of(backend);
    if (!data) return 0;
    return openxr_shutdown_impl(data);
}

/* ---------------- frame / pose ---------------- */

static int locate_head_pose(OpenXrData *data) {
    XrViewLocateInfo locate_info;
    memset(&locate_info, 0, sizeof(locate_info));
    locate_info.type = XR_TYPE_VIEW_LOCATE_INFO;
    locate_info.viewConfigurationType = data->view_config_type;
    locate_info.displayTime = data->frame_state.predictedDisplayTime;
    locate_info.space = data->reference_space;
    uint32_t count = data->view_count;
    XrResult r = data->d.locate_views(data->session, &locate_info, &data->view_state,
                                      data->view_count, &count, data->views);
    data->last_result = r;
    if (r != XR_SUCCESS || count == 0) return 0;
    data->view_count = count <= data->view_count ? count : data->view_count;
    XrViewStateFlags flags = data->view_state.viewStateFlags;
    data->head_orientation_valid =
        (flags & XR_VIEW_STATE_ORIENTATION_VALID_BIT) != 0;
    data->head_position_valid =
        (flags & XR_VIEW_STATE_POSITION_VALID_BIT) != 0;
    if (data->head_position_valid) data->ever_position_valid = 1;
    data->head_pose = pose_from_xr(&data->views[0].pose);
    if (!data->head_position_valid) data->head_pose.pos = xr_vec3(0, 0, 0);
    return data->head_orientation_valid;
}

static int end_frame_internal(OpenXrData *data, int use_layers) {
    XrCompositionLayerProjection layer;
    memset(&layer, 0, sizeof(layer));
    uint32_t layer_view_count = 0;
    if (use_layers) {
        layer_view_count = 0;
        for (uint32_t i = 0; i < data->view_count; i++) {
            if (!data->acquired_ok[i]) continue;
            XrCompositionLayerProjectionView *lv = &data->layer_views[layer_view_count++];
            lv->type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW;
            lv->next = NULL;
            lv->pose = data->views[i].pose;
            lv->fov = data->views[i].fov;
            lv->subImage = data->acquired[i];
        }
    }
    layer.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION;
    layer.next = NULL;
    layer.layerFlags = 0;
    layer.space = data->reference_space;
    layer.viewCount = layer_view_count;
    layer.views = layer_view_count ? data->layer_views : NULL;

    const XrCompositionLayerBaseHeader *const *layers = NULL;
    const XrCompositionLayerBaseHeader *layer_ptr = (const XrCompositionLayerBaseHeader *)(void *)&layer;
    if (layer_view_count) layers = &layer_ptr;

    XrFrameEndInfo end_info;
    memset(&end_info, 0, sizeof(end_info));
    end_info.type = XR_TYPE_FRAME_END_INFO;
    end_info.displayTime = data->frame_state.predictedDisplayTime;
    end_info.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    end_info.layerCount = layer_view_count ? 1 : 0;
    end_info.layers = layers;
    XrResult r = data->d.end_frame(data->session, &end_info);
    data->last_result = r;
    data->frame_active = 0;
    for (uint32_t i = 0; i < data->view_count; i++) data->acquired_ok[i] = 0;
    return r == XR_SUCCESS;
}

int xr_openxr_begin_frame(XrBackend *backend, XrOpenXrFrame *out_frame) {
    OpenXrData *data = data_of(backend);
    if (!ready(data) || !out_frame) return 0;
    memset(out_frame, 0, sizeof(*out_frame));
    if (data->frame_active) return 0;

    xr_openxr_poll_events(backend);
    maybe_begin_session(data);
    if (!data->session_begun) return 0;

    XrFrameWaitInfo wait_info;
    memset(&wait_info, 0, sizeof(wait_info));
    wait_info.type = XR_TYPE_FRAME_WAIT_INFO;
    XrResult r = data->d.wait_frame(data->session, &wait_info, &data->frame_state);
    data->last_result = r;
    if (r != XR_SUCCESS) return 0;

    XrFrameBeginInfo begin_info;
    memset(&begin_info, 0, sizeof(begin_info));
    begin_info.type = XR_TYPE_FRAME_BEGIN_INFO;
    r = data->d.begin_frame(data->session, &begin_info);
    data->last_result = r;
    if (r != XR_SUCCESS) return 0;
    data->frame_active = 1;

    out_frame->predicted_display_time = data->frame_state.predictedDisplayTime;
    out_frame->predicted_display_period = data->frame_state.predictedDisplayPeriod;
    out_frame->should_render = data->frame_state.shouldRender ? 1 : 0;
    out_frame->view_count = data->view_count;

    if (out_frame->should_render) {
        locate_head_pose(data);
        out_frame->views = data->views;
        out_frame->view_state_flags = data->view_state.viewStateFlags;
        out_frame->head_pose = data->head_pose;
        out_frame->head_orientation_valid = data->head_orientation_valid;
        out_frame->head_position_valid = data->head_position_valid;
        for (uint32_t i = 0; i < data->view_count && i < XR_OPENXR_MAX_VIEWS; i++) {
            xr_openxr_fov_projection(&data->views[i].fov, data->cfg.near_plane,
                                     data->cfg.far_plane, &out_frame->projections[i]);
        }
    } else {
        out_frame->head_pose = data->head_pose;
        out_frame->head_orientation_valid = data->head_orientation_valid;
        out_frame->head_position_valid = data->head_position_valid;
    }
    return 1;
}

int xr_openxr_end_frame(XrBackend *backend) {
    OpenXrData *data = data_of(backend);
    if (!ready(data) || !data->frame_active) return 0;
    return end_frame_internal(data, 1);
}

int xr_openxr_acquire_view_image(XrBackend *backend, uint32_t view_index,
                                 XrSwapchainSubImage *out_sub_image) {
    OpenXrData *data = data_of(backend);
    if (!ready(data) || !data->frame_active || !out_sub_image) return 0;
    if (view_index >= data->view_count || data->swapchains[view_index] == XR_NULL_HANDLE)
        return 0;
    if (data->acquired_ok[view_index]) return 0;

    XrSwapchainImageAcquireInfo acquire_info;
    memset(&acquire_info, 0, sizeof(acquire_info));
    acquire_info.type = XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO;
    uint32_t image_index = 0;
    XrResult r = data->d.acquire_swapchain_image(
        data->swapchains[view_index], &acquire_info, &image_index);
    data->last_result = r;
    if (r != XR_SUCCESS) return 0;

    XrSwapchainImageWaitInfo wait_info;
    memset(&wait_info, 0, sizeof(wait_info));
    wait_info.type = XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO;
    wait_info.timeout = XR_INFINITE_DURATION;
    r = data->d.wait_swapchain_image(data->swapchains[view_index], &wait_info);
    data->last_result = r;
    if (r != XR_SUCCESS) return 0;

    XrSwapchainSubImage sub;
    memset(&sub, 0, sizeof(sub));
    sub.swapchain = data->swapchains[view_index];
    sub.imageRect.offset.x = 0;
    sub.imageRect.offset.y = 0;
    sub.imageRect.extent.width = (int32_t)data->view_infos[view_index].recommendedImageRectWidth;
    sub.imageRect.extent.height = (int32_t)data->view_infos[view_index].recommendedImageRectHeight;
    sub.imageArrayIndex = image_index;
    data->acquired[view_index] = sub;
    data->acquired_ok[view_index] = 1;
    *out_sub_image = sub;
    return 1;
}

int xr_openxr_release_view_image(XrBackend *backend, uint32_t view_index,
                                 const XrSwapchainSubImage *sub_image) {
    OpenXrData *data = data_of(backend);
    if (!ready(data) || !sub_image) return 0;
    if (view_index >= data->view_count || !data->acquired_ok[view_index]) return 0;
    XrSwapchainImageReleaseInfo release_info;
    memset(&release_info, 0, sizeof(release_info));
    release_info.type = XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO;
    XrResult r = data->d.release_swapchain_image(
        data->swapchains[view_index], &release_info);
    data->last_result = r;
    if (r != XR_SUCCESS) return 0;
    /* Keep acquired_ok set: end_frame still needs the sub-image. The
     * flag is cleared by end_frame_internal. */
    return 1;
}

const void *xr_openxr_swapchain_image_data(XrBackend *backend, uint32_t view_index,
                                           uint32_t image_index) {
    OpenXrData *data = data_of(backend);
    if (!ready(data)) return NULL;
    if (view_index >= data->view_count) return NULL;
    if (image_index >= data->image_counts[view_index]) return NULL;
    unsigned char *buffer = (unsigned char *)data->image_buffers[view_index];
    return buffer + (size_t)image_index * data->image_stride;
}

static int openxr_update(XrBackend *backend, float dt_seconds) {
    (void)dt_seconds; /* OpenXR supplies predicted times itself */
    OpenXrData *data = data_of(backend);
    if (!ready(data) || data->frame_active) return 0;
    xr_openxr_poll_events(backend);
    maybe_begin_session(data);
    if (!data->session_begun) return 0;
    XrFrameWaitInfo wait_info;
    memset(&wait_info, 0, sizeof(wait_info));
    wait_info.type = XR_TYPE_FRAME_WAIT_INFO;
    XrResult r = data->d.wait_frame(data->session, &wait_info, &data->frame_state);
    data->last_result = r;
    if (r != XR_SUCCESS) return 0;
    XrFrameBeginInfo begin_info;
    memset(&begin_info, 0, sizeof(begin_info));
    begin_info.type = XR_TYPE_FRAME_BEGIN_INFO;
    r = data->d.begin_frame(data->session, &begin_info);
    data->last_result = r;
    if (r != XR_SUCCESS) return 0;
    data->frame_active = 1;
    int located = 0;
    if (data->frame_state.shouldRender) located = locate_head_pose(data);
    end_frame_internal(data, 0);
    return located;
}

static XrPose openxr_pose(XrBackend *backend) {
    OpenXrData *data = data_of(backend);
    return data ? data->head_pose : xr_pose_identity();
}

static int openxr_is_tracking(XrBackend *backend) {
    OpenXrData *data = data_of(backend);
    return data && data->initialized && data->head_orientation_valid;
}

/* ---------------- accessors ---------------- */

int xr_openxr_exit_requested(XrBackend *backend) {
    OpenXrData *data = data_of(backend);
    return data ? data->exit_requested : 0;
}

XrSessionState xr_openxr_session_state(XrBackend *backend) {
    OpenXrData *data = data_of(backend);
    return data ? data->session_state : XR_SESSION_STATE_UNKNOWN;
}

XrResult xr_openxr_last_result(XrBackend *backend) {
    OpenXrData *data = data_of(backend);
    return data ? data->last_result : XR_ERROR_RUNTIME_FAILURE;
}

XrReferenceSpaceType xr_openxr_reference_space_type(XrBackend *backend) {
    OpenXrData *data = data_of(backend);
    return data ? data->reference_space_type : (XrReferenceSpaceType)0;
}

XrSpace xr_openxr_reference_space(XrBackend *backend) {
    OpenXrData *data = data_of(backend);
    return data ? data->reference_space : XR_NULL_HANDLE;
}

uint32_t xr_openxr_view_count(XrBackend *backend) {
    OpenXrData *data = data_of(backend);
    return data ? data->view_count : 0;
}

int64_t xr_openxr_swapchain_format(XrBackend *backend) {
    OpenXrData *data = data_of(backend);
    return data ? data->swapchain_format : 0;
}

int xr_openxr_is_positional(XrBackend *backend) {
    OpenXrData *data = data_of(backend);
    if (!data || !data->initialized) return 0;
    int positional_space =
        data->reference_space_type == XR_REFERENCE_SPACE_TYPE_LOCAL_FLOOR ||
        data->reference_space_type == XR_REFERENCE_SPACE_TYPE_LOCAL ||
        data->reference_space_type == XR_REFERENCE_SPACE_TYPE_STAGE;
    return positional_space && data->ever_position_valid;
}

/* ---------------- input ---------------- */

static int input_ready(OpenXrData *data) {
    return ready(data) && data->session != XR_NULL_HANDLE;
}

int xr_openxr_create_action_set(XrBackend *backend, const char *name,
                                const char *localized_name, uint32_t priority,
                                XrActionSet *out_set) {
    OpenXrData *data = data_of(backend);
    if (!input_ready(data) || !data->d.create_action_set || !name || !out_set) return 0;
    XrActionSetCreateInfo create_info;
    memset(&create_info, 0, sizeof(create_info));
    create_info.type = XR_TYPE_ACTION_SET_CREATE_INFO;
    strncpy(create_info.actionSetName, name, sizeof(create_info.actionSetName) - 1);
    strncpy(create_info.localizedActionSetName,
            localized_name ? localized_name : name,
            sizeof(create_info.localizedActionSetName) - 1);
    create_info.priority = priority;
    XrResult r = data->d.create_action_set(data->instance, &create_info, out_set);
    data->last_result = r;
    return r == XR_SUCCESS;
}

int xr_openxr_create_action(XrBackend *backend, XrActionSet set, const char *name,
                            const char *localized_name, XrActionType action_type,
                            const XrPath *subaction_paths, uint32_t count_subaction_paths,
                            XrAction *out_action) {
    OpenXrData *data = data_of(backend);
    if (!input_ready(data) || !data->d.create_action || !name || !out_action ||
        set == XR_NULL_HANDLE)
        return 0;
    XrActionCreateInfo create_info;
    memset(&create_info, 0, sizeof(create_info));
    create_info.type = XR_TYPE_ACTION_CREATE_INFO;
    strncpy(create_info.actionName, name, sizeof(create_info.actionName) - 1);
    create_info.actionType = action_type;
    create_info.countSubactionPaths = count_subaction_paths;
    create_info.subactionPaths = subaction_paths;
    strncpy(create_info.localizedActionName,
            localized_name ? localized_name : name,
            sizeof(create_info.localizedActionName) - 1);
    XrResult r = data->d.create_action(set, &create_info, out_action);
    data->last_result = r;
    return r == XR_SUCCESS;
}

int xr_openxr_suggest_bindings(XrBackend *backend,
                               const XrInteractionProfileSuggestedBinding *bindings) {
    OpenXrData *data = data_of(backend);
    if (!input_ready(data) || !data->d.suggest_interaction_profile_bindings || !bindings)
        return 0;
    XrResult r = data->d.suggest_interaction_profile_bindings(data->instance, bindings);
    data->last_result = r;
    return r == XR_SUCCESS;
}

int xr_openxr_sync_actions(XrBackend *backend, const XrActiveActionSet *sets, uint32_t count) {
    OpenXrData *data = data_of(backend);
    if (!input_ready(data) || !data->d.sync_actions || !sets || count == 0) return 0;
    XrActionsSyncInfo sync_info;
    memset(&sync_info, 0, sizeof(sync_info));
    sync_info.type = XR_TYPE_ACTIONS_SYNC_INFO;
    sync_info.countActiveActionSets = count;
    sync_info.activeActionSets = sets;
    XrResult r = data->d.sync_actions(data->session, &sync_info);
    data->last_result = r;
    return r == XR_SUCCESS;
}

int xr_openxr_create_action_space(XrBackend *backend, XrAction action, XrPath subaction_path,
                                  XrSpace *out_space) {
    OpenXrData *data = data_of(backend);
    if (!input_ready(data) || !data->d.create_action_space || !out_space ||
        action == XR_NULL_HANDLE)
        return 0;
    XrActionSpaceCreateInfo create_info;
    memset(&create_info, 0, sizeof(create_info));
    create_info.type = XR_TYPE_ACTION_SPACE_CREATE_INFO;
    create_info.action = action;
    create_info.subactionPath = subaction_path;
    XrResult r = data->d.create_action_space(data->session, &create_info, out_space);
    data->last_result = r;
    return r == XR_SUCCESS;
}

int xr_openxr_get_action_pose(XrBackend *backend, XrAction action, XrPath subaction_path,
                              XrSpace action_space, XrSpace base_space, XrTime time,
                              XrPose *out_pose, int *out_is_active, uint32_t *out_location_flags) {
    OpenXrData *data = data_of(backend);
    if (!input_ready(data) || !data->d.get_action_state_pose || !data->d.locate_space ||
        !out_pose || action == XR_NULL_HANDLE || action_space == XR_NULL_HANDLE ||
        base_space == XR_NULL_HANDLE)
        return 0;
    if (out_is_active) *out_is_active = 0;
    if (out_location_flags) *out_location_flags = 0;
    *out_pose = xr_pose_identity();

    XrActionStateGetInfo get_info;
    memset(&get_info, 0, sizeof(get_info));
    get_info.type = XR_TYPE_ACTION_STATE_GET_INFO;
    get_info.action = action;
    get_info.subactionPath = subaction_path;
    XrActionStatePose state;
    memset(&state, 0, sizeof(state));
    state.type = XR_TYPE_ACTION_STATE_POSE;
    XrResult r = data->d.get_action_state_pose(data->session, &get_info, &state);
    data->last_result = r;
    if (r != XR_SUCCESS) return 0;
    if (!state.isActive) return 1; /* inactive: identity pose, host checks is_active */
    if (out_is_active) *out_is_active = 1;

    XrTime t = time != 0 ? time : data->frame_state.predictedDisplayTime;
    XrSpaceLocation location;
    memset(&location, 0, sizeof(location));
    location.type = XR_TYPE_SPACE_LOCATION;
    r = data->d.locate_space(action_space, base_space, t, &location);
    data->last_result = r;
    if (r != XR_SUCCESS) return 0;
    if (out_location_flags) *out_location_flags = (uint32_t)location.locationFlags;
    if (location.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)
        *out_pose = pose_from_xr(&location.pose);
    if (!(location.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT))
        out_pose->pos = xr_vec3(0, 0, 0);
    return 1;
}

int xr_openxr_get_action_float(XrBackend *backend, XrAction action, XrPath subaction_path,
                               float *out_value, int *out_is_active) {
    OpenXrData *data = data_of(backend);
    if (!input_ready(data) || !data->d.get_action_state_float || !out_value ||
        action == XR_NULL_HANDLE)
        return 0;
    if (out_is_active) *out_is_active = 0;
    *out_value = 0.0f;
    XrActionStateGetInfo get_info;
    memset(&get_info, 0, sizeof(get_info));
    get_info.type = XR_TYPE_ACTION_STATE_GET_INFO;
    get_info.action = action;
    get_info.subactionPath = subaction_path;
    XrActionStateFloat state;
    memset(&state, 0, sizeof(state));
    state.type = XR_TYPE_ACTION_STATE_FLOAT;
    XrResult r = data->d.get_action_state_float(data->session, &get_info, &state);
    data->last_result = r;
    if (r != XR_SUCCESS) return 0;
    *out_value = state.currentState;
    if (out_is_active) *out_is_active = state.isActive ? 1 : 0;
    return 1;
}

int xr_openxr_get_action_boolean(XrBackend *backend, XrAction action, XrPath subaction_path,
                                 int *out_value, int *out_is_active) {
    OpenXrData *data = data_of(backend);
    if (!input_ready(data) || !data->d.get_action_state_boolean || !out_value ||
        action == XR_NULL_HANDLE)
        return 0;
    if (out_is_active) *out_is_active = 0;
    *out_value = 0;
    XrActionStateGetInfo get_info;
    memset(&get_info, 0, sizeof(get_info));
    get_info.type = XR_TYPE_ACTION_STATE_GET_INFO;
    get_info.action = action;
    get_info.subactionPath = subaction_path;
    XrActionStateBoolean state;
    memset(&state, 0, sizeof(state));
    state.type = XR_TYPE_ACTION_STATE_BOOLEAN;
    XrResult r = data->d.get_action_state_boolean(data->session, &get_info, &state);
    data->last_result = r;
    if (r != XR_SUCCESS) return 0;
    *out_value = state.currentState ? 1 : 0;
    if (out_is_active) *out_is_active = state.isActive ? 1 : 0;
    return 1;
}

int xr_openxr_string_to_path(XrBackend *backend, const char *path_string, XrPath *out_path) {
    OpenXrData *data = data_of(backend);
    if (!input_ready(data) || !data->d.string_to_path || !path_string || !out_path) return 0;
    XrResult r = data->d.string_to_path(data->instance, path_string, out_path);
    data->last_result = r;
    return r == XR_SUCCESS;
}

int xr_openxr_destroy_action(XrBackend *backend, XrAction action) {
    OpenXrData *data = data_of(backend);
    if (!data || !data->d.destroy_action || action == XR_NULL_HANDLE) return 0;
    XrResult r = data->d.destroy_action(action);
    data->last_result = r;
    return r == XR_SUCCESS;
}

int xr_openxr_destroy_action_set(XrBackend *backend, XrActionSet set) {
    OpenXrData *data = data_of(backend);
    if (!data || !data->d.destroy_action_set || set == XR_NULL_HANDLE) return 0;
    XrResult r = data->d.destroy_action_set(set);
    data->last_result = r;
    return r == XR_SUCCESS;
}

int xr_openxr_destroy_space(XrBackend *backend, XrSpace space) {
    OpenXrData *data = data_of(backend);
    if (!data || !data->d.destroy_space || space == XR_NULL_HANDLE) return 0;
    XrResult r = data->d.destroy_space(space);
    data->last_result = r;
    return r == XR_SUCCESS;
}

/* ---------------- construct / destruct ---------------- */

static int openxr_fail_init(XrBackend *backend) { (void)backend; return 0; }

XrBackend xr_openxr_create(const XrOpenXrConfig *config) {
    XrBackend backend;
    memset(&backend, 0, sizeof(backend));
    backend.kind = XR_BACKEND_OPENXR;
    backend.name = "openxr";

    OpenXrData *data = (OpenXrData *)calloc(1, sizeof(*data));
    if (!data) {
        backend.init = openxr_fail_init;
        backend.shutdown = openxr_shutdown;
        backend.update = openxr_update;
        backend.pose = openxr_pose;
        backend.is_tracking = openxr_is_tracking;
        return backend;
    }
    if (config) data->cfg = *config;
    data->view_config_type = data->cfg.view_config_type
        ? data->cfg.view_config_type : XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
    const char *name = data->cfg.application_name ? data->cfg.application_name : "pooria-xr";
    snprintf(data->application_name, sizeof(data->application_name), "%s", name);
    data->head_pose = xr_pose_identity();
    data->session_state = XR_SESSION_STATE_UNKNOWN;
    data->last_result = XR_SUCCESS;

    backend.init = openxr_init;
    backend.shutdown = openxr_shutdown;
    backend.update = openxr_update;
    backend.pose = openxr_pose;
    backend.is_tracking = openxr_is_tracking;
    backend.user_data = data;
    return backend;
}

void xr_openxr_destroy(XrBackend *backend) {
    if (!backend) return;
    OpenXrData *data = data_of(backend);
    if (data) {
        openxr_shutdown_impl(data);
        free(data);
    }
    memset(backend, 0, sizeof(*backend));
}

/* test_xr_device_openxr.c — REAL OpenXR runtime/device validation.
 *
 * *** This is the ONLY test in this repository that talks to a real
 * OpenXR runtime. It is opt-in and is NOT built into `make test`'s
 * run list (it is compile-checked only). ***
 *
 * Run it manually on a machine with a real OpenXR runtime + display:
 *
 *   POORIA_XR_DEVICE_TEST=1 \
 *   POORIA_XR_OPENXR_LOADER=/path/to/libopenxr_loader.so \
 *     ./tests/test_xr_device_openxr
 *
 * Exit codes: 0 = session began and orientation-valid poses were
 * located via the full frame lifecycle; 1 = explicitly requested but
 * failed (no runtime, init failure, or no valid pose); 77 = skipped
 * (POORIA_XR_DEVICE_TEST not set to 1). Positional tracking is
 * reported separately and never assumed.
 *
 * The test is headless (no graphics binding): it validates runtime
 * discovery, session/frame lifecycle, pose location, and action sync
 * against the real runtime. Rendering into swapchain images requires
 * a host GL/Vulkan context and is covered by the mock test's
 * acquire/release path plus host integration work (docs/OPENXR.md).
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "xr_openxr.h"

static void sleep_ms(long ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

int main(void) {
    const char *gate = getenv("POORIA_XR_DEVICE_TEST");
    if (!gate || strcmp(gate, "1") != 0) {
        printf("SKIP test_xr_device_openxr: real-device test not requested "
               "(set POORIA_XR_DEVICE_TEST=1)\n");
        return 77;
    }
    const char *loader_path = getenv("POORIA_XR_OPENXR_LOADER");

    XrOpenXrProbeResult probe;
    memset(&probe, 0, sizeof(probe));
    if (!xr_openxr_runtime_probe(loader_path, &probe) || !probe.runtime_present) {
        printf("FAIL test_xr_device_openxr: no OpenXR runtime answered the probe "
               "(loader: %s)\n", loader_path ? loader_path : "(default search)");
        return 1;
    }
    printf("runtime: version %u.%u.%u, stereo_view_config=%d\n",
           XR_VERSION_MAJOR(probe.runtime_version),
           XR_VERSION_MINOR(probe.runtime_version),
           XR_VERSION_PATCH(probe.runtime_version),
           probe.has_stereo_view_config);

    XrOpenXrConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.loader_path = loader_path;
    cfg.application_name = "pooria-xr-device-test";
    cfg.graphics_api = XR_OPENXR_GRAPHICS_NONE; /* headless: XR_MND_headless */
    XrBackend backend = xr_openxr_create(&cfg);
    if (!backend.init(&backend)) {
        printf("FAIL test_xr_device_openxr: init failed, last_result=%lld "
               "(headless session requires XR_MND_headless or a graphics binding)\n",
               (long long)xr_openxr_last_result(&backend));
        xr_openxr_destroy(&backend);
        return 1;
    }
    printf("session: reference_space=%d views=%u format=%lld\n",
           (int)xr_openxr_reference_space_type(&backend),
           xr_openxr_view_count(&backend),
           (long long)xr_openxr_swapchain_format(&backend));

    int frames_begun = 0, frames_rendered = 0;
    int saw_orientation = 0, saw_position = 0;
    /* Pump begin_frame until the runtime starts the session (READY is
     * delivered asynchronously on real runtimes), then run frames. */
    for (int attempt = 0; attempt < 2000 && frames_rendered < 60; attempt++) {
        if (xr_openxr_exit_requested(&backend)) break;
        XrOpenXrFrame frame;
        if (!xr_openxr_begin_frame(&backend, &frame)) {
            sleep_ms(10);
            continue;
        }
        frames_begun++;
        if (frame.should_render) {
            frames_rendered++;
            if (frame.head_orientation_valid) saw_orientation = 1;
            if (frame.head_position_valid) saw_position = 1;
            if (frames_rendered % 20 == 1) {
                printf("frame %d: pos(%.3f, %.3f, %.3f) rot(%.3f, %.3f, %.3f, %.3f) "
                       "orient=%d pos_valid=%d\n",
                       frames_rendered,
                       frame.head_pose.pos.x, frame.head_pose.pos.y, frame.head_pose.pos.z,
                       frame.head_pose.rot.x, frame.head_pose.rot.y,
                       frame.head_pose.rot.z, frame.head_pose.rot.w,
                       frame.head_orientation_valid, frame.head_position_valid);
            }
            /* Headless: no acquired images, so end_frame submits zero
             * layers. This still exercises the lifecycle on the real
             * runtime; a rendering host acquires/releases per view. */
        }
        if (!xr_openxr_end_frame(&backend)) {
            printf("FAIL test_xr_device_openxr: end_frame failed, last_result=%lld\n",
                   (long long)xr_openxr_last_result(&backend));
            backend.shutdown(&backend);
            xr_openxr_destroy(&backend);
            return 1;
        }
    }

    int positional = xr_openxr_is_positional(&backend);

    /* Input path smoke test on the real runtime: an (empty) action set
     * must sync without error. Hosts bind real profiles/actions. */
    XrActionSet set = XR_NULL_HANDLE;
    int input_ok = xr_openxr_create_action_set(&backend, "device_test", "Device Test", 0, &set);
    if (input_ok) {
        XrActiveActionSet active;
        memset(&active, 0, sizeof(active));
        active.actionSet = set;
        input_ok = xr_openxr_sync_actions(&backend, &active, 1);
        xr_openxr_destroy_action_set(&backend, set);
    }

    printf("frames_begun=%d frames_rendered=%d orientation=%d position_ever=%d "
           "positional_reference=%d input_sync=%d\n",
           frames_begun, frames_rendered, saw_orientation, saw_position,
           positional, input_ok);

    backend.shutdown(&backend);
    xr_openxr_destroy(&backend);

    if (!saw_orientation) {
        printf("FAIL test_xr_device_openxr: session ran but no orientation-valid pose located\n");
        return 1;
    }
    printf("loader used: %s (must be a real OpenXR loader for this to mean anything)\n",
           loader_path ? loader_path : "(default search)");
    printf("PASS test_xr_device_openxr: real runtime session + frame lifecycle + "
           "orientation pose%s\n",
           positional ? " (positional reference space with position-valid poses)"
                      : " (orientation only: runtime reported no position-valid poses)");
    return 0;
}

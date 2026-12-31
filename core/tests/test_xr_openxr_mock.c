/* test_xr_openxr_mock.c — MOCK OpenXR backend test.
 *
 * *** This test uses a deterministic fake loader
 * (core/tests/mock_openxr_loader.c). No real OpenXR runtime, HMD, or
 * hardware is involved, and passing it does NOT establish device
 * compatibility. Real-device validation lives in
 * test_xr_device_openxr.c (opt-in, not run here). ***
 *
 * Usage: test_xr_openxr_mock [mock-loader.so] [events]
 *   default mode: lifecycle, vtable update, explicit frames, swapchain
 *                 acquire/release, input actions, failure injection
 *   events mode:  READY -> STOPPING -> EXITING session-state script
 */
#define _POSIX_C_SOURCE 200809L /* setenv/unsetenv under -std=c11 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "xr_openxr.h"

static int failures = 0;
static int checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define NEAR(a, b, eps) (fabsf((a) - (b)) <= (eps))
#define NEAR_V(a, b, eps) (NEAR((a).x, (b).x, eps) && NEAR((a).y, (b).y, eps) && NEAR((a).z, (b).z, eps))

static const char *g_loader_path = "tests/mock_openxr_loader.so";
static char g_log_path[256];

static XrBackend make_backend(void) {
    XrOpenXrConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.loader_path = g_loader_path;
    cfg.application_name = "pooria-xr-mock-test";
    cfg.graphics_api = XR_OPENXR_GRAPHICS_OPENGL_ES;
    cfg.preferred_swapchain_format = 32856; /* GL_RGBA8, offered by the mock */
    return xr_openxr_create(&cfg);
}

static int log_find(const char *name, int last) {
    FILE *f = fopen(g_log_path, "r");
    if (!f) return -1;
    char line[128];
    int index = 0, found = -1;
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\n")] = '\0';
        if (strcmp(line, name) == 0) {
            found = index;
            if (!last) { fclose(f); return found; }
        }
        index++;
    }
    fclose(f);
    return found;
}

static void test_probe(void) {
    XrOpenXrProbeResult result;
    CHECK(xr_openxr_runtime_probe(g_loader_path, &result));
    CHECK(result.runtime_present);
    CHECK(result.has_stereo_view_config);
    CHECK(XR_VERSION_MAJOR(result.runtime_version) == 1);
    /* Bogus explicit path must fail, not silently fall back to a default. */
    XrOpenXrProbeResult bogus;
    CHECK(!xr_openxr_runtime_probe("/nonexistent/libopenxr_loader.so", &bogus));
    CHECK(!bogus.runtime_present);
}

static void test_vtable_update(void) {
    XrBackend backend = make_backend();
    CHECK(backend.kind == XR_BACKEND_OPENXR);
    CHECK(backend.init(&backend));
    CHECK(xr_openxr_reference_space_type(&backend) == XR_REFERENCE_SPACE_TYPE_LOCAL_FLOOR);
    CHECK(xr_openxr_view_count(&backend) == 2);
    CHECK(xr_openxr_swapchain_format(&backend) == 32856);
    for (int i = 0; i < 3; i++) CHECK(backend.update(&backend, 0.011f));
    CHECK(backend.is_tracking(&backend));
    XrPose pose = backend.pose(&backend);
    CHECK(NEAR_V(pose.pos, xr_vec3(0.1f, -0.2f, 0.3f), 1e-5f));
    /* 90 degrees about Y: forward (-Z) rotates to -X. */
    CHECK(NEAR_V(xr_pose_forward(pose), xr_vec3(-1, 0, 0), 1e-4f));
    CHECK(xr_openxr_is_positional(&backend)); /* LOCAL_FLOOR + position-valid */
    /* Mixing APIs is rejected: begin a frame, then update() must refuse. */
    XrOpenXrFrame frame;
    CHECK(xr_openxr_begin_frame(&backend, &frame));
    CHECK(!backend.update(&backend, 0.011f));
    CHECK(xr_openxr_end_frame(&backend));
    CHECK(backend.shutdown(&backend));
    CHECK(backend.shutdown(&backend)); /* idempotent */
    CHECK(!backend.is_tracking(&backend));
    xr_openxr_destroy(&backend);
    CHECK(backend.user_data == NULL);
}

static void test_explicit_frames(void) {
    XrBackend backend = make_backend();
    CHECK(backend.init(&backend));

    for (int f = 0; f < 2; f++) {
        XrOpenXrFrame frame;
        CHECK(xr_openxr_begin_frame(&backend, &frame));
        CHECK(frame.should_render);
        CHECK(frame.view_count == 2);
        CHECK(frame.head_orientation_valid && frame.head_position_valid);
        CHECK(NEAR_V(frame.head_pose.pos, xr_vec3(0.1f, -0.2f, 0.3f), 1e-5f));
        /* Eye offset: left view at scripted x, right view +0.064. */
        CHECK(NEAR(frame.views[0].pose.position.x, 0.1f, 1e-6f));
        CHECK(NEAR(frame.views[1].pose.position.x, 0.164f, 1e-6f));
        /* Off-axis projection from the mock fov (±60°, ±45°). */
        CHECK(NEAR(frame.projections[0].m[0], 0.5773503f, 1e-4f));
        CHECK(NEAR(frame.projections[0].m[5], 1.0f, 1e-4f));
        CHECK(NEAR(frame.projections[0].m[8], 0.0f, 1e-6f));
        CHECK(frame.predicted_display_period == 11000);
        CHECK(frame.predicted_display_time == (XrTime)(1000000 + f * 11000));

        for (uint32_t view = 0; view < 2; view++) {
            XrSwapchainSubImage sub;
            CHECK(xr_openxr_acquire_view_image(&backend, view, &sub));
            CHECK(sub.imageArrayIndex < 3);
            /* GL image id read back from the swapchain slot layout. */
            const void *slot = xr_openxr_swapchain_image_data(&backend, view, sub.imageArrayIndex);
            CHECK(slot != NULL);
            if (slot) {
                uint32_t image_id = 0;
                memcpy(&image_id, (const unsigned char *)slot + sizeof(XrStructureType) + sizeof(void *),
                       sizeof(image_id));
                CHECK(image_id == 1000u + view * 10u + sub.imageArrayIndex);
            }
            CHECK(xr_openxr_release_view_image(&backend, view, &sub));
        }
        CHECK(xr_openxr_end_frame(&backend));
    }
    CHECK(backend.shutdown(&backend));
    xr_openxr_destroy(&backend);
}

static void test_input(void) {
    XrBackend backend = make_backend();
    CHECK(backend.init(&backend));

    XrPath left_hand = 0, grip_path = 0, trigger_path = 0, select_path = 0, profile_path = 0;
    CHECK(xr_openxr_string_to_path(&backend, "/user/hand/left", &left_hand));
    CHECK(xr_openxr_string_to_path(&backend, "/user/hand/left/input/grip/pose", &grip_path));
    CHECK(xr_openxr_string_to_path(&backend, "/user/hand/left/input/trigger/value", &trigger_path));
    CHECK(xr_openxr_string_to_path(&backend, "/user/hand/left/input/select/value", &select_path));
    CHECK(xr_openxr_string_to_path(&backend, "/interaction_profiles/khr/simple_controller", &profile_path));
    CHECK(left_hand != 0 && grip_path != 0 && grip_path != trigger_path);

    XrActionSet set = XR_NULL_HANDLE;
    CHECK(xr_openxr_create_action_set(&backend, "gameplay", "Gameplay", 0, &set));
    CHECK(set != XR_NULL_HANDLE);

    XrPath subactions[1];
    subactions[0] = left_hand;
    XrAction grip = XR_NULL_HANDLE, trigger = XR_NULL_HANDLE, select = XR_NULL_HANDLE;
    CHECK(xr_openxr_create_action(&backend, set, "grab", "Grab", XR_ACTION_TYPE_POSE_INPUT,
                                  subactions, 1, &grip));
    CHECK(xr_openxr_create_action(&backend, set, "trigger", "Trigger", XR_ACTION_TYPE_FLOAT_INPUT,
                                  subactions, 1, &trigger));
    CHECK(xr_openxr_create_action(&backend, set, "select", "Select", XR_ACTION_TYPE_BOOLEAN_INPUT,
                                  subactions, 1, &select));

    XrActionSuggestedBinding bindings[1];
    bindings[0].action = grip;
    bindings[0].binding = grip_path;
    XrInteractionProfileSuggestedBinding suggested;
    memset(&suggested, 0, sizeof(suggested));
    suggested.type = XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING;
    suggested.interactionProfile = profile_path;
    suggested.countSuggestedBindings = 1;
    suggested.suggestedBindings = bindings;
    CHECK(xr_openxr_suggest_bindings(&backend, &suggested));

    XrActiveActionSet active;
    memset(&active, 0, sizeof(active));
    active.actionSet = set;
    CHECK(xr_openxr_sync_actions(&backend, &active, 1));

    XrSpace grip_space = XR_NULL_HANDLE;
    CHECK(xr_openxr_create_action_space(&backend, grip, left_hand, &grip_space));
    XrPose pose;
    int is_active = 0;
    uint32_t flags = 0;
    XrSpace base = xr_openxr_reference_space(&backend);
    CHECK(base != XR_NULL_HANDLE);
    CHECK(xr_openxr_get_action_pose(&backend, grip, left_hand, grip_space, base, 0,
                                    &pose, &is_active, &flags));
    CHECK(is_active);
    CHECK(NEAR_V(pose.pos, xr_vec3(0.1f, -0.2f, 0.3f), 1e-5f));

    float trigger_value = 0.0f;
    CHECK(xr_openxr_get_action_float(&backend, trigger, left_hand, &trigger_value, NULL));
    CHECK(NEAR(trigger_value, 0.75f, 1e-6f));
    int select_value = 0;
    CHECK(xr_openxr_get_action_boolean(&backend, select, left_hand, &select_value, NULL));
    CHECK(select_value == 1);

    CHECK(xr_openxr_destroy_space(&backend, grip_space));
    CHECK(xr_openxr_destroy_action(&backend, grip));
    CHECK(xr_openxr_destroy_action(&backend, trigger));
    CHECK(xr_openxr_destroy_action(&backend, select));
    CHECK(xr_openxr_destroy_action_set(&backend, set));
    CHECK(backend.shutdown(&backend));
    xr_openxr_destroy(&backend);
}

static void test_orientation_only_runtime(void) {
    setenv("MOCK_OPENXR_NO_POSITION", "1", 1);
    XrBackend backend = make_backend();
    CHECK(backend.init(&backend));
    CHECK(backend.update(&backend, 0.011f));
    CHECK(backend.is_tracking(&backend)); /* orientation still usable */
    XrPose pose = backend.pose(&backend);
    CHECK(NEAR_V(pose.pos, xr_vec3(0, 0, 0), 1e-6f)); /* position never invented */
    CHECK(NEAR_V(xr_pose_forward(pose), xr_vec3(-1, 0, 0), 1e-4f));
    CHECK(!xr_openxr_is_positional(&backend));
    CHECK(backend.shutdown(&backend));
    xr_openxr_destroy(&backend);
    unsetenv("MOCK_OPENXR_NO_POSITION");
}

static void test_should_render_false(void) {
    setenv("MOCK_OPENXR_SHOULD_RENDER", "0", 1);
    XrBackend backend = make_backend();
    CHECK(backend.init(&backend));
    XrOpenXrFrame frame;
    CHECK(xr_openxr_begin_frame(&backend, &frame));
    CHECK(!frame.should_render);
    CHECK(!backend.update(&backend, 0.011f)); /* frame active: mixing refused */
    CHECK(xr_openxr_end_frame(&backend));     /* zero-layer end still required */
    CHECK(backend.shutdown(&backend));
    xr_openxr_destroy(&backend);
    unsetenv("MOCK_OPENXR_SHOULD_RENDER");
}

static void test_failure_injection(void) {
    XrBackend backend = make_backend();
    setenv("MOCK_OPENXR_FAIL_CREATE_SWAPCHAIN", "1", 1);
    CHECK(!backend.init(&backend));
    CHECK(xr_openxr_last_result(&backend) != XR_SUCCESS);
    CHECK(!backend.is_tracking(&backend));
    CHECK(backend.shutdown(&backend)); /* safe after failed init */
    unsetenv("MOCK_OPENXR_FAIL_CREATE_SWAPCHAIN");
    CHECK(backend.init(&backend));     /* same object retries cleanly */
    CHECK(backend.update(&backend, 0.011f));
    CHECK(backend.shutdown(&backend));
    xr_openxr_destroy(&backend);

    setenv("MOCK_OPENXR_FAIL_CREATE_INSTANCE", "1", 1);
    XrBackend backend2 = make_backend();
    CHECK(!backend2.init(&backend2));
    XrOpenXrProbeResult result;
    CHECK(!xr_openxr_runtime_probe(g_loader_path, &result));
    unsetenv("MOCK_OPENXR_FAIL_CREATE_INSTANCE");
    xr_openxr_destroy(&backend2);
}

static void test_log_ordering(void) {
    const char *sequence[] = {
        "xrCreateInstance", "xrCreateSession", "xrBeginSession",
        "xrWaitFrame", "xrBeginFrame", "xrLocateViews", "xrEndFrame",
    };
    int previous = -1;
    for (size_t i = 0; i < sizeof(sequence) / sizeof(sequence[0]); i++) {
        int at = log_find(sequence[i], 0);
        CHECK(at > previous);
        previous = at;
    }
    int destroy_session = log_find("xrDestroySession", 1);
    int destroy_instance = log_find("xrDestroyInstance", 1);
    CHECK(destroy_session >= 0 && destroy_instance > destroy_session);
}

static void test_events_mode(void) {
    XrBackend backend = make_backend();
    CHECK(backend.init(&backend));
    /* Script READY,STOPPING,EXITING drains during init's poll:
     * session begins, then ends, then exit is requested. */
    CHECK(xr_openxr_exit_requested(&backend));
    CHECK(xr_openxr_session_state(&backend) == XR_SESSION_STATE_EXITING);
    XrOpenXrFrame frame;
    CHECK(!xr_openxr_begin_frame(&backend, &frame));
    CHECK(!backend.update(&backend, 0.011f));
    CHECK(backend.shutdown(&backend));
    xr_openxr_destroy(&backend);
    int end_session = log_find("xrEndSession", 0);
    int destroy_session = log_find("xrDestroySession", 0);
    CHECK(end_session >= 0 && destroy_session > end_session);
}

int main(int argc, char **argv) {
    const char *mode = "default";
    if (argc > 1) g_loader_path = argv[1];
    if (argc > 2) mode = argv[2];

    snprintf(g_log_path, sizeof(g_log_path), "/tmp/pooria-xr-mock-log-%s.txt", mode);
    remove(g_log_path);
    setenv("MOCK_OPENXR_LOG", g_log_path, 1);
    setenv("MOCK_OPENXR_POSE", "0.1,-0.2,0.3,0,0.70710678,0,0.70710678", 1);
    if (strcmp(mode, "events") == 0)
        setenv("MOCK_OPENXR_EVENTS", "READY,STOPPING,EXITING", 1);

    printf("xr_openxr_mock (%s): MOCK loader only - no real runtime or hardware\n", mode);

    if (strcmp(mode, "events") == 0) {
        test_events_mode();
    } else {
        test_probe();
        test_vtable_update();
        test_explicit_frames();
        test_input();
        test_orientation_only_runtime();
        test_should_render_false();
        test_failure_injection();
        test_log_ordering();
    }

    printf("xr_openxr_mock: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

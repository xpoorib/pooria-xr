/* mock_openxr_loader.c — deterministic fake OpenXR loader/runtime.
 *
 * This is a TEST DOUBLE, not an OpenXR runtime: it implements just
 * enough of the OpenXR 1.x entry points that core/xr_openxr.c uses,
 * with scripted, reproducible behaviour. It is loaded by the mock
 * backend test via dlopen (POORIA_XR_OPENXR_LOADER / loader_path) and
 * must never be shipped as, or mistaken for, real hardware support.
 *
 * Behaviour is scripted through environment variables (read per call
 * unless noted):
 *   MOCK_OPENXR_LOG=<path>        append "<fn>\n" for every API call
 *   MOCK_OPENXR_FAIL_<STEP>=1     make that step fail (CREATE_INSTANCE,
 *                                 GET_SYSTEM, CREATE_SESSION,
 *                                 CREATE_SWAPCHAIN, LOCATE_VIEWS)
 *   MOCK_OPENXR_EVENTS=READY,...  XrSessionState script for xrPollEvent
 *                                 (parsed once; default READY,VISIBLE,FOCUSED)
 *   MOCK_OPENXR_POSE=x,y,z,qx,qy,qz,qw   head pose returned by locate calls
 *   MOCK_OPENXR_NO_POSITION=1     orientation-only locate flags
 *   MOCK_OPENXR_SHOULD_RENDER=0   xrWaitFrame reports shouldRender=false
 *   MOCK_OPENXR_ACTION_FLOAT=<f>  float action state (default 0.75)
 *   MOCK_OPENXR_ACTION_BOOL=<0|1> boolean action state (default 1)
 *
 * Swapchain images use the OpenGL layout {type,next,uint32_t image}
 * with a 24-byte stride on 64-bit, image ids 1000+10*view+index.
 */

#define XR_NO_PROTOTYPES 1
#include <openxr/openxr.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MOCK_INSTANCE ((XrInstance)(uintptr_t)0x1000)
#define MOCK_SESSION  ((XrSession)(uintptr_t)0x2000)
#define MOCK_SYSTEM   ((XrSystemId)42)
#define MOCK_IMAGE_STRIDE 24u
#define MOCK_IMAGE_COUNT 3u

typedef struct {
    int session_begun;
    int frame_waited;
    int frame_begun;
    uint64_t frame_index;
    uint32_t next_swapchain;
    uint32_t next_space;
    uint32_t next_action_set;
    uint32_t next_action;
    uint32_t next_action_space;
    uint32_t acquire_count[8];
    int64_t swapchain_format[8];
    int events_parsed;
    XrSessionState events[16];
    uint32_t event_count;
    uint32_t event_index;
} MockState;

static MockState g_mock;

static void mock_log(const char *fn_name) {
    const char *path = getenv("MOCK_OPENXR_LOG");
    if (!path || !path[0]) return;
    FILE *f = fopen(path, "a");
    if (!f) return;
    fprintf(f, "%s\n", fn_name);
    fclose(f);
}

static int mock_should_fail(const char *step) {
    char name[64];
    snprintf(name, sizeof(name), "MOCK_OPENXR_FAIL_%s", step);
    const char *value = getenv(name);
    return value && strcmp(value, "1") == 0;
}

static int mock_flag(const char *name) {
    const char *value = getenv(name);
    return value && strcmp(value, "0") != 0;
}

static XrPosef mock_env_pose(void) {
    XrPosef pose;
    memset(&pose, 0, sizeof(pose));
    pose.position.x = 0.1f;
    pose.position.y = -0.2f;
    pose.position.z = 0.3f;
    pose.orientation.x = 0.0f;
    pose.orientation.y = 0.0f;
    pose.orientation.z = 0.0f;
    pose.orientation.w = 1.0f;
    const char *text = getenv("MOCK_OPENXR_POSE");
    if (text) {
        float v[7];
        if (sscanf(text, "%f,%f,%f,%f,%f,%f,%f",
                   &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6]) == 7) {
            pose.position.x = v[0];
            pose.position.y = v[1];
            pose.position.z = v[2];
            pose.orientation.x = v[3];
            pose.orientation.y = v[4];
            pose.orientation.z = v[5];
            pose.orientation.w = v[6];
        }
    }
    return pose;
}

static XrSpaceLocationFlags mock_location_flags(void) {
    if (mock_flag("MOCK_OPENXR_NO_POSITION"))
        return XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
    return XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT;
}

static int mock_swapchain_index(XrSwapchain swapchain) {
    uintptr_t handle = (uintptr_t)swapchain;
    if (handle < 0x5000) return 0;
    uint32_t index = (uint32_t)((handle - 0x5000) / 0x100);
    return index < 8 ? (int)index : 0;
}

/* ---------------- instance / system / session ---------------- */

XrResult xrCreateInstance(const XrInstanceCreateInfo *createInfo, XrInstance *instance) {
    mock_log("xrCreateInstance");
    if (mock_should_fail("CREATE_INSTANCE")) return XR_ERROR_RUNTIME_FAILURE;
    if (!createInfo || !instance) return XR_ERROR_RUNTIME_FAILURE;
    if (XR_VERSION_MAJOR(createInfo->applicationInfo.apiVersion) != 1)
        return XR_ERROR_API_VERSION_UNSUPPORTED;
    *instance = MOCK_INSTANCE;
    return XR_SUCCESS;
}

XrResult xrGetInstanceProperties(XrInstance instance, XrInstanceProperties *instanceProperties) {
    mock_log("xrGetInstanceProperties");
    if (instance != MOCK_INSTANCE || !instanceProperties) return XR_ERROR_RUNTIME_FAILURE;
    memset(instanceProperties, 0, sizeof(*instanceProperties));
    instanceProperties->type = XR_TYPE_INSTANCE_PROPERTIES;
    instanceProperties->runtimeVersion = XR_MAKE_VERSION(1, 1, 0);
    strncpy(instanceProperties->runtimeName, "pooria-xr-mock-runtime",
            sizeof(instanceProperties->runtimeName) - 1);
    return XR_SUCCESS;
}

XrResult xrDestroyInstance(XrInstance instance) {
    mock_log("xrDestroyInstance");
    (void)instance;
    return XR_SUCCESS;
}

XrResult xrEnumerateInstanceExtensionProperties(const char *layerName,
                                                uint32_t propertyCapacityInput,
                                                uint32_t *propertyCountOutput,
                                                XrExtensionProperties *properties) {
    mock_log("xrEnumerateInstanceExtensionProperties");
    (void)layerName;
    static const char *names[] = {
        "XR_MND_headless",
        "XR_KHR_opengl_enable",
        "XR_KHR_opengl_es_enable",
        "XR_EXT_hand_tracking",
    };
    const uint32_t total = 4;
    if (!propertyCountOutput) return XR_ERROR_RUNTIME_FAILURE;
    *propertyCountOutput = properties ? (propertyCapacityInput < total ? propertyCapacityInput : total) : total;
    if (properties) {
        uint32_t fill = propertyCapacityInput < total ? propertyCapacityInput : total;
        for (uint32_t i = 0; i < fill; i++) {
            properties[i].type = XR_TYPE_EXTENSION_PROPERTIES;
            memset(properties[i].extensionName, 0, sizeof(properties[i].extensionName));
            strncpy(properties[i].extensionName, names[i], sizeof(properties[i].extensionName) - 1);
            properties[i].extensionVersion = 1;
        }
    }
    return XR_SUCCESS;
}

XrResult xrGetSystem(XrInstance instance, const XrSystemGetInfo *getInfo, XrSystemId *systemId) {
    mock_log("xrGetSystem");
    if (mock_should_fail("GET_SYSTEM")) return XR_ERROR_RUNTIME_FAILURE;
    if (instance != MOCK_INSTANCE || !getInfo || !systemId) return XR_ERROR_RUNTIME_FAILURE;
    if (getInfo->formFactor != XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY)
        return XR_ERROR_FORM_FACTOR_UNSUPPORTED;
    *systemId = MOCK_SYSTEM;
    return XR_SUCCESS;
}

XrResult xrCreateSession(XrInstance instance, const XrSessionCreateInfo *createInfo,
                         XrSession *session) {
    mock_log("xrCreateSession");
    if (mock_should_fail("CREATE_SESSION")) return XR_ERROR_RUNTIME_FAILURE;
    if (instance != MOCK_INSTANCE || !createInfo || !session) return XR_ERROR_RUNTIME_FAILURE;
    if (createInfo->systemId != MOCK_SYSTEM) return XR_ERROR_RUNTIME_FAILURE;
    *session = MOCK_SESSION;
    g_mock.event_index = 0; /* replay the scripted session events per session */
    return XR_SUCCESS;
}

XrResult xrDestroySession(XrSession session) {
    mock_log("xrDestroySession");
    (void)session;
    g_mock.session_begun = 0;
    g_mock.frame_begun = 0;
    g_mock.frame_waited = 0;
    return XR_SUCCESS;
}

XrResult xrBeginSession(XrSession session, const XrSessionBeginInfo *beginInfo) {
    mock_log("xrBeginSession");
    (void)session;
    if (!beginInfo) return XR_ERROR_RUNTIME_FAILURE;
    if (beginInfo->primaryViewConfigurationType != XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO &&
        beginInfo->primaryViewConfigurationType != XR_VIEW_CONFIGURATION_TYPE_PRIMARY_MONO)
        return XR_ERROR_RUNTIME_FAILURE;
    if (g_mock.session_begun) return XR_ERROR_RUNTIME_FAILURE; /* double begin is a host bug */
    g_mock.session_begun = 1;
    return XR_SUCCESS;
}

XrResult xrEndSession(XrSession session) {
    mock_log("xrEndSession");
    (void)session;
    if (!g_mock.session_begun) return XR_ERROR_RUNTIME_FAILURE;
    g_mock.session_begun = 0;
    g_mock.frame_begun = 0;
    g_mock.frame_waited = 0;
    return XR_SUCCESS;
}

XrResult xrRequestExitSession(XrSession session) {
    mock_log("xrRequestExitSession");
    (void)session;
    return XR_SUCCESS;
}

static void mock_parse_events(void) {
    if (g_mock.events_parsed) return;
    g_mock.events_parsed = 1;
    const char *text = getenv("MOCK_OPENXR_EVENTS");
    if (!text || !text[0]) text = "READY,VISIBLE,FOCUSED";
    char buffer[256];
    strncpy(buffer, text, sizeof(buffer) - 1);
    buffer[sizeof(buffer) - 1] = '\0';
    char *token = strtok(buffer, ",");
    while (token && g_mock.event_count < 16) {
        XrSessionState state = XR_SESSION_STATE_UNKNOWN;
        if (strcmp(token, "IDLE") == 0) state = XR_SESSION_STATE_IDLE;
        else if (strcmp(token, "READY") == 0) state = XR_SESSION_STATE_READY;
        else if (strcmp(token, "SYNCHRONIZED") == 0) state = XR_SESSION_STATE_SYNCHRONIZED;
        else if (strcmp(token, "VISIBLE") == 0) state = XR_SESSION_STATE_VISIBLE;
        else if (strcmp(token, "FOCUSED") == 0) state = XR_SESSION_STATE_FOCUSED;
        else if (strcmp(token, "STOPPING") == 0) state = XR_SESSION_STATE_STOPPING;
        else if (strcmp(token, "LOSS_PENDING") == 0) state = XR_SESSION_STATE_LOSS_PENDING;
        else if (strcmp(token, "EXITING") == 0) state = XR_SESSION_STATE_EXITING;
        g_mock.events[g_mock.event_count++] = state;
        token = strtok(NULL, ",");
    }
}

XrResult xrPollEvent(XrInstance instance, XrEventDataBuffer *eventData) {
    mock_log("xrPollEvent");
    (void)instance;
    mock_parse_events();
    if (!eventData) return XR_ERROR_RUNTIME_FAILURE;
    if (g_mock.event_index >= g_mock.event_count) return XR_EVENT_UNAVAILABLE;
    XrEventDataSessionStateChanged *event =
        (XrEventDataSessionStateChanged *)(void *)eventData;
    memset(eventData, 0, sizeof(*eventData));
    eventData->type = XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED;
    event->session = MOCK_SESSION;
    event->state = g_mock.events[g_mock.event_index++];
    event->time = 123456;
    return XR_SUCCESS;
}

XrResult xrStringToPath(XrInstance instance, const char *pathString, XrPath *path) {
    mock_log("xrStringToPath");
    (void)instance;
    if (!pathString || !path) return XR_ERROR_RUNTIME_FAILURE;
    uint32_t hash = 5381;
    for (const char *p = pathString; *p; p++)
        hash = hash * 33u + (uint32_t)(unsigned char)*p;
    *path = (XrPath)(hash % 100000u + 1u);
    return XR_SUCCESS;
}

/* ---------------- spaces / views ---------------- */

XrResult xrEnumerateReferenceSpaces(XrSession session, uint32_t spaceCapacityInput,
                                    uint32_t *spaceCountOutput, XrReferenceSpaceType *spaces) {
    mock_log("xrEnumerateReferenceSpaces");
    (void)session;
    static const XrReferenceSpaceType supported[] = {
        XR_REFERENCE_SPACE_TYPE_LOCAL_FLOOR,
        XR_REFERENCE_SPACE_TYPE_LOCAL,
        XR_REFERENCE_SPACE_TYPE_VIEW,
    };
    const uint32_t total = 3;
    if (!spaceCountOutput) return XR_ERROR_RUNTIME_FAILURE;
    *spaceCountOutput = spaces ? (spaceCapacityInput < total ? spaceCapacityInput : total) : total;
    if (spaces) {
        uint32_t fill = spaceCapacityInput < total ? spaceCapacityInput : total;
        for (uint32_t i = 0; i < fill; i++) spaces[i] = supported[i];
    }
    return XR_SUCCESS;
}

XrResult xrCreateReferenceSpace(XrSession session, const XrReferenceSpaceCreateInfo *createInfo,
                                XrSpace *space) {
    mock_log("xrCreateReferenceSpace");
    (void)session;
    if (!createInfo || !space) return XR_ERROR_RUNTIME_FAILURE;
    *space = (XrSpace)(uintptr_t)(0x3000 + (g_mock.next_space++ * 0x10));
    return XR_SUCCESS;
}

XrResult xrDestroySpace(XrSpace space) {
    mock_log("xrDestroySpace");
    (void)space;
    return XR_SUCCESS;
}

XrResult xrLocateSpace(XrSpace space, XrSpace baseSpace, XrTime time, XrSpaceLocation *location) {
    mock_log("xrLocateSpace");
    (void)space; (void)baseSpace; (void)time;
    if (!location) return XR_ERROR_RUNTIME_FAILURE;
    location->type = XR_TYPE_SPACE_LOCATION;
    location->locationFlags = mock_location_flags();
    location->pose = mock_env_pose();
    return XR_SUCCESS;
}

XrResult xrEnumerateViewConfigurations(XrInstance instance, XrSystemId systemId,
                                       uint32_t viewConfigurationTypeCapacityInput,
                                       uint32_t *viewConfigurationTypeCountOutput,
                                       XrViewConfigurationType *viewConfigurationTypes) {
    mock_log("xrEnumerateViewConfigurations");
    (void)instance; (void)systemId;
    static const XrViewConfigurationType types[] = {
        XR_VIEW_CONFIGURATION_TYPE_PRIMARY_MONO,
        XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,
    };
    const uint32_t total = 2;
    if (!viewConfigurationTypeCountOutput) return XR_ERROR_RUNTIME_FAILURE;
    *viewConfigurationTypeCountOutput =
        viewConfigurationTypes ? (viewConfigurationTypeCapacityInput < total ? viewConfigurationTypeCapacityInput : total) : total;
    if (viewConfigurationTypes) {
        uint32_t fill = viewConfigurationTypeCapacityInput < total ? viewConfigurationTypeCapacityInput : total;
        for (uint32_t i = 0; i < fill; i++) viewConfigurationTypes[i] = types[i];
    }
    return XR_SUCCESS;
}

XrResult xrEnumerateViewConfigurationViews(XrInstance instance, XrSystemId systemId,
                                           XrViewConfigurationType viewConfigurationType,
                                           uint32_t viewCapacityInput, uint32_t *viewCountOutput,
                                           XrViewConfigurationView *views) {
    mock_log("xrEnumerateViewConfigurationViews");
    (void)instance; (void)systemId;
    if (!viewCountOutput) return XR_ERROR_RUNTIME_FAILURE;
    uint32_t total = viewConfigurationType == XR_VIEW_CONFIGURATION_TYPE_PRIMARY_MONO ? 1 : 2;
    *viewCountOutput = views ? (viewCapacityInput < total ? viewCapacityInput : total) : total;
    if (views) {
        uint32_t fill = viewCapacityInput < total ? viewCapacityInput : total;
        for (uint32_t i = 0; i < fill; i++) {
            views[i].type = XR_TYPE_VIEW_CONFIGURATION_VIEW;
            views[i].recommendedImageRectWidth = 1024;
            views[i].maxImageRectWidth = 2048;
            views[i].recommendedImageRectHeight = 1024;
            views[i].maxImageRectHeight = 2048;
            views[i].recommendedSwapchainSampleCount = 1;
            views[i].maxSwapchainSampleCount = 4;
        }
    }
    return XR_SUCCESS;
}

/* ---------------- swapchains ---------------- */

XrResult xrEnumerateSwapchainFormats(XrSession session, uint32_t formatCapacityInput,
                                     uint32_t *formatCountOutput, int64_t *formats) {
    mock_log("xrEnumerateSwapchainFormats");
    (void)session;
    static const int64_t supported[] = { 32856, 34842 }; /* GL_RGBA8, GL_RGBA16F */
    const uint32_t total = 2;
    if (!formatCountOutput) return XR_ERROR_RUNTIME_FAILURE;
    *formatCountOutput = formats ? (formatCapacityInput < total ? formatCapacityInput : total) : total;
    if (formats) {
        uint32_t fill = formatCapacityInput < total ? formatCapacityInput : total;
        for (uint32_t i = 0; i < fill; i++) formats[i] = supported[i];
    }
    return XR_SUCCESS;
}

XrResult xrCreateSwapchain(XrSession session, const XrSwapchainCreateInfo *createInfo,
                           XrSwapchain *swapchain) {
    mock_log("xrCreateSwapchain");
    (void)session;
    if (mock_should_fail("CREATE_SWAPCHAIN")) return XR_ERROR_RUNTIME_FAILURE;
    if (!createInfo || !swapchain) return XR_ERROR_RUNTIME_FAILURE;
    if (createInfo->format != 32856 && createInfo->format != 34842)
        return XR_ERROR_RUNTIME_FAILURE;
    if (!(createInfo->usageFlags & XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT))
        return XR_ERROR_RUNTIME_FAILURE;
    uint32_t index = g_mock.next_swapchain++;
    if (index >= 8) return XR_ERROR_RUNTIME_FAILURE;
    g_mock.swapchain_format[index] = createInfo->format;
    *swapchain = (XrSwapchain)(uintptr_t)(0x5000 + index * 0x100);
    return XR_SUCCESS;
}

XrResult xrDestroySwapchain(XrSwapchain swapchain) {
    mock_log("xrDestroySwapchain");
    (void)swapchain;
    return XR_SUCCESS;
}

XrResult xrEnumerateSwapchainImages(XrSwapchain swapchain, uint32_t imageCapacityInput,
                                    uint32_t *imageCountOutput,
                                    XrSwapchainImageBaseHeader *images) {
    mock_log("xrEnumerateSwapchainImages");
    if (!imageCountOutput) return XR_ERROR_RUNTIME_FAILURE;
    *imageCountOutput = images ? (imageCapacityInput < MOCK_IMAGE_COUNT ? imageCapacityInput : MOCK_IMAGE_COUNT)
                               : MOCK_IMAGE_COUNT;
    if (images) {
        int view = mock_swapchain_index(swapchain);
        uint32_t fill = imageCapacityInput < MOCK_IMAGE_COUNT ? imageCapacityInput : MOCK_IMAGE_COUNT;
        for (uint32_t i = 0; i < fill; i++) {
            unsigned char *slot = (unsigned char *)(void *)images + (size_t)i * MOCK_IMAGE_STRIDE;
            uint32_t image_id = 1000u + (uint32_t)view * 10u + i;
            memcpy(slot + sizeof(XrStructureType) + sizeof(void *), &image_id, sizeof(image_id));
        }
    }
    return XR_SUCCESS;
}

XrResult xrAcquireSwapchainImage(XrSwapchain swapchain, const XrSwapchainImageAcquireInfo *acquireInfo,
                                 uint32_t *index) {
    mock_log("xrAcquireSwapchainImage");
    (void)acquireInfo;
    if (!index || !g_mock.frame_begun) return XR_ERROR_RUNTIME_FAILURE;
    int view = mock_swapchain_index(swapchain);
    *index = g_mock.acquire_count[view]++ % MOCK_IMAGE_COUNT;
    return XR_SUCCESS;
}

XrResult xrWaitSwapchainImage(XrSwapchain swapchain, const XrSwapchainImageWaitInfo *waitInfo) {
    mock_log("xrWaitSwapchainImage");
    (void)swapchain; (void)waitInfo;
    return XR_SUCCESS;
}

XrResult xrReleaseSwapchainImage(XrSwapchain swapchain, const XrSwapchainImageReleaseInfo *releaseInfo) {
    mock_log("xrReleaseSwapchainImage");
    (void)swapchain; (void)releaseInfo;
    if (!g_mock.frame_begun) return XR_ERROR_RUNTIME_FAILURE;
    return XR_SUCCESS;
}

/* ---------------- frame ---------------- */

XrResult xrWaitFrame(XrSession session, const XrFrameWaitInfo *frameWaitInfo,
                     XrFrameState *frameState) {
    mock_log("xrWaitFrame");
    (void)session; (void)frameWaitInfo;
    if (!frameState || !g_mock.session_begun || g_mock.frame_begun)
        return XR_ERROR_RUNTIME_FAILURE;
    memset(frameState, 0, sizeof(*frameState));
    frameState->type = XR_TYPE_FRAME_STATE;
    frameState->predictedDisplayTime = (XrTime)(1000000 + (int64_t)g_mock.frame_index * 11000);
    frameState->predictedDisplayPeriod = 11000;
    const char *should_render = getenv("MOCK_OPENXR_SHOULD_RENDER");
    frameState->shouldRender = should_render && strcmp(should_render, "0") == 0 ? 0 : 1;
    g_mock.frame_waited = 1;
    return XR_SUCCESS;
}

XrResult xrBeginFrame(XrSession session, const XrFrameBeginInfo *frameBeginInfo) {
    mock_log("xrBeginFrame");
    (void)session; (void)frameBeginInfo;
    if (!g_mock.session_begun || !g_mock.frame_waited || g_mock.frame_begun)
        return XR_ERROR_RUNTIME_FAILURE;
    g_mock.frame_begun = 1;
    g_mock.frame_waited = 0;
    g_mock.frame_index++;
    return XR_SUCCESS;
}

XrResult xrEndFrame(XrSession session, const XrFrameEndInfo *frameEndInfo) {
    mock_log("xrEndFrame");
    (void)session;
    if (!frameEndInfo || !g_mock.frame_begun) return XR_ERROR_RUNTIME_FAILURE;
    g_mock.frame_begun = 0;
    return XR_SUCCESS;
}

XrResult xrLocateViews(XrSession session, const XrViewLocateInfo *viewLocateInfo,
                       XrViewState *viewState, uint32_t viewCapacityInput,
                       uint32_t *viewCountOutput, XrView *views) {
    mock_log("xrLocateViews");
    (void)session;
    if (mock_should_fail("LOCATE_VIEWS")) return XR_ERROR_RUNTIME_FAILURE;
    if (!viewLocateInfo || !viewState || !viewCountOutput || !views)
        return XR_ERROR_RUNTIME_FAILURE;
    if (!g_mock.frame_begun) return XR_ERROR_RUNTIME_FAILURE;
    uint32_t total = viewLocateInfo->viewConfigurationType == XR_VIEW_CONFIGURATION_TYPE_PRIMARY_MONO ? 1 : 2;
    uint32_t fill = viewCapacityInput < total ? viewCapacityInput : total;
    XrPosef base = mock_env_pose();
    for (uint32_t i = 0; i < fill; i++) {
        views[i].type = XR_TYPE_VIEW;
        views[i].pose = base;
        views[i].pose.position.x += (float)i * 0.064f;
        views[i].fov.angleLeft = -1.0471975f;
        views[i].fov.angleRight = 1.0471975f;
        views[i].fov.angleUp = 0.7853982f;
        views[i].fov.angleDown = -0.7853982f;
    }
    *viewCountOutput = fill;
    viewState->type = XR_TYPE_VIEW_STATE;
    XrSpaceLocationFlags location_flags = mock_location_flags();
    viewState->viewStateFlags = 0;
    if (location_flags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)
        viewState->viewStateFlags |= XR_VIEW_STATE_ORIENTATION_VALID_BIT;
    if (location_flags & XR_SPACE_LOCATION_POSITION_VALID_BIT)
        viewState->viewStateFlags |= XR_VIEW_STATE_POSITION_VALID_BIT;
    return XR_SUCCESS;
}

/* ---------------- actions / input ---------------- */

XrResult xrCreateActionSet(XrInstance instance, const XrActionSetCreateInfo *createInfo,
                           XrActionSet *actionSet) {
    mock_log("xrCreateActionSet");
    (void)instance;
    if (!createInfo || !actionSet) return XR_ERROR_RUNTIME_FAILURE;
    *actionSet = (XrActionSet)(uintptr_t)(0x6000 + (g_mock.next_action_set++ * 0x10));
    return XR_SUCCESS;
}

XrResult xrDestroyActionSet(XrActionSet actionSet) {
    mock_log("xrDestroyActionSet");
    (void)actionSet;
    return XR_SUCCESS;
}

XrResult xrCreateAction(XrActionSet actionSet, const XrActionCreateInfo *createInfo,
                        XrAction *action) {
    mock_log("xrCreateAction");
    (void)actionSet;
    if (!createInfo || !action) return XR_ERROR_RUNTIME_FAILURE;
    *action = (XrAction)(uintptr_t)(0x7000 + (g_mock.next_action++ * 0x10));
    return XR_SUCCESS;
}

XrResult xrDestroyAction(XrAction action) {
    mock_log("xrDestroyAction");
    (void)action;
    return XR_SUCCESS;
}

XrResult xrSuggestInteractionProfileBindings(
        XrInstance instance, const XrInteractionProfileSuggestedBinding *suggestedBindings) {
    mock_log("xrSuggestInteractionProfileBindings");
    (void)instance;
    if (!suggestedBindings) return XR_ERROR_RUNTIME_FAILURE;
    return XR_SUCCESS;
}

XrResult xrSyncActions(XrSession session, const XrActionsSyncInfo *syncInfo) {
    mock_log("xrSyncActions");
    (void)session;
    if (!syncInfo || syncInfo->countActiveActionSets == 0) return XR_ERROR_RUNTIME_FAILURE;
    return XR_SUCCESS;
}

XrResult xrCreateActionSpace(XrSession session, const XrActionSpaceCreateInfo *createInfo,
                             XrSpace *space) {
    mock_log("xrCreateActionSpace");
    (void)session;
    if (!createInfo || !space) return XR_ERROR_RUNTIME_FAILURE;
    *space = (XrSpace)(uintptr_t)(0x8000 + (g_mock.next_action_space++ * 0x10));
    return XR_SUCCESS;
}

XrResult xrGetActionStatePose(XrSession session, const XrActionStateGetInfo *getInfo,
                              XrActionStatePose *state) {
    mock_log("xrGetActionStatePose");
    (void)session; (void)getInfo;
    if (!state) return XR_ERROR_RUNTIME_FAILURE;
    memset(state, 0, sizeof(*state));
    state->type = XR_TYPE_ACTION_STATE_POSE;
    state->isActive = 1;
    return XR_SUCCESS;
}

XrResult xrGetActionStateFloat(XrSession session, const XrActionStateGetInfo *getInfo,
                               XrActionStateFloat *state) {
    mock_log("xrGetActionStateFloat");
    (void)session; (void)getInfo;
    if (!state) return XR_ERROR_RUNTIME_FAILURE;
    memset(state, 0, sizeof(*state));
    state->type = XR_TYPE_ACTION_STATE_FLOAT;
    const char *text = getenv("MOCK_OPENXR_ACTION_FLOAT");
    state->currentState = text ? strtof(text, NULL) : 0.75f;
    state->isActive = 1;
    return XR_SUCCESS;
}

XrResult xrGetActionStateBoolean(XrSession session, const XrActionStateGetInfo *getInfo,
                                 XrActionStateBoolean *state) {
    mock_log("xrGetActionStateBoolean");
    (void)session; (void)getInfo;
    if (!state) return XR_ERROR_RUNTIME_FAILURE;
    memset(state, 0, sizeof(*state));
    state->type = XR_TYPE_ACTION_STATE_BOOLEAN;
    const char *text = getenv("MOCK_OPENXR_ACTION_BOOL");
    state->currentState = text ? (XrBool32)(atoi(text) != 0) : 1;
    state->isActive = 1;
    return XR_SUCCESS;
}

/* ---------------- proc addr ---------------- */

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
XrResult xrGetInstanceProcAddr(XrInstance instance, const char *name,
                               PFN_xrVoidFunction *function) {
    (void)instance;
    if (!name || !function) return XR_ERROR_RUNTIME_FAILURE;
    *function = NULL;
    struct { const char *name; void *fn; } table[] = {
        { "xrCreateInstance", (void *)xrCreateInstance },
        { "xrGetInstanceProperties", (void *)xrGetInstanceProperties },
        { "xrDestroyInstance", (void *)xrDestroyInstance },
        { "xrEnumerateInstanceExtensionProperties", (void *)xrEnumerateInstanceExtensionProperties },
        { "xrGetSystem", (void *)xrGetSystem },
        { "xrCreateSession", (void *)xrCreateSession },
        { "xrDestroySession", (void *)xrDestroySession },
        { "xrBeginSession", (void *)xrBeginSession },
        { "xrEndSession", (void *)xrEndSession },
        { "xrRequestExitSession", (void *)xrRequestExitSession },
        { "xrPollEvent", (void *)xrPollEvent },
        { "xrStringToPath", (void *)xrStringToPath },
        { "xrEnumerateReferenceSpaces", (void *)xrEnumerateReferenceSpaces },
        { "xrCreateReferenceSpace", (void *)xrCreateReferenceSpace },
        { "xrDestroySpace", (void *)xrDestroySpace },
        { "xrLocateSpace", (void *)xrLocateSpace },
        { "xrEnumerateViewConfigurations", (void *)xrEnumerateViewConfigurations },
        { "xrEnumerateViewConfigurationViews", (void *)xrEnumerateViewConfigurationViews },
        { "xrEnumerateSwapchainFormats", (void *)xrEnumerateSwapchainFormats },
        { "xrCreateSwapchain", (void *)xrCreateSwapchain },
        { "xrDestroySwapchain", (void *)xrDestroySwapchain },
        { "xrEnumerateSwapchainImages", (void *)xrEnumerateSwapchainImages },
        { "xrAcquireSwapchainImage", (void *)xrAcquireSwapchainImage },
        { "xrWaitSwapchainImage", (void *)xrWaitSwapchainImage },
        { "xrReleaseSwapchainImage", (void *)xrReleaseSwapchainImage },
        { "xrWaitFrame", (void *)xrWaitFrame },
        { "xrBeginFrame", (void *)xrBeginFrame },
        { "xrEndFrame", (void *)xrEndFrame },
        { "xrLocateViews", (void *)xrLocateViews },
        { "xrCreateActionSet", (void *)xrCreateActionSet },
        { "xrDestroyActionSet", (void *)xrDestroyActionSet },
        { "xrCreateAction", (void *)xrCreateAction },
        { "xrDestroyAction", (void *)xrDestroyAction },
        { "xrSuggestInteractionProfileBindings", (void *)xrSuggestInteractionProfileBindings },
        { "xrSyncActions", (void *)xrSyncActions },
        { "xrCreateActionSpace", (void *)xrCreateActionSpace },
        { "xrGetActionStatePose", (void *)xrGetActionStatePose },
        { "xrGetActionStateFloat", (void *)xrGetActionStateFloat },
        { "xrGetActionStateBoolean", (void *)xrGetActionStateBoolean },
    };
    for (size_t i = 0; i < sizeof(table) / sizeof(table[0]); i++) {
        if (strcmp(name, table[i].name) == 0) {
            *function = (PFN_xrVoidFunction)table[i].fn;
            return XR_SUCCESS;
        }
    }
    return XR_SUCCESS; /* *function stays NULL: caller sees "unsupported" */
}
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

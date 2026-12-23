#include "xr_vr.h"

void xr_stereo_default_config(XrStereoConfig *cfg) {
    if (!cfg) return;
    cfg->ipd_m = 0.064f;
    cfg->fov_y_deg = 60.0f;
    cfg->near_plane = 0.05f;
    cfg->far_plane = 100.0f;
    cfg->split_vertical = 1;
}

static XrMat4 eye_projection(float half_ipd, const XrStereoConfig *cfg, int is_right) {
    (void)half_ipd; (void)is_right;
    /* Symmetric frustum, eyes offset in world space only. This is the
     * standard cardboard-style model: both eyes converge at infinity and
     * depth is correct for far scenes. True off-axis (near-plane-shifted)
     * frustums are a documented host refinement (docs/VR.md); the world-space
     * eye offset already gives correct binocular disparity. */
    return xr_mat4_perspective(cfg->fov_y_deg * (float)M_PI / 180.0f, 0.75f, cfg->near_plane, cfg->far_plane);
}

XrStereoFrame xr_stereo_frame(const XrStereoConfig *cfg, XrPose head_pose, float screen_w, float screen_h) {
    XrStereoConfig local;
    if (!cfg) { xr_stereo_default_config(&local); cfg = &local; }
    XrStereoFrame frame;
    XrVec3 right = xr_pose_right(head_pose);
    frame.left_eye = head_pose;
    frame.left_eye.pos = xr_vec3_sub(head_pose.pos, xr_vec3_scale(right, cfg->ipd_m * 0.5f));
    frame.right_eye = head_pose;
    frame.right_eye.pos = xr_vec3_add(head_pose.pos, xr_vec3_scale(right, cfg->ipd_m * 0.5f));
    frame.left_proj = eye_projection(-cfg->ipd_m * 0.5f, cfg, 0);
    frame.right_proj = eye_projection(cfg->ipd_m * 0.5f, cfg, 1);
    if (cfg->split_vertical && screen_w >= screen_h) {
        float half = screen_w * 0.5f;
        frame.left_viewport_x = 0.0f; frame.left_viewport_y = 0.0f;
        frame.left_viewport_w = half; frame.left_viewport_h = screen_h;
        frame.right_viewport_x = half; frame.right_viewport_y = 0.0f;
        frame.right_viewport_w = half; frame.right_viewport_h = screen_h;
    } else {
        float half = screen_h * 0.5f;
        frame.left_viewport_x = 0.0f; frame.left_viewport_y = 0.0f;
        frame.left_viewport_w = screen_w; frame.left_viewport_h = half;
        frame.right_viewport_x = 0.0f; frame.right_viewport_y = half;
        frame.right_viewport_w = screen_w; frame.right_viewport_h = half;
    }
    return frame;
}

/* xr_vr.h — stereo / split-screen mobile VR math (no positional tracking). */
#ifndef XR_VR_H
#define XR_VR_H

#include "xr_math.h"

typedef struct {
    float ipd_m;           /* interpupillary distance, metres (default 0.064) */
    float fov_y_deg;       /* vertical field of view per eye */
    float near_plane;
    float far_plane;
    int split_vertical;    /* 1 = left/right halves (landscape phones) */
} XrStereoConfig;

typedef struct {
    XrPose left_eye;    /* head pose shifted by -IPD/2 along head right */
    XrPose right_eye;   /* head pose shifted by +IPD/2 along head right */
    XrMat4 left_proj;
    XrMat4 right_proj;
    float left_viewport_x, left_viewport_y, left_viewport_w, left_viewport_h;
    float right_viewport_x, right_viewport_y, right_viewport_w, right_viewport_h;
} XrStereoFrame;

void xr_stereo_default_config(XrStereoConfig *cfg);
XrStereoFrame xr_stereo_frame(const XrStereoConfig *cfg, XrPose head_pose, float screen_w, float screen_h);

#endif

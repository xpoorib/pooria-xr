#include "xr_marker.h"
#include <stdlib.h>
#include <string.h>

/* ---------- template encode/decode ---------- */

void xr_marker_pattern_from_id(unsigned int id, unsigned char out_bits[XR_MARKER_BITS]) {
    for (int i = 0; i < 24; i++) out_bits[i] = (unsigned char)((id >> i) & 1u);
    int parity = 0;
    for (int i = 0; i < 24; i++) parity ^= out_bits[i];
    out_bits[24] = (unsigned char)parity;
}

int xr_marker_id_from_pattern(const unsigned char bits[XR_MARKER_BITS], unsigned int *out_id) {
    int parity = 0;
    for (int i = 0; i < 24; i++) parity ^= (bits[i] ? 1 : 0);
    if (parity != (bits[24] ? 1 : 0)) return 0;
    unsigned int id = 0;
    for (int i = 0; i < 24; i++) if (bits[i]) id |= (1u << i);
    if (out_id) *out_id = id;
    return 1;
}

/* ---------- bilinear sampling helpers ---------- */

static float bilinear(const unsigned char *img, int width, int height, float x, float y) {
    if (x < 0.0f || y < 0.0f || x > width - 1.0f || y > height - 1.0f) return 0.0f;
    int x0 = (int)x, y0 = (int)y;
    float fx = x - x0, fy = y - y0;
    if (x0 >= width - 1) { x0 = width - 2; fx = 1.0f; }
    if (y0 >= height - 1) { y0 = height - 2; fy = 1.0f; }
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
    float a = img[y0 * width + x0], b = img[y0 * width + x0 + 1];
    float c = img[(y0 + 1) * width + x0], d = img[(y0 + 1) * width + x0 + 1];
    return (a * (1.0f - fx) + b * fx) * (1.0f - fy) + (c * (1.0f - fx) + d * fx) * fy;
}

static XrVec3 quad_point(const XrVec3 corners[4], float u, float v) {
    /* Bilinear interpolation of a quad: (1-u)(1-v) TL + u(1-v) TR + uv BR + (1-u)v BL. */
    XrVec3 tl = corners[0], tr = corners[1], br = corners[2], bl = corners[3];
    float a = (1.0f - u) * (1.0f - v), b = u * (1.0f - v), c = u * v, d = (1.0f - u) * v;
    return xr_vec3(a * tl.x + b * tr.x + c * br.x + d * bl.x,
                   a * tl.y + b * tr.y + c * br.y + d * bl.y, 0.0f);
}

int xr_marker_sample_grid(const unsigned char *gray, int width, int height,
                          const XrVec3 corners[4], unsigned char out_bits[XR_MARKER_BITS]) {
    if (!gray || width < 8 || height < 8 || !corners || !out_bits) return 0;
    for (int r = 0; r < XR_MARKER_CELLS; r++)
        for (int c = 0; c < XR_MARKER_CELLS; c++) {
            XrVec3 p = quad_point(corners, (c + 0.5f) / XR_MARKER_CELLS, (r + 0.5f) / XR_MARKER_CELLS);
            out_bits[r * XR_MARKER_CELLS + c] = (bilinear(gray, width, height, p.x, p.y) >= 128.0f) ? 1 : 0;
        }
    return 1;
}

int xr_marker_validate_border(const unsigned char *gray, int width, int height,
                              const XrVec3 corners[4]) {
    if (!gray || width < 8 || height < 8 || !corners) return 0;
    /* Sample a ring just inside the quad edge (2% inset). At least 85% dark. */
    int dark = 0, total = 0;
    const int N = 16;
    for (int i = 0; i < N; i++) {
        float t = (i + 0.5f) / N;
        XrVec3 pts[4];
        pts[0] = quad_point(corners, t, 0.02f);
        pts[1] = quad_point(corners, t, 0.98f);
        pts[2] = quad_point(corners, 0.02f, t);
        pts[3] = quad_point(corners, 0.98f, t);
        for (int k = 0; k < 4; k++) {
            total++;
            if (bilinear(gray, width, height, pts[k].x, pts[k].y) < 128.0f) dark++;
        }
    }
    return total > 0 && dark * 100 >= 85 * total;
}

/* ---------- homography (DLT, 8 unknowns, Gaussian elimination) ---------- */

static int solve_linear(float *a, float *b, int n) {
    for (int col = 0; col < n; col++) {
        int pivot = col;
        for (int row = col + 1; row < n; row++)
            if (fabsf(a[row * n + col]) > fabsf(a[pivot * n + col])) pivot = row;
        if (fabsf(a[pivot * n + col]) < 1e-12f) return 0;
        if (pivot != col) {
            for (int k = col; k < n; k++) { float t = a[col * n + k]; a[col * n + k] = a[pivot * n + k]; a[pivot * n + k] = t; }
            float t = b[col]; b[col] = b[pivot]; b[pivot] = t;
        }
        for (int row = col + 1; row < n; row++) {
            float factor = a[row * n + col] / a[col * n + col];
            for (int k = col; k < n; k++) a[row * n + k] -= factor * a[col * n + k];
            b[row] -= factor * b[col];
        }
    }
    for (int row = n - 1; row >= 0; row--) {
        float sum = b[row];
        for (int k = row + 1; k < n; k++) sum -= a[row * n + k] * b[k];
        b[row] = sum / a[row * n + row];
    }
    return 1;
}

int xr_marker_pose(const XrVec3 corners[4], float fx, float fy, float cx, float cy,
                   float marker_size_m, XrPose *out_pose) {
    if (!corners || !out_pose || marker_size_m <= 0.0f || fx <= 0.0f || fy <= 0.0f) return 0;
    float half = marker_size_m * 0.5f;
    /* Plane points: TL(-h,+h), TR(+h,+h), BR(+h,-h), BL(-h,-h) in marker space. */
    float px[4] = { -half, half, half, -half };
    float py[4] = { half, half, -half, -half };
    float A[64], b[8];
    for (int i = 0; i < 4; i++) {
        float X = px[i], Y = py[i], u = corners[i].x, v = corners[i].y;
        float *r1 = &A[i * 8], *r2 = &A[(i + 4) * 8];
        r1[0] = X; r1[1] = Y; r1[2] = 1.0f; r1[3] = 0.0f; r1[4] = 0.0f; r1[5] = 0.0f; r1[6] = -u * X; r1[7] = -u * Y;
        r2[0] = 0.0f; r2[1] = 0.0f; r2[2] = 0.0f; r2[3] = X; r2[4] = Y; r2[5] = 1.0f; r2[6] = -v * X; r2[7] = -v * Y;
        b[i] = u; b[i + 4] = v;
    }
    if (!solve_linear(A, b, 8)) return 0;
    float h[9] = { b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], 1.0f };
    /* H = K * [r1 r2 t]. Recover [r1 r2 t] = K^-1 H. */
    XrVec3 r1 = xr_vec3((h[0] - cx * h[6]) / fx, (h[1] - cy * h[7]) / fy, h[6]);
    XrVec3 r2 = xr_vec3((h[3] - cx * h[7]) / fx, (h[4] - cy * h[8]) / fy, h[7]);
    XrVec3 t  = xr_vec3((h[2] - cx * h[8]) / fx, (h[5] - cy * h[8]) / fy, h[8]);
    float scale = xr_vec3_len(r1);
    if (scale < 1e-9f) return 0;
    r1 = xr_vec3_scale(r1, 1.0f / scale);
    r2 = xr_vec3_scale(r2, 1.0f / scale);
    t  = xr_vec3_scale(t, 1.0f / scale);
    /* Resolve the (R,t) / (-R,-t) ambiguity: in a -Z-forward camera frame
     * points in front of the camera have negative z. */
    if (t.z > 0.0f) { r1 = xr_vec3_scale(r1, -1.0f); r2 = xr_vec3_scale(r2, -1.0f); t = xr_vec3_scale(t, -1.0f); }
    /* Orthonormalise: r2 -= (r1.r2) r1, then r3 = r1 x r2. */
    r2 = xr_vec3_sub(r2, xr_vec3_scale(r1, xr_vec3_dot(r1, r2)));
    if (xr_vec3_len(r2) < 1e-6f) return 0;
    r2 = xr_vec3_norm(r2);
    XrVec3 r3 = xr_vec3_cross(r1, r2);
    /* Build quaternion from rotation matrix with columns (r1, r2, r3). */
    float m[9] = { r1.x, r2.x, r3.x, r1.y, r2.y, r3.y, r1.z, r2.z, r3.z };
    float tr = m[0] + m[4] + m[8];
    XrQuat q;
    if (tr > 0.0f) {
        float s = sqrtf(tr + 1.0f) * 2.0f;
        q.w = 0.25f * s; q.x = (m[7] - m[5]) / s; q.y = (m[2] - m[6]) / s; q.z = (m[3] - m[1]) / s;
    } else if (m[0] > m[4] && m[0] > m[8]) {
        float s = sqrtf(1.0f + m[0] - m[4] - m[8]) * 2.0f;
        q.w = (m[7] - m[5]) / s; q.x = 0.25f * s; q.y = (m[1] + m[3]) / s; q.z = (m[2] + m[6]) / s;
    } else if (m[4] > m[8]) {
        float s = sqrtf(1.0f + m[4] - m[0] - m[8]) * 2.0f;
        q.w = (m[2] - m[6]) / s; q.x = (m[1] + m[3]) / s; q.y = 0.25f * s; q.z = (m[5] + m[7]) / s;
    } else {
        float s = sqrtf(1.0f + m[8] - m[0] - m[4]) * 2.0f;
        q.w = (m[3] - m[1]) / s; q.x = (m[2] + m[6]) / s; q.y = (m[5] + m[7]) / s; q.z = 0.25f * s;
    }
    out_pose->pos = t;
    out_pose->rot = xr_quat_normalize(q);
    return 1;
}

/* ---------- frame scan: largest dark component -> quad -> decode ---------- */

int xr_marker_scan(const unsigned char *gray, int width, int height,
                   float fx, float fy, float cx, float cy,
                   float marker_size_m, XrMarkerDetection *out) {
    if (!gray || !out || width < 16 || height < 16) return 0;
    int n = width * height;
    int *labels = (int *)calloc((size_t)n, sizeof(int));
    if (!labels) return 0;
    int next_label = 1;
    int best_label = 0;
    long best_bbox_area = 0;
    for (int start = 0; start < n; start++) {
        if (gray[start] >= 128 || labels[start]) continue;
        /* BFS flood fill for one dark component. */
        int *stack = (int *)malloc(sizeof(int) * (size_t)n);
        if (!stack) { free(labels); return 0; }
        int sp = 0, area = 0;
        int minx = width, maxx = 0, miny = height, maxy = 0;
        stack[sp++] = start;
        labels[start] = next_label;
        while (sp > 0) {
            int idx = stack[--sp];
            int x = idx % width, y = idx / width;
            area++;
            if (x < minx) minx = x;
            if (x > maxx) maxx = x;
            if (y < miny) miny = y;
            if (y > maxy) maxy = y;
            const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
            for (int k = 0; k < 4; k++) {
                int nx = x + dx[k], ny = y + dy[k];
                if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;
                int ni = ny * width + nx;
                if (gray[ni] < 128 && !labels[ni]) { labels[ni] = next_label; stack[sp++] = ni; }
            }
        }
        free(stack);
        int bw = maxx - minx + 1, bh = maxy - miny + 1;
        float aspect = bw > 0 ? (float)bw / (float)bh : 0.0f;
        /* The marker's black border ring is a hollow square: its pixel
         * fill is only ~30% of its bounding box, so select by bounding-box
         * area (interior black cells form much smaller boxes). The quad
         * must also sit inside the frame with a small margin and not
         * swallow most of the view — noise blobs spanning the frame are
         * rejected here rather than by weaker checks downstream. */
        if ((long)bw * bh > best_bbox_area && aspect > 0.55f && aspect < 1.8f && bw >= 16 && bh >= 16 &&
            minx >= 4 && miny >= 4 && maxx < width - 4 && maxy < height - 4 &&
            (long)bw * bh * 5L <= (long)width * height * 3L) {
            best_bbox_area = (long)bw * bh;
            best_label = next_label;
        }
        next_label++;
    }
    if (best_label == 0) { free(labels); return 0; }
    /* Corner extraction: extreme points by (x+y), (x-y), (-x+y), (-x-y).
     * min(x+y)=TL, max(x-y)=TR, max(-x+y)=BL, min(-x-y)=BR. */
    XrVec3 corners[4];
    float best_sum[4] = { 1e30f, -1e30f, -1e30f, 1e30f };
    XrVec3 best_pt[4] = { {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0} };
    for (int i = 0; i < n; i++) {
        if (labels[i] != best_label) continue;
        float x = (float)(i % width), y = (float)(i / width);
        if (x + y < best_sum[0]) { best_sum[0] = x + y; best_pt[0] = xr_vec3(x, y, 0); }
        if (x - y > best_sum[1]) { best_sum[1] = x - y; best_pt[1] = xr_vec3(x, y, 0); }
        if (-x + y > best_sum[2]) { best_sum[2] = -x + y; best_pt[2] = xr_vec3(x, y, 0); }
        if (-x - y < best_sum[3]) { best_sum[3] = -x - y; best_pt[3] = xr_vec3(x, y, 0); }
    }
    free(labels);
    corners[0] = best_pt[0]; corners[1] = best_pt[1];
    corners[2] = best_pt[3]; corners[3] = best_pt[2];
    /* Outward pixel centres sit on the border edge; nudge inward by half a pixel. */
    for (int k = 0; k < 4; k++) {
        XrVec3 centre = xr_vec3(0, 0, 0);
        for (int j = 0; j < 4; j++) centre = xr_vec3_add(centre, corners[j]);
        centre = xr_vec3_scale(centre, 0.25f);
        XrVec3 to_centre = xr_vec3_sub(centre, corners[k]);
        corners[k] = xr_vec3_add(corners[k], xr_vec3_scale(xr_vec3_norm(to_centre), 0.5f));
    }
    unsigned char bits[XR_MARKER_BITS];
    if (!xr_marker_sample_grid(gray, width, height, corners, bits)) return 0;
    if (!xr_marker_validate_border(gray, width, height, corners)) return 0;
    unsigned int id = 0;
    if (!xr_marker_id_from_pattern(bits, &id)) return 0;
    XrPose pose;
    if (!xr_marker_pose(corners, fx, fy, cx, cy, marker_size_m, &pose)) return 0;
    out->id = (int)id;
    out->pose = pose;
    out->confidence = 0.9f;
    return 1;
}

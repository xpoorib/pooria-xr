#include "xr_ray.h"

static XrHit miss(void) { XrHit h; h.hit = 0; h.t = -1.0f; h.point = xr_vec3(0, 0, 0); h.normal = xr_vec3(0, 0, 0); return h; }
static XrHit make_hit(float t, XrVec3 point, XrVec3 normal) {
    XrHit h; h.hit = 1; h.t = t; h.point = point; h.normal = normal; return h;
}

XrRay xr_ray_make(XrVec3 origin, XrVec3 dir) {
    XrRay r; r.origin = origin; r.dir = xr_vec3_norm(dir); return r;
}

XrHit xr_ray_sphere(XrRay ray, XrVec3 center, float radius) {
    XrVec3 oc = xr_vec3_sub(ray.origin, center);
    float b = xr_vec3_dot(oc, ray.dir);
    float c = xr_vec3_dot(oc, oc) - radius * radius;
    float disc = b * b - c;
    if (disc < 0.0f) return miss();
    float root = sqrtf(disc);
    float t = -b - root;
    if (t < 0.0f) t = -b + root; /* origin inside sphere: take exit */
    if (t < 0.0f) return miss();
    XrVec3 point = xr_vec3_add(ray.origin, xr_vec3_scale(ray.dir, t));
    return make_hit(t, point, xr_vec3_norm(xr_vec3_sub(point, center)));
}

XrHit xr_ray_plane(XrRay ray, XrVec3 plane_point, XrVec3 plane_normal) {
    XrVec3 n = xr_vec3_norm(plane_normal);
    float denom = xr_vec3_dot(ray.dir, n);
    if (fabsf(denom) < 1e-9f) return miss();
    float t = xr_vec3_dot(xr_vec3_sub(plane_point, ray.origin), n) / denom;
    if (t < 0.0f) return miss();
    return make_hit(t, xr_vec3_add(ray.origin, xr_vec3_scale(ray.dir, t)), n);
}

XrHit xr_ray_aabb(XrRay ray, XrVec3 min_corner, XrVec3 max_corner) {
    float tmin = 0.0f, tmax = 1e30f;
    float origin[3] = { ray.origin.x, ray.origin.y, ray.origin.z };
    float dir[3] = { ray.dir.x, ray.dir.y, ray.dir.z };
    float lo[3] = { min_corner.x, min_corner.y, min_corner.z };
    float hi[3] = { max_corner.x, max_corner.y, max_corner.z };
    for (int axis = 0; axis < 3; axis++) {
        if (fabsf(dir[axis]) < 1e-12f) {
            if (origin[axis] < lo[axis] || origin[axis] > hi[axis]) return miss();
        } else {
            float t1 = (lo[axis] - origin[axis]) / dir[axis];
            float t2 = (hi[axis] - origin[axis]) / dir[axis];
            if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; }
            if (t1 > tmin) tmin = t1;
            if (t2 < tmax) tmax = t2;
            if (tmax < tmin) return miss();
        }
    }
    XrVec3 point = xr_vec3_add(ray.origin, xr_vec3_scale(ray.dir, tmin));
    /* Dominant entry axis as a cheap normal approximation. */
    XrVec3 n = xr_vec3(0, 0, 0);
    XrVec3 local = point;
    float d = 1e30f;
    if (fabsf(local.x - lo[0]) < d) { d = fabsf(local.x - lo[0]); n = xr_vec3(-1, 0, 0); }
    if (fabsf(local.x - hi[0]) < d) { d = fabsf(local.x - hi[0]); n = xr_vec3(1, 0, 0); }
    if (fabsf(local.y - lo[1]) < d) { d = fabsf(local.y - lo[1]); n = xr_vec3(0, -1, 0); }
    if (fabsf(local.y - hi[1]) < d) { d = fabsf(local.y - hi[1]); n = xr_vec3(0, 1, 0); }
    if (fabsf(local.z - lo[2]) < d) { d = fabsf(local.z - lo[2]); n = xr_vec3(0, 0, -1); }
    if (fabsf(local.z - hi[2]) < d) { n = xr_vec3(0, 0, 1); }
    return make_hit(tmin, point, n);
}

XrHit xr_ray_triangle(XrRay ray, XrVec3 v0, XrVec3 v1, XrVec3 v2) {
    /* Double-sided (no backface culling) — sufficient for the MVP. */
    XrVec3 e1 = xr_vec3_sub(v1, v0), e2 = xr_vec3_sub(v2, v0);
    XrVec3 p = xr_vec3_cross(ray.dir, e2);
    float det = xr_vec3_dot(e1, p);
    if (fabsf(det) < 1e-9f) return miss();
    float inv = 1.0f / det;
    XrVec3 s = xr_vec3_sub(ray.origin, v0);
    float u = xr_vec3_dot(s, p) * inv;
    if (u < 0.0f || u > 1.0f) return miss();
    XrVec3 q = xr_vec3_cross(s, e1);
    float v = xr_vec3_dot(ray.dir, q) * inv;
    if (v < 0.0f || u + v > 1.0f) return miss();
    float t = xr_vec3_dot(e2, q) * inv;
    if (t < 0.0f) return miss();
    return make_hit(t, xr_vec3_add(ray.origin, xr_vec3_scale(ray.dir, t)), xr_vec3_norm(xr_vec3_cross(e1, e2)));
}

XrHit xr_ray_nearest(const XrHit *hits, int count) {
    XrHit best = miss();
    for (int i = 0; i < count; i++)
        if (hits[i].hit && (!best.hit || hits[i].t < best.t)) best = hits[i];
    return best;
}

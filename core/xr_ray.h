/* xr_ray.h — ray casting against primitives, in world space.
 * Rays are origin + direction (direction is normalised on entry).
 * Hit distances are the ray parameter t along the normalised direction.
 */
#ifndef XR_RAY_H
#define XR_RAY_H

#include "xr_math.h"

typedef struct { XrVec3 origin; XrVec3 dir; } XrRay;

typedef struct {
    int hit;
    float t;
    XrVec3 point;
    XrVec3 normal;
} XrHit;

XrRay xr_ray_make(XrVec3 origin, XrVec3 dir);
XrHit xr_ray_sphere(XrRay ray, XrVec3 center, float radius);
XrHit xr_ray_plane(XrRay ray, XrVec3 plane_point, XrVec3 plane_normal);
XrHit xr_ray_aabb(XrRay ray, XrVec3 min_corner, XrVec3 max_corner);
XrHit xr_ray_triangle(XrRay ray, XrVec3 v0, XrVec3 v1, XrVec3 v2);
XrHit xr_ray_nearest(const XrHit *hits, int count);

#endif

#include "xr_scene.h"
#include "xr_ray.h"
#include <string.h>

void xr_scene_init(XrScene *scene) { if (scene) { scene->count = 0; memset(scene->entities, 0, sizeof(scene->entities)); } }

int xr_scene_add(XrScene *scene, const XrEntity *entity) {
    if (!scene || !entity || scene->count >= XR_SCENE_MAX_ENTITIES) return 0;
    if (xr_scene_find(scene, entity->id)) return 0;
    scene->entities[scene->count++] = *entity;
    return 1;
}

int xr_scene_remove(XrScene *scene, int id) {
    if (!scene) return 0;
    for (int i = 0; i < scene->count; i++) {
        if (scene->entities[i].id == id) {
            memmove(&scene->entities[i], &scene->entities[i + 1],
                    sizeof(XrEntity) * (size_t)(scene->count - i - 1));
            scene->count--;
            return 1;
        }
    }
    return 0;
}

const XrEntity *xr_scene_find(const XrScene *scene, int id) {
    if (!scene) return 0;
    for (int i = 0; i < scene->count; i++) if (scene->entities[i].id == id) return &scene->entities[i];
    return 0;
}

int xr_scene_set_pose(XrScene *scene, int id, XrPose pose) {
    XrEntity *e = 0;
    if (!scene) return 0;
    for (int i = 0; i < scene->count; i++) if (scene->entities[i].id == id) e = &scene->entities[i];
    if (!e) return 0;
    e->pose = pose;
    return 1;
}

int xr_scene_set_visible(XrScene *scene, int id, int visible) {
    if (!scene) return 0;
    for (int i = 0; i < scene->count; i++)
        if (scene->entities[i].id == id) { scene->entities[i].visible = visible ? 1 : 0; return 1; }
    return 0;
}

int xr_scene_raycast(const XrScene *scene, XrRay ray, int *out_id) {
    if (!scene) return 0;
    float best_t = 1e30f;
    int best_id = -1;
    for (int i = 0; i < scene->count; i++) {
        const XrEntity *e = &scene->entities[i];
        if (!e->visible) continue;
        XrHit hit;
        float s = e->scale > 0.0f ? e->scale : 1.0f;
        switch (e->shape) {
            case XR_SHAPE_SPHERE:
                hit = xr_ray_sphere(ray, e->pose.pos, s * 0.5f);
                break;
            case XR_SHAPE_PLANE: {
                XrVec3 normal = xr_quat_rotate(e->pose.rot, xr_vec3(0, 1, 0));
                hit = xr_ray_plane(ray, e->pose.pos, normal);
                /* Reject hits outside the plane's unit extent. */
                if (hit.hit) {
                    XrVec3 local = xr_quat_rotate(xr_quat_conjugate(e->pose.rot), xr_vec3_sub(hit.point, e->pose.pos));
                    if (fabsf(local.x) > s * 0.5f || fabsf(local.z) > s * 0.5f) hit.hit = 0;
                }
                break;
            }
            case XR_SHAPE_CUBE:
            case XR_SHAPE_CYLINDER:
            default: {
                /* Axis-aligned test in entity space (sufficient for the
                 * MVP; rotated boxes use the same local transform). */
                XrVec3 local_origin = xr_quat_rotate(xr_quat_conjugate(e->pose.rot), xr_vec3_sub(ray.origin, e->pose.pos));
                XrVec3 local_dir = xr_quat_rotate(xr_quat_conjugate(e->pose.rot), ray.dir);
                XrRay local_ray = xr_ray_make(local_origin, local_dir);
                hit = xr_ray_aabb(local_ray, xr_vec3(-s * 0.5f, -s * 0.5f, -s * 0.5f), xr_vec3(s * 0.5f, s * 0.5f, s * 0.5f));
                break;
            }
        }
        if (hit.hit && hit.t < best_t) { best_t = hit.t; best_id = e->id; }
    }
    if (best_id >= 0 && out_id) *out_id = best_id;
    return best_id >= 0;
}

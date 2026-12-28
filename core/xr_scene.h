/* xr_scene.h — small entity registry shared by host and tests.
 * Entities are value types (pose, scale, visibility, shape id). The
 * host renders them; POORIA scene logic mirrors this in modules/Scene.pooria.
 */
#ifndef XR_SCENE_H
#define XR_SCENE_H

#include "xr_math.h"
#include "xr_ray.h"

#define XR_SCENE_MAX_ENTITIES 256

typedef enum { XR_SHAPE_CUBE = 1, XR_SHAPE_SPHERE = 2, XR_SHAPE_PLANE = 3, XR_SHAPE_CYLINDER = 4 } XrShape;

typedef struct {
    int id;
    char name[32];
    XrShape shape;
    XrPose pose;
    float scale;
    float r, g, b; /* 0..1 */
    int visible;
} XrEntity;

typedef struct {
    XrEntity entities[XR_SCENE_MAX_ENTITIES];
    int count;
} XrScene;

void xr_scene_init(XrScene *scene);
int  xr_scene_add(XrScene *scene, const XrEntity *entity); /* 1 on success, 0 when full or duplicate id */
int  xr_scene_remove(XrScene *scene, int id);
const XrEntity *xr_scene_find(const XrScene *scene, int id);
int  xr_scene_set_pose(XrScene *scene, int id, XrPose pose);
int  xr_scene_set_visible(XrScene *scene, int id, int visible);
int  xr_scene_raycast(const XrScene *scene, XrRay ray, int *out_id); /* nearest hit, 1 on hit */

#endif

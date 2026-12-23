# Scene.por — entity registry for POORIA XR scenes (mirrors core/xr_scene.c).
# Entities are Maps (id, name, shape, x, y, z, scale, r, g, b, visible)
# so scenes stay JSON-serialisable and match the Android host's scene
# files. Shape is one of "cube", "sphere", "plane", "cylinder".

use Math.
use Collections.
use Conversion.
use "XR".
use "Ray".

function make_entity(id as Int, name as Text, shape as Text, x as Num, y as Num, z as Num, scale as Num, r as Num, g as Num, b as Num) as Map[Any, Any]
  return {
    "id": id, "name": name, "shape": shape,
    "x": x, "y": y, "z": z, "scale": scale,
    "r": r, "g": g, "b": b, "visible": true
  }.
end

function entity_id(entity as Map[Any, Any]) as Int
  return Conversion.expect_int(entity["id"]).
end

function entity_visible(entity as Map[Any, Any]) as Bool
  return Conversion.expect_bool(entity["visible"]).
end

function find_index(entities as List[Any], id as Int) as Int
  let i as Int be 0.
  for candidate in entities do
    if entity_id(Conversion.expect_map(candidate)) == id then
      return i.
    end
    set i to i + 1.
  end
  return -1.
end

function add(entities as List[Any], entity as Map[Any, Any]) as List[Any]
  if find_index(entities, entity_id(entity)) != -1 then
    return entities.
  end
  return Collections.push(entities, entity).
end

function remove_by_id(entities as List[Any], id as Int) as List[Any]
  let index as Int be find_index(entities, id).
  if index == -1 then
    return entities.
  end
  # Collections.remove_at mutates the list in place and returns the
  # removed element (Any), so call it for effect and return the list.
  Collections.remove_at(entities, index).
  return entities.
end

function set_pose(entities as List[Any], id as Int, pose as Pose) as List[Any]
  let index as Int be find_index(entities, id).
  if index == -1 then
    return entities.
  end
  let entity as Map[Any, Any] be Conversion.expect_map(entities[index]).
  set entity["x"] to pose.x.
  set entity["y"] to pose.y.
  set entity["z"] to pose.z.
  set entities[index] to entity.
  return entities.
end

function set_visible(entities as List[Any], id as Int, visible as Bool) as List[Any]
  let index as Int be find_index(entities, id).
  if index == -1 then
    return entities.
  end
  let entity as Map[Any, Any] be Conversion.expect_map(entities[index]).
  set entity["visible"] to visible.
  set entities[index] to entity.
  return entities.
end

function count_visible(entities as List[Any]) as Int
  let count as Int be 0.
  for candidate in entities do
    if entity_visible(Conversion.expect_map(candidate)) then
      set count to count + 1.
    end
  end
  return count.
end

# Nearest visible entity hit by the ray, as [id, t]; [-1, -1.0] on miss.
# Cubes/cylinders are tested as axis-aligned boxes of `scale` in world
# space (the POORIA mirror of the C core's local-frame box test);
# spheres as spheres; planes as bounded planes facing +Y.
function raycast(entities as List[Any], ray as Ray) as List[Any]
  let best_id as Int be -1.
  let best_t as Num be 1000000000.0.
  for candidate in entities do
    let entity as Map[Any, Any] be Conversion.expect_map(candidate).
    if not entity_visible(entity) then
      continue.
    end
    let px as Num be Conversion.expect_num(entity["x"]).
    let py as Num be Conversion.expect_num(entity["y"]).
    let pz as Num be Conversion.expect_num(entity["z"]).
    let scale as Num be Conversion.expect_num(entity["scale"]).
    let hit as Hit be Ray.miss().
    if Conversion.expect_text(entity["shape"]) == "sphere" then
      set hit to Ray.ray_sphere(ray, XR.vec(px, py, pz), scale / 2.0).
    else if Conversion.expect_text(entity["shape"]) == "plane" then
      set hit to Ray.ray_plane(ray, XR.vec(px, py, pz), XR.vec(0.0, 1.0, 0.0)).
      if hit.hit then
        let local_x as Num be ray.ox + ray.dx * hit.t - px.
        let local_z as Num be ray.oz + ray.dz * hit.t - pz.
        if Math.abs_num(local_x) > scale / 2.0 or Math.abs_num(local_z) > scale / 2.0 then
          set hit to Ray.miss().
        end
      end
    else
      set hit to Ray.ray_aabb(ray, XR.vec(px - scale / 2.0, py - scale / 2.0, pz - scale / 2.0), XR.vec(px + scale / 2.0, py + scale / 2.0, pz + scale / 2.0)).
    end
    if hit.hit and hit.t < best_t then
      set best_t to hit.t.
      set best_id to entity_id(entity).
    end
  end
  return [best_id, best_t].
end

# Ray.por — ray casting against primitives (world space).
# Mirrors core/xr_ray.c. Rays are origin + normalised direction.
# Triangles are double-sided (no backface culling).

use Math.
use "XR".

type Ray {
  ox as Num,
  oy as Num,
  oz as Num,
  dx as Num,
  dy as Num,
  dz as Num
}

type Hit {
  hit as Bool,
  t as Num,
  nx as Num,
  ny as Num,
  nz as Num
}

function make_ray(origin as Vec3, dir as Vec3) as Ray
  let d as Vec3 be XR.vec_norm(dir).
  return Ray { ox: origin.x, oy: origin.y, oz: origin.z, dx: d.x, dy: d.y, dz: d.z }.
end

function miss() as Hit
  return Hit { hit: false, t: -1.0, nx: 0.0, ny: 0.0, nz: 0.0 }.
end

function ray_sphere(ray as Ray, center as Vec3, radius as Num) as Hit
  let ox as Num be ray.ox - center.x.
  let oy as Num be ray.oy - center.y.
  let oz as Num be ray.oz - center.z.
  let b as Num be ox * ray.dx + oy * ray.dy + oz * ray.dz.
  let c as Num be ox * ox + oy * oy + oz * oz - radius * radius.
  let disc as Num be b * b - c.
  if disc < 0.0 then
    return miss().
  end
  let root as Num be Math.sqrt(disc).
  let t as Num be 0.0 - b - root.
  if t < 0.0 then
    set t to 0.0 - b + root.
  end
  if t < 0.0 then
    return miss().
  end
  let px as Num be ray.ox + ray.dx * t.
  let py as Num be ray.oy + ray.dy * t.
  let pz as Num be ray.oz + ray.dz * t.
  let n as Vec3 be XR.vec_norm(XR.vec(px - center.x, py - center.y, pz - center.z)).
  return Hit { hit: true, t: t, nx: n.x, ny: n.y, nz: n.z }.
end

function ray_plane(ray as Ray, plane_point as Vec3, plane_normal as Vec3) as Hit
  let n as Vec3 be XR.vec_norm(plane_normal).
  let denom as Num be ray.dx * n.x + ray.dy * n.y + ray.dz * n.z.
  if Math.abs_num(denom) < 0.000000001 then
    return miss().
  end
  let t as Num be (plane_point.x - ray.ox) * n.x + (plane_point.y - ray.oy) * n.y + (plane_point.z - ray.oz) * n.z.
  set t to t / denom.
  if t < 0.0 then
    return miss().
  end
  return Hit { hit: true, t: t, nx: n.x, ny: n.y, nz: n.z }.
end

function ray_aabb(ray as Ray, min_corner as Vec3, max_corner as Vec3) as Hit
  let origins as List[Num] be [ray.ox, ray.oy, ray.oz].
  let dirs as List[Num] be [ray.dx, ray.dy, ray.dz].
  let los as List[Num] be [min_corner.x, min_corner.y, min_corner.z].
  let his as List[Num] be [max_corner.x, max_corner.y, max_corner.z].
  let tmin as Num be 0.0.
  let tmax as Num be 1000000000.0.
  let axis as Int be 0.
  while axis < 3 do
    if Math.abs_num(dirs[axis]) < 0.000000000001 then
      if origins[axis] < los[axis] or origins[axis] > his[axis] then
        return miss().
      end
    else
      let t1 as Num be (los[axis] - origins[axis]) / dirs[axis].
      let t2 as Num be (his[axis] - origins[axis]) / dirs[axis].
      if t1 > t2 then
        let tmp as Num be t1.
        set t1 to t2.
        set t2 to tmp.
      end
      if t1 > tmin then
        set tmin to t1.
      end
      if t2 < tmax then
        set tmax to t2.
      end
      if tmax < tmin then
        return miss().
      end
    end
    set axis to axis + 1.
  end
  let px as Num be ray.ox + ray.dx * tmin.
  let py as Num be ray.oy + ray.dy * tmin.
  let pz as Num be ray.oz + ray.dz * tmin.
  # Dominant entry axis as a cheap normal approximation.
  let n as Vec3 be XR.vec(0.0, 0.0, 0.0).
  let d as Num be 1000000000.0.
  if Math.abs_num(px - min_corner.x) < d then
    set d to Math.abs_num(px - min_corner.x).
    set n to XR.vec(-1.0, 0.0, 0.0).
  end
  if Math.abs_num(px - max_corner.x) < d then
    set d to Math.abs_num(px - max_corner.x).
    set n to XR.vec(1.0, 0.0, 0.0).
  end
  if Math.abs_num(py - min_corner.y) < d then
    set d to Math.abs_num(py - min_corner.y).
    set n to XR.vec(0.0, -1.0, 0.0).
  end
  if Math.abs_num(py - max_corner.y) < d then
    set d to Math.abs_num(py - max_corner.y).
    set n to XR.vec(0.0, 1.0, 0.0).
  end
  if Math.abs_num(pz - min_corner.z) < d then
    set d to Math.abs_num(pz - min_corner.z).
    set n to XR.vec(0.0, 0.0, -1.0).
  end
  if Math.abs_num(pz - max_corner.z) < d then
    set n to XR.vec(0.0, 0.0, 1.0).
  end
  return Hit { hit: true, t: tmin, nx: n.x, ny: n.y, nz: n.z }.
end

function ray_triangle(ray as Ray, v0 as Vec3, v1 as Vec3, v2 as Vec3) as Hit
  let e1 as Vec3 be XR.vec_sub(v1, v0).
  let e2 as Vec3 be XR.vec_sub(v2, v0).
  let rdir as Vec3 be XR.vec(ray.dx, ray.dy, ray.dz).
  let p as Vec3 be XR.vec_cross(rdir, e2).
  let det as Num be XR.vec_dot(e1, p).
  if Math.abs_num(det) < 0.000000001 then
    return miss().
  end
  let inv as Num be 1.0 / det.
  let s as Vec3 be XR.vec_sub(XR.vec(ray.ox, ray.oy, ray.oz), v0).
  let u as Num be XR.vec_dot(s, p) * inv.
  if u < 0.0 or u > 1.0 then
    return miss().
  end
  let q as Vec3 be XR.vec_cross(s, e1).
  let v as Num be XR.vec_dot(rdir, q) * inv.
  if v < 0.0 or u + v > 1.0 then
    return miss().
  end
  let t as Num be XR.vec_dot(e2, q) * inv.
  if t < 0.0 then
    return miss().
  end
  let n as Vec3 be XR.vec_norm(XR.vec_cross(e1, e2)).
  return Hit { hit: true, t: t, nx: n.x, ny: n.y, nz: n.z }.
end

# Nearest hit from a list of Hits; miss() when none hit.
function nearest(hits as List[Hit]) as Hit
  let best as Hit be miss().
  for h in hits do
    if h.hit and (not best.hit or h.t < best.t) then
      set best to h.
    end
  end
  return best.
end

# Ray module tests.
use Math.
use "../../modules/XR".
use "../../modules/Ray".

let failures as Int be 0.

function check(cond as Bool, label as Text) as Void
  if not cond then
    print("FAIL: " + label).
    set failures to failures + 1.
  end
end

function near(a as Num, b as Num, eps as Num) as Bool
  return Math.abs_num(a - b) <= eps.
end

let ray as Ray be Ray.make_ray(XR.vec(0.0, 0.0, 0.0), XR.vec(0.0, 0.0, -1.0)).
let sphere as Hit be Ray.ray_sphere(ray, XR.vec(0.0, 0.0, -5.0), 1.0).
check(sphere.hit and near(sphere.t, 4.0, 0.000001), "sphere hit").
check(not Ray.ray_sphere(ray, XR.vec(3.0, 0.0, -5.0), 1.0).hit, "sphere miss").

let plane as Hit be Ray.ray_plane(ray, XR.vec(0.0, 0.0, -3.0), XR.vec(0.0, 0.0, 1.0)).
check(plane.hit and near(plane.t, 3.0, 0.000001), "plane hit").

let box as Hit be Ray.ray_aabb(ray, XR.vec(-1.0, -1.0, -6.0), XR.vec(1.0, 1.0, -4.0)).
check(box.hit and near(box.t, 4.0, 0.000001), "aabb hit").

let tri as Hit be Ray.ray_triangle(ray, XR.vec(-1.0, -1.0, -5.0), XR.vec(1.0, -1.0, -5.0), XR.vec(0.0, 1.0, -5.0)).
check(tri.hit and near(tri.t, 5.0, 0.000001), "triangle hit").

# Nearest picks the closer hit.
let far as Hit be Ray.ray_sphere(ray, XR.vec(0.0, 0.0, -9.0), 1.0).
let best as Hit be Ray.nearest([far, sphere]).
check(near(best.t, 4.0, 0.000001), "nearest").

if failures == 0 then
  print("ALL OK").
else
  print(to_text(failures) + " failures").
  raise "test failures".
end

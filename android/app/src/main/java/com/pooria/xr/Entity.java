package com.pooria.xr;

/** Scene entity, mirroring core/xr_scene.h and modules/Scene.pooria. */
public final class Entity {
    public int id;
    public String name = "";
    public String shape = "cube";
    public double x, y, z;
    public double scale = 1.0;
    public double r, g, b;
    public boolean visible = true;
}

package com.pooria.xr;

/** Pose value (position + unit quaternion), matching core/xr_math.h. */
public final class XrPose {
    public double x, y, z;
    public double qx, qy, qz, qw;

    public XrPose() {
        this.qw = 1.0;
    }

    public XrPose(double x, double y, double z, double qx, double qy, double qz, double qw) {
        this.x = x; this.y = y; this.z = z;
        this.qx = qx; this.qy = qy; this.qz = qz; this.qw = qw;
    }

    public static XrPose identity() {
        return new XrPose();
    }

    /** Column-major model matrix: rotation * translation. */
    public float[] toMatrix() {
        double xx = qx * qx, yy = qy * qy, zz = qz * qz;
        double xy = qx * qy, xz = qx * qz, yz = qy * qz;
        double wx = qw * qx, wy = qw * qy, wz = qw * qz;
        float[] m = new float[16];
        m[0] = (float) (1.0 - 2.0 * (yy + zz));
        m[1] = (float) (2.0 * (xy + wz));
        m[2] = (float) (2.0 * (xz - wy));
        m[4] = (float) (2.0 * (xy - wz));
        m[5] = (float) (1.0 - 2.0 * (xx + zz));
        m[6] = (float) (2.0 * (yz + wx));
        m[8] = (float) (2.0 * (xz + wy));
        m[9] = (float) (2.0 * (yz - wx));
        m[10] = (float) (1.0 - 2.0 * (xx + yy));
        m[12] = (float) x;
        m[13] = (float) y;
        m[14] = (float) z;
        m[15] = 1.0f;
        return m;
    }

    /** Forward direction (-Z rotated by the quaternion). */
    public double[] forward() {
        double ux = qx, uy = qy, uz = qz;
        double cx = uy * -1.0 - uz * 0.0;
        double cy = uz * 0.0 - ux * -1.0;
        double cz = ux * 0.0 - uy * 0.0;
        double wcx = qw * cx, wcy = qw * cy, wcz = qw * cz;
        double c2x = uy * cz - uz * cy;
        double c2y = uz * cx - ux * cz;
        double c2z = ux * cy - uy * cx;
        return new double[]{
                2.0 * (wcx + c2x),
                2.0 * (wcy + c2y),
                -1.0 + 2.0 * (wcz + c2z)};
    }
}

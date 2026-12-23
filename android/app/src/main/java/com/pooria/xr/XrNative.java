package com.pooria.xr;

/** JNI bridge to the portable POORIA XR core (libpooriaxr.so). */
public final class XrNative {
    static {
        System.loadLibrary("pooriaxr");
    }

    private XrNative() {
    }

    /** Fuses one accelerometer + gyroscope sample.
     * Returns float[5] {qx, qy, qz, qw, driftDegrees}, or null. */
    public static native float[] nativeFusionUpdate(double[] accel, double[] gyro, double dtSeconds);

    /** Sets the orientation from Android's fused rotation vector. */
    public static native float[] nativeSetRotationVector(float x, float y, float z, float w);

    /** Scans a grayscale frame for a marker. Returns null when none is
     * found; otherwise float[9] {id, px, py, pz, qx, qy, qz, qw, confidence}. */
    public static native float[] nativeMarkerScan(byte[] gray, int width, int height,
                                                   float fx, float fy, float cx, float cy,
                                                   float markerSizeM);
}

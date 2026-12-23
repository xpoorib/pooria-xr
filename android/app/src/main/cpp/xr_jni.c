/* JNI bridge between the Android host and the portable POORIA XR core.
 *
 * Exposes exactly two operations:
 *   nativeFusionUpdate(accel, gyro, dt)  -> orientation quaternion + drift
 *   nativeMarkerScan(gray, w, h, ...)    -> marker id + camera-space pose
 *
 * No ARCore, no OpenXR, no network. All tracking math lives in
 * core/ and is unit-tested there.
 */
#include <jni.h>
#include <stdlib.h>
#include <string.h>
#include "xr_sensor.h"
#include "xr_marker.h"

static XrSensorState g_sensor;
static int g_sensor_init = 0;

static void ensure_sensor(void) {
    if (!g_sensor_init) {
        XrSensorConfig cfg = { 0.98f, 0.15f, 1.0f };
        xr_sensor_init(&g_sensor, &cfg);
        g_sensor_init = 1;
    }
}

/* accel/gyro: double[3] in m/s^2 and rad/s. Returns float[5]:
 * { qx, qy, qz, qw, drift_degrees }. */
JNIEXPORT jfloatArray JNICALL
Java_com_pooria_xr_XrNative_nativeFusionUpdate(JNIEnv *env, jclass cls,
                                               jdoubleArray accel, jdoubleArray gyro,
                                               jdouble dt_seconds) {
    (void)cls;
    if (!accel || !gyro || (*env)->GetArrayLength(env, accel) < 3 ||
        (*env)->GetArrayLength(env, gyro) < 3) {
        return 0;
    }
    jdouble a[3], g[3];
    (*env)->GetDoubleArrayRegion(env, accel, 0, 3, a);
    (*env)->GetDoubleArrayRegion(env, gyro, 0, 3, g);
    ensure_sensor();
    XrSensorConfig cfg = { 0.98f, 0.15f, 1.0f };
    xr_sensor_update(&g_sensor, &cfg, xr_vec3((float)a[0], (float)a[1], (float)a[2]),
                     xr_vec3((float)g[0], (float)g[1], (float)g[2]), (float)dt_seconds);
    XrQuat q = xr_sensor_orientation(&g_sensor);
    jfloatArray out = (*env)->NewFloatArray(env, 5);
    if (!out) return 0;
    jfloat vals[5] = { q.x, q.y, q.z, q.w, g_sensor.drift_degrees };
    (*env)->SetFloatArrayRegion(env, out, 0, 5, vals);
    return out;
}

/* Sets the orientation directly from Android's fused rotation vector
 * (preferred when the sensor exists). Returns float[5] as above. */
JNIEXPORT jfloatArray JNICALL
Java_com_pooria_xr_XrNative_nativeSetRotationVector(JNIEnv *env, jclass cls,
                                                    jfloat x, jfloat y, jfloat z, jfloat w) {
    (void)cls;
    ensure_sensor();
    xr_sensor_set_rotation_vector(&g_sensor, x, y, z, w);
    XrQuat q = xr_sensor_orientation(&g_sensor);
    jfloatArray out = (*env)->NewFloatArray(env, 5);
    if (!out) return 0;
    jfloat vals[5] = { q.x, q.y, q.z, q.w, g_sensor.drift_degrees };
    (*env)->SetFloatArrayRegion(env, out, 0, 5, vals);
    return out;
}

/* gray: 8-bit grayscale, row-major. Returns null when no marker is
 * found; otherwise float[9]: { id, px, py, pz, qx, qy, qz, qw, conf }. */
JNIEXPORT jfloatArray JNICALL
Java_com_pooria_xr_XrNative_nativeMarkerScan(JNIEnv *env, jclass cls,
                                             jbyteArray gray, jint width, jint height,
                                             jfloat fx, jfloat fy, jfloat cx, jfloat cy,
                                             jfloat marker_size_m) {
    (void)cls;
    if (!gray || width < 16 || height < 16 ||
        (*env)->GetArrayLength(env, gray) < width * height) {
        return 0;
    }
    unsigned char *buf = (unsigned char *)malloc((size_t)width * height);
    if (!buf) return 0;
    jbyte *ptr = (*env)->GetByteArrayElements(env, gray, 0);
    if (!ptr) { free(buf); return 0; }
    memcpy(buf, ptr, (size_t)width * height);
    (*env)->ReleaseByteArrayElements(env, gray, ptr, JNI_ABORT);
    XrMarkerDetection det;
    int found = xr_marker_scan(buf, width, height, fx, fy, cx, cy, marker_size_m, &det);
    free(buf);
    if (!found) return 0;
    jfloatArray out = (*env)->NewFloatArray(env, 9);
    if (!out) return 0;
    jfloat vals[9] = { (jfloat)det.id, det.pose.pos.x, det.pose.pos.y, det.pose.pos.z,
                       det.pose.rot.x, det.pose.rot.y, det.pose.rot.z, det.pose.rot.w,
                       det.confidence };
    (*env)->SetFloatArrayRegion(env, out, 0, 9, vals);
    return out;
}

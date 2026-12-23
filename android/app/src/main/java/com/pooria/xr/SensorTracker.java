package com.pooria.xr;

import android.content.Context;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;

/**
 * Orientation-only tracking (3-DOF). Prefers the fused rotation-vector
 * sensor; otherwise fuses accelerometer + gyroscope in the native core.
 * Position is never estimated — the head pose stays at the origin.
 */
public final class SensorTracker implements SensorEventListener {
    public interface Listener {
        void onOrientationChanged(XrPose pose, double driftDegrees);
    }

    private final SensorManager sensorManager;
    private final Listener listener;
    private volatile XrPose latest = XrPose.identity();
    private volatile double driftDegrees = 0.0;
    private Sensor rotationVectorSensor;
    private Sensor accelerometer;
    private Sensor gyroscope;
    private double[] lastAccel = new double[3];
    private double[] lastGyro = new double[3];
    private long lastGyroTimeNs = 0;
    private boolean running = false;

    public SensorTracker(Context context, Listener listener) {
        this.sensorManager = (SensorManager) context.getSystemService(Context.SENSOR_SERVICE);
        this.listener = listener;
    }

    public synchronized void start() {
        if (running) {
            return;
        }
        rotationVectorSensor = sensorManager.getDefaultSensor(Sensor.TYPE_ROTATION_VECTOR);
        accelerometer = sensorManager.getDefaultSensor(Sensor.TYPE_ACCELEROMETER);
        gyroscope = sensorManager.getDefaultSensor(Sensor.TYPE_GYROSCOPE);
        if (rotationVectorSensor != null) {
            sensorManager.registerListener(this, rotationVectorSensor, SensorManager.SENSOR_DELAY_GAME);
        } else if (accelerometer != null && gyroscope != null) {
            sensorManager.registerListener(this, accelerometer, SensorManager.SENSOR_DELAY_GAME);
            sensorManager.registerListener(this, gyroscope, SensorManager.SENSOR_DELAY_GAME);
        }
        running = true;
    }

    public synchronized void stop() {
        if (!running) {
            return;
        }
        sensorManager.unregisterListener(this);
        running = false;
    }

    public XrPose latestPose() {
        return latest;
    }

    public double driftDegrees() {
        return driftDegrees;
    }

    public boolean hasOrientationSensor() {
        return rotationVectorSensor != null || (accelerometer != null && gyroscope != null);
    }

    @Override
    public void onSensorChanged(SensorEvent event) {
        if (event.sensor.getType() == Sensor.TYPE_ROTATION_VECTOR) {
            if (event.values.length < 3) {
                return;
            }
            float w = event.values.length > 3 ? event.values[3]
                    : (float) Math.sqrt(Math.max(0.0, 1.0 - dot3(event.values)));
            float[] result = XrNative.nativeSetRotationVector(event.values[0], event.values[1], event.values[2], w);
            if (result != null) {
                latest = new XrPose(0, 0, 0, result[0], result[1], result[2], result[3]);
                driftDegrees = result[4];
                listener.onOrientationChanged(latest, driftDegrees);
            }
        } else if (event.sensor.getType() == Sensor.TYPE_ACCELEROMETER) {
            lastAccel[0] = event.values[0];
            lastAccel[1] = event.values[1];
            lastAccel[2] = event.values[2];
        } else if (event.sensor.getType() == Sensor.TYPE_GYROSCOPE) {
            if (lastGyroTimeNs != 0) {
                double dt = (event.timestamp - lastGyroTimeNs) / 1_000_000_000.0;
                float[] result = XrNative.nativeFusionUpdate(lastAccel, new double[]{
                        event.values[0], event.values[1], event.values[2]}, dt);
                if (result != null) {
                    latest = new XrPose(0, 0, 0, result[0], result[1], result[2], result[3]);
                    driftDegrees = result[4];
                    listener.onOrientationChanged(latest, driftDegrees);
                }
            }
            lastGyroTimeNs = event.timestamp;
        }
    }

    private static double dot3(float[] v) {
        return (double) v[0] * v[0] + (double) v[1] * v[1] + (double) v[2] * v[2];
    }

    @Override
    public void onAccuracyChanged(Sensor sensor, int accuracy) {
        // Orientation accuracy changes do not alter the fallback behaviour.
    }
}

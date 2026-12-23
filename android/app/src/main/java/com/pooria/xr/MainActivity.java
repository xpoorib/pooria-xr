package com.pooria.xr;

import android.Manifest;
import android.content.pm.PackageManager;
import android.graphics.SurfaceTexture;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.view.MotionEvent;
import android.view.TextureView;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.util.List;

/**
 * POORIA XR host activity. Modes:
 *   Viewer         orientation-only overlay (3-DOF)
 *   Marker AR      printed-marker anchoring (no ARCore)
 *   Mobile VR      split-screen stereo (no camera needed)
 *   Edu Game       marker-based scoring game
 *   Interactive 3D tap/drag/scale scene interaction
 *
 * Camera frames are processed on-device only and never stored.
 * Permission denial degrades gracefully: VR and orientation modes
 * keep working.
 */
public final class MainActivity extends android.app.Activity
        implements TextureView.SurfaceTextureListener,
        SensorTracker.Listener,
        CameraController.Listener {

    private static final int REQUEST_CAMERA = 1001;

    private GLSurfaceView glView;
    private TextureView cameraView;
    private TextView statusView;
    private XrRenderer renderer;
    private SensorTracker sensorTracker;
    private CameraController cameraController;
    private String mode = "viewer";
    private boolean modeNeedsCamera = true;
    private boolean cameraPaused;
    private List<Entity> entities;

    // Edu game state (mirrors examples/edu-game/main.por).
    private int eduScore;
    private int eduRound = 1;
    private final int[] eduTargets = {7, 42, 3};
    private boolean eduFinished;

    // Interactive 3D state.
    private Entity selectedEntity;
    private float lastTouchX;
    private float lastTouchY;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);

        LinearLayout toolbar = new LinearLayout(this);
        toolbar.setOrientation(LinearLayout.HORIZONTAL);
        toolbar.addView(modeButton("Viewer", "viewer"));
        toolbar.addView(modeButton("Marker AR", "marker"));
        toolbar.addView(modeButton("Mobile VR", "vr"));
        toolbar.addView(modeButton("Edu Game", "edu"));
        toolbar.addView(modeButton("Interactive 3D", "interactive"));
        Button pauseButton = new Button(this);
        pauseButton.setText("Pause camera");
        pauseButton.setOnClickListener(v -> toggleCameraPause());
        toolbar.addView(pauseButton);
        root.addView(toolbar);

        cameraView = new TextureView(this);
        cameraView.setSurfaceTextureListener(this);
        cameraView.setVisibility(View.INVISIBLE);
        root.addView(cameraView);

        glView = new GLSurfaceView(this);
        glView.setEGLContextClientVersion(2);
        renderer = new XrRenderer();
        glView.setRenderer(renderer);
        glView.setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
        root.addView(glView, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 1.0f));

        statusView = new TextView(this);
        statusView.setText("POORIA XR — choose a mode. Tracking is orientation-only (3-DOF) unless a marker is locked.");
        root.addView(statusView);

        setContentView(root);

        sensorTracker = new SensorTracker(this, this);
        cameraController = new CameraController(this, this);
        loadMode("viewer");
    }

    private Button modeButton(String label, String modeName) {
        Button button = new Button(this);
        button.setText(label);
        button.setOnClickListener(v -> loadMode(modeName));
        return button;
    }

    private void loadMode(String modeName) {
        mode = modeName;
        cameraPaused = false;
        eduScore = 0;
        eduRound = 1;
        eduFinished = false;
        selectedEntity = null;
        String asset;
        boolean stereo = false;
        boolean markerAnchored = false;
        boolean needsCamera = true;
        switch (modeName) {
            case "marker":
                asset = "scene-marker-ar.json";
                markerAnchored = true;
                break;
            case "vr":
                asset = "scene-mobile-vr.json";
                stereo = true;
                needsCamera = false;
                break;
            case "edu":
                asset = "scene-edu-game.json";
                markerAnchored = true;
                break;
            case "interactive":
                asset = "scene-interactive-3d.json";
                break;
            default:
                asset = "scene-viewer.json";
                break;
        }
        try {
            entities = SceneLoader.load(this, asset);
            renderer.setEntities(entities);
        } catch (Exception e) {
            statusView.setText("Failed to load scene: " + e.getMessage());
            entities = new java.util.ArrayList<>();
        }
        renderer.setStereoMode(stereo);
        renderer.setMarkerAnchored(markerAnchored);
        renderer.setMarkerPose(null);
        modeNeedsCamera = needsCamera;
        renderer.setCameraEnabled(needsCamera && !cameraPaused);
        startCameraIfNeeded(needsCamera);
        statusView.setText("Mode: " + modeName + " (" + entities.size() + " entities)");
    }

    private void startCameraIfNeeded(boolean needsCamera) {
        if (!needsCamera || cameraPaused) {
            cameraController.stop();
            return;
        }
        if (!cameraController.hasCameraPermission()) {
            ActivityCompat.requestPermissions(this,
                    new String[]{Manifest.permission.CAMERA}, REQUEST_CAMERA);
            return;
        }
        if (cameraView.getSurfaceTexture() != null) {
            cameraController.start(cameraView, mode.equals("marker") || mode.equals("edu"));
        }
    }

    private void toggleCameraPause() {
        cameraPaused = !cameraPaused;
        if (cameraPaused) {
            cameraController.stop();
            renderer.setCameraEnabled(false);
            statusView.setText("Camera paused (privacy). Sensor-only modes still work.");
        } else {
            statusView.setText("Camera resumed.");
            startCameraIfNeeded(true);
        }
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        if (requestCode == REQUEST_CAMERA) {
            if (grantResults.length > 0 && grantResults[0] == PackageManager.PERMISSION_GRANTED) {
                startCameraIfNeeded(true);
            } else {
                statusView.setText("Camera permission denied. VR and sensor modes still work; camera modes need it.");
            }
        }
    }

    // ---- SurfaceTextureListener ----

    @Override
    public void onSurfaceTextureAvailable(SurfaceTexture surface, int width, int height) {
        renderer.setCameraSurfaceTexture(surface);
        if (!cameraPaused) {
            startCameraIfNeeded(true);
        }
    }

    @Override
    public boolean onSurfaceTextureDestroyed(SurfaceTexture surface) {
        cameraController.stop();
        return true;
    }

    @Override
    public void onSurfaceTextureSizeChanged(SurfaceTexture surface, int width, int height) {
        // Preview resizes are handled by CameraController.
    }

    @Override
    public void onSurfaceTextureUpdated(SurfaceTexture surface) {
        // Frames are consumed by the GL renderer; nothing to do here.
    }

    // ---- SensorTracker.Listener ----

    @Override
    public void onOrientationChanged(XrPose pose, double driftDegrees) {
        renderer.setHeadPose(pose);
        if (driftDegrees > 15.0) {
            statusView.setText("Gyro drift estimate: " + Math.round(driftDegrees)
                    + " degrees since last absolute reset. Orientation only — no position.");
        }
    }

    // ---- CameraController.Listener ----

    @Override
    public void onFrame(byte[] gray160x120) {
        if (cameraPaused || gray160x120 == null) {
            return;
        }
        float[] result = XrNative.nativeMarkerScan(gray160x120, 160, 120,
                300.0f, 300.0f, 80.0f, 60.0f, 0.1f);
        if (result == null) {
            if (mode.equals("marker") || mode.equals("edu")) {
                renderer.setMarkerPose(null);
            }
            return;
        }
        int id = (int) result[0];
        XrPose pose = new XrPose(result[1], result[2], result[3], result[4], result[5], result[6], result[7]);
        renderer.setMarkerPose(pose);
        if (mode.equals("edu")) {
            playEduRound(id);
        } else {
            statusView.setText("Marker " + id + " locked (confidence " + Math.round(result[8] * 100) + "%)");
        }
    }

    private void playEduRound(int decodedId) {
        if (eduFinished) {
            return;
        }
        int target = eduTargets[eduRound - 1];
        if (decodedId == target) {
            eduScore += 10;
            statusView.setText("Round " + eduRound + ": found marker " + decodedId + " (+10). Score: " + eduScore);
            eduRound++;
            if (eduRound > eduTargets.length) {
                eduFinished = true;
            }
        } else {
            eduScore = Math.max(0, eduScore - 3);
            statusView.setText("Round " + eduRound + ": wrong marker " + decodedId + " (-3). Score: " + eduScore);
        }
    }

    @Override
    public void onCameraError(String message) {
        runOnUiThread(() -> statusView.setText("Camera: " + message));
    }

    // ---- lifecycle ----

    @Override
    protected void onResume() {
        super.onResume();
        glView.onResume();
        sensorTracker.start();
        startCameraIfNeeded(modeNeedsCamera);
    }

    @Override
    protected void onPause() {
        super.onPause();
        glView.onPause();
        sensorTracker.stop();
        cameraController.stop();
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        if (!"interactive".equals(mode) || event.getPointerCount() != 1) {
            return super.onTouchEvent(event);
        }
        switch (event.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
                lastTouchX = event.getX();
                lastTouchY = event.getY();
                selectedEntity = pickEntity(event.getX(), event.getY());
                if (selectedEntity != null) {
                    statusView.setText("Selected: " + selectedEntity.name);
                }
                break;
            case MotionEvent.ACTION_MOVE:
                if (selectedEntity != null) {
                    selectedEntity.x += (event.getX() - lastTouchX) / 400.0;
                    lastTouchX = event.getX();
                    lastTouchY = event.getY();
                }
                break;
            default:
                break;
        }
        return true;
    }

    /** Screen-space pick: nearest entity whose screen projection is near the tap. */
    private Entity pickEntity(float screenX, float screenY) {
        Entity best = null;
        double bestDistance = Double.MAX_VALUE;
        XrPose head = sensorTracker.latestPose();
        double[] forward = head.forward();
        for (Entity entity : entities) {
            if (!entity.visible) {
                continue;
            }
            double dx = entity.x - head.x;
            double dy = entity.y - head.y;
            double dz = entity.z - head.z;
            double along = dx * forward[0] + dy * forward[1] + dz * forward[2];
            if (along <= 0.1) {
                continue;
            }
            double px = head.x + forward[0] * along;
            double py = head.y + forward[1] * along;
            double screenDistance = Math.hypot(entity.x - px, entity.y - py) * 200.0;
            if (screenDistance < bestDistance) {
                bestDistance = screenDistance;
                best = entity;
            }
        }
        return best;
    }
}

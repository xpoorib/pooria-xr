package com.pooria.xr;

import android.Manifest;
import android.content.Context;
import android.content.pm.PackageManager;
import android.graphics.SurfaceTexture;
import android.hardware.camera2.CameraAccessException;
import android.hardware.camera2.CameraCaptureSession;
import android.hardware.camera2.CameraCharacteristics;
import android.hardware.camera2.CameraDevice;
import android.hardware.camera2.CameraManager;
import android.hardware.camera2.CaptureRequest;
import android.media.Image;
import android.media.ImageReader;
import android.os.Handler;
import android.os.HandlerThread;
import android.view.TextureView;

import java.util.ArrayList;
import java.util.List;

/**
 * Camera2 preview with an optional YUV frame tap for marker scanning.
 * Frames are processed on-device only and are never written to disk or
 * uploaded. The Y-plane is downscaled to 160x120 before delivery.
 */
public final class CameraController {
    public interface Listener {
        void onFrame(byte[] gray160x120);

        void onCameraError(String message);
    }

    private static final int SCAN_WIDTH = 160;
    private static final int SCAN_HEIGHT = 120;

    private final Context context;
    private final Listener listener;
    private CameraDevice cameraDevice;
    private CameraCaptureSession captureSession;
    private CaptureRequest previewRequest;
    private ImageReader imageReader;
    private SurfaceTexture surfaceTexture;
    private HandlerThread cameraThread;
    private Handler cameraHandler;
    private String cameraId;
    private boolean wantFrames;

    public CameraController(Context context, Listener listener) {
        this.context = context;
        this.listener = listener;
    }

    public boolean hasCameraPermission() {
        return context.checkSelfPermission(Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED;
    }

    public synchronized void start(TextureView textureView, boolean wantFrames) {
        if (cameraDevice != null) {
            return;
        }
        this.wantFrames = wantFrames;
        this.surfaceTexture = textureView.getSurfaceTexture();
        if (surfaceTexture == null) {
            return;
        }
        CameraManager manager = (CameraManager) context.getSystemService(Context.CAMERA_SERVICE);
        try {
            for (String id : manager.getCameraIdList()) {
                CameraCharacteristics chars = manager.getCameraCharacteristics(id);
                Integer facing = chars.get(CameraCharacteristics.LENS_FACING);
                if (facing != null && facing == CameraCharacteristics.LENS_FACING_BACK) {
                    cameraId = id;
                    break;
                }
            }
            if (cameraId == null) {
                listener.onCameraError("No back camera found");
                return;
            }
        } catch (CameraAccessException e) {
            listener.onCameraError("Camera list failed: " + e.getMessage());
            return;
        }
        cameraThread = new HandlerThread("PooriaCamera");
        cameraThread.start();
        cameraHandler = new Handler(cameraThread.getLooper());
        try {
            manager.openCamera(cameraId, new CameraDevice.StateCallback() {
                @Override
                public void onOpened(CameraDevice camera) {
                    cameraDevice = camera;
                    createSession();
                }

                @Override
                public void onDisconnected(CameraDevice camera) {
                    closeCamera();
                }

                @Override
                public void onError(CameraDevice camera, int error) {
                    listener.onCameraError("Camera error: " + error);
                    closeCamera();
                }
            }, cameraHandler);
        } catch (CameraAccessException e) {
            listener.onCameraError("Open camera failed: " + e.getMessage());
        }
    }

    private void createSession() {
        surfaceTexture.setDefaultBufferSize(1280, 720);
        List<android.view.Surface> outputs = new ArrayList<>();
        android.view.Surface previewSurface = new android.view.Surface(surfaceTexture);
        outputs.add(previewSurface);
        if (wantFrames) {
            imageReader = ImageReader.newInstance(640, 480, android.graphics.ImageFormat.YUV_420_888, 2);
            imageReader.setOnImageAvailableListener(this::onImageAvailable, cameraHandler);
            outputs.add(imageReader.getSurface());
        }
        try {
            // TEMPLATE_PREVIEW (value 1); createCaptureRequest avoids the
            // Builder constructor, which the SDK stub keeps package-private.
            CaptureRequest.Builder builder = cameraDevice.createCaptureRequest(1);
            builder.addTarget(previewSurface);
            if (wantFrames && imageReader != null) {
                builder.addTarget(imageReader.getSurface());
            }
            previewRequest = builder.build();
            cameraDevice.createCaptureSession(outputs, new CameraCaptureSession.StateCallback() {
                @Override
                public void onConfigured(CameraCaptureSession session) {
                    captureSession = session;
                    try {
                        session.setRepeatingRequest(previewRequest, null, cameraHandler);
                    } catch (CameraAccessException e) {
                        listener.onCameraError("Repeating request failed: " + e.getMessage());
                    }
                }

                @Override
                public void onConfigureFailed(CameraCaptureSession session) {
                    listener.onCameraError("Capture session configuration failed");
                }
            }, cameraHandler);
        } catch (CameraAccessException e) {
            listener.onCameraError("Session creation failed: " + e.getMessage());
        }
    }

    private void onImageAvailable(ImageReader reader) {
        Image image = reader.acquireLatestImage();
        if (image == null) {
            return;
        }
        try {
            android.media.Image.Plane yPlane = image.getPlanes()[0];
            int rowStride = yPlane.getRowStride();
            byte[] gray = downscaleYPlane(yPlane.getBuffer(), rowStride, image.getWidth(), image.getHeight());
            listener.onFrame(gray);
        } catch (Exception e) {
            listener.onCameraError("Frame processing failed: " + e.getMessage());
        } finally {
            image.close();
        }
    }

    /** Nearest-neighbour downscale of the Y plane to SCAN_WIDTH x SCAN_HEIGHT. */
    static byte[] downscaleYPlane(java.nio.ByteBuffer buffer, int rowStride, int width, int height) {
        byte[] out = new byte[SCAN_WIDTH * SCAN_HEIGHT];
        buffer.rewind();
        byte[] src = new byte[buffer.remaining()];
        buffer.get(src);
        for (int y = 0; y < SCAN_HEIGHT; y++) {
            int srcY = Math.min(height - 1, y * height / SCAN_HEIGHT);
            for (int x = 0; x < SCAN_WIDTH; x++) {
                int srcX = Math.min(width - 1, x * width / SCAN_WIDTH);
                out[y * SCAN_WIDTH + x] = src[srcY * rowStride + srcX];
            }
        }
        return out;
    }

    public synchronized void stop() {
        if (cameraDevice == null && captureSession == null) {
            return;
        }
        closeCamera();
        if (cameraThread != null) {
            cameraThread.quitSafely();
            cameraThread = null;
        }
    }

    private void closeCamera() {
        if (captureSession != null) {
            captureSession.close();
            captureSession = null;
        }
        if (cameraDevice != null) {
            cameraDevice.close();
            cameraDevice = null;
        }
        if (imageReader != null) {
            imageReader.close();
            imageReader = null;
        }
    }
}

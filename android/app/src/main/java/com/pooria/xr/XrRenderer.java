package com.pooria.xr;

import android.graphics.SurfaceTexture;
import android.opengl.GLES20;
import android.opengl.GLSurfaceView;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;
import java.nio.IntBuffer;
import java.util.ArrayList;
import java.util.List;

import javax.microedition.khronos.opengles.GL10;

/**
 * OpenGL ES 2.0 renderer: live camera texture plus virtual primitives.
 * Mono modes draw one view from the orientation-only head pose; stereo
 * mode renders both eyes into split viewports. No positional tracking:
 * the head stays at the origin in every mode.
 */
public final class XrRenderer implements GLSurfaceView.Renderer {
    // GL_OES_EGL_image_external target (not exposed as a GLES20 constant on all SDKs).
    private static final int GL_TEXTURE_EXTERNAL_OES = 0x8D10;
    private static final String VERTEX_SHADER =
            "attribute vec3 aPos;\n" +
            "attribute vec3 aNormal;\n" +
            "uniform mat4 uMVP;\n" +
            "uniform mat4 uModel;\n" +
            "varying vec3 vNormal;\n" +
            "void main() {\n" +
            "  vNormal = mat3(uModel) * aNormal;\n" +
            "  gl_Position = uMVP * vec4(aPos, 1.0);\n" +
            "}\n";

    private static final String FRAGMENT_SHADER =
            "precision mediump float;\n" +
            "uniform vec3 uColor;\n" +
            "varying vec3 vNormal;\n" +
            "void main() {\n" +
            "  vec3 n = normalize(vNormal);\n" +
            "  vec3 light = normalize(vec3(0.4, 0.8, 0.6));\n" +
            "  float diff = max(dot(n, light), 0.0);\n" +
            "  gl_FragColor = vec4(uColor * (0.35 + 0.65 * diff), 1.0);\n" +
            "}\n";

    private static final String TEXTURE_VERTEX_SHADER =
            "attribute vec2 aUV;\n" +
            "varying vec2 vUV;\n" +
            "void main() {\n" +
            "  vUV = aUV;\n" +
            "  gl_Position = vec4(aUV * 2.0 - 1.0, 0.0, 1.0);\n" +
            "}\n";

    private static final String TEXTURE_FRAGMENT_SHADER =
            "precision mediump float;\n" +
            "uniform samplerExternalOES uTexture;\n" +
            "varying vec2 vUV;\n" +
            "void main() {\n" +
            "  gl_FragColor = texture2D(uTexture, vUV);\n" +
            "}\n";

    private int program;
    private int textureProgram;
    private int cameraTextureId = -1;
    private SurfaceTexture cameraSurfaceTexture;
    private Mesh cubeMesh;
    private Mesh sphereMesh;
    private Mesh planeMesh;
    private Mesh cylinderMesh;
    private FloatBuffer quadUV;

    private final List<Entity> entities = new ArrayList<>();
    private volatile XrPose headPose = XrPose.identity();
    private volatile XrPose markerPose; // null when no marker is locked
    private volatile boolean stereoMode;
    private volatile boolean cameraEnabled = true;
    private volatile boolean markerAnchored;
    private volatile float ipdM = 0.064f;
    private volatile float fovYDeg = 60.0f;
    private float viewW = 1.0f;
    private float viewH = 1.0f;

    public void setEntities(List<Entity> entities) {
        this.entities.clear();
        if (entities != null) {
            this.entities.addAll(entities);
        }
    }

    public void setHeadPose(XrPose pose) {
        if (pose != null) {
            this.headPose = pose;
        }
    }

    public void setMarkerPose(XrPose pose) {
        this.markerPose = pose;
    }

    public void setStereoMode(boolean stereo) {
        this.stereoMode = stereo;
    }

    public void setCameraEnabled(boolean enabled) {
        this.cameraEnabled = enabled;
    }

    public void setMarkerAnchored(boolean anchored) {
        this.markerAnchored = anchored;
    }

    public void setCameraSurfaceTexture(SurfaceTexture texture) {
        this.cameraSurfaceTexture = texture;
    }

    @Override
    public void onSurfaceCreated(GL10 gl, javax.microedition.khronos.egl.EGLConfig config) {
        GLES20.glClearColor(0.05f, 0.07f, 0.10f, 1.0f);
        program = createProgram(VERTEX_SHADER, FRAGMENT_SHADER);
        textureProgram = createProgram(TEXTURE_VERTEX_SHADER, TEXTURE_FRAGMENT_SHADER);
        cubeMesh = buildCube();
        sphereMesh = buildSphere(12, 16);
        planeMesh = buildPlane();
        cylinderMesh = buildCylinder(16);
        quadUV = floatBuffer(new float[]{0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f});
    }

    /** Creates the OES texture lazily on the GL thread, once the
     * TextureView's SurfaceTexture is known. Safe to call every frame. */
    private void ensureCameraTexture() {
        if (cameraTextureId != -1 || cameraSurfaceTexture == null) {
            return;
        }
        int[] tex = new int[1];
        GLES20.glGenTextures(1, tex, 0);
        cameraTextureId = tex[0];
        GLES20.glBindTexture(GL_TEXTURE_EXTERNAL_OES, cameraTextureId);
        GLES20.glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GLES20.GL_TEXTURE_MIN_FILTER, GLES20.GL_LINEAR);
        GLES20.glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GLES20.GL_TEXTURE_MAG_FILTER, GLES20.GL_LINEAR);
        GLES20.glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GLES20.GL_TEXTURE_WRAP_S, GLES20.GL_CLAMP_TO_EDGE);
        GLES20.glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GLES20.GL_TEXTURE_WRAP_T, GLES20.GL_CLAMP_TO_EDGE);
        cameraSurfaceTexture.setDefaultBufferSize(1280, 720);
    }

    @Override
    public void onSurfaceChanged(GL10 gl, int width, int height) {
        viewW = Math.max(1, width);
        viewH = Math.max(1, height);
        GLES20.glViewport(0, 0, width, height);
    }

    @Override
    public void onDrawFrame(GL10 gl) {
        if (stereoMode) {
            drawEye(true);
            drawEye(false);
        } else {
            GLES20.glViewport(0, 0, (int) viewW, (int) viewH);
            GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT | GLES20.GL_DEPTH_BUFFER_BIT);
            if (cameraEnabled && cameraSurfaceTexture != null) {
                ensureCameraTexture();
                if (cameraTextureId != -1) {
                    drawCameraTexture();
                }
            }
            drawEntities(headPose);
        }
    }

    private void drawEye(boolean leftEye) {
        float halfW = viewW / 2.0f;
        GLES20.glViewport(leftEye ? 0 : (int) halfW, 0, (int) halfW, (int) viewH);
        GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT | GLES20.GL_DEPTH_BUFFER_BIT);
        XrPose eye = shiftedEye(headPose, leftEye ? -ipdM / 2.0f : ipdM / 2.0f);
        drawEntities(eye);
    }

    private void drawCameraTexture() {
        cameraSurfaceTexture.updateTexImage();
        GLES20.glDisable(GLES20.GL_DEPTH_TEST);
        GLES20.glUseProgram(textureProgram);
        int uvLoc = GLES20.glGetAttribLocation(textureProgram, "aUV");
        GLES20.glEnableVertexAttribArray(uvLoc);
        GLES20.glVertexAttribPointer(uvLoc, 2, GLES20.GL_FLOAT, false, 0, quadUV);
        int texLoc = GLES20.glGetUniformLocation(textureProgram, "uTexture");
        GLES20.glUniform1i(texLoc, 0);
        GLES20.glActiveTexture(GLES20.GL_TEXTURE0);
        GLES20.glBindTexture(GL_TEXTURE_EXTERNAL_OES, cameraTextureId);
        GLES20.glDrawArrays(GLES20.GL_TRIANGLE_STRIP, 0, 4);
        GLES20.glDisableVertexAttribArray(uvLoc);
        GLES20.glEnable(GLES20.GL_DEPTH_TEST);
    }

    private void drawEntities(XrPose eyePose) {
        GLES20.glEnable(GLES20.GL_DEPTH_TEST);
        GLES20.glUseProgram(program);
        int posLoc = GLES20.glGetAttribLocation(program, "aPos");
        int normalLoc = GLES20.glGetAttribLocation(program, "aNormal");
        int mvpLoc = GLES20.glGetUniformLocation(program, "uMVP");
        int modelLoc = GLES20.glGetUniformLocation(program, "uModel");
        int colorLoc = GLES20.glGetUniformLocation(program, "uColor");
        float aspect = viewW / Math.max(1.0f, viewH);
        if (stereoMode) {
            aspect = (viewW / 2.0f) / Math.max(1.0f, viewH);
        }
        float[] proj = perspective(fovYDeg, aspect, 0.05f, 100.0f);
        float[] view = viewMatrix(eyePose);
        for (Entity entity : entities) {
            if (!entity.visible) {
                continue;
            }
            XrPose worldPose = entityPose(entity);
            if (markerAnchored && markerPose == null) {
                continue; // marker-anchored content waits for a lock
            }
            float[] model = modelMatrix(worldPose, entity.scale);
            float[] mvp = multiply(proj, multiply(view, model));
            GLES20.glUniformMatrix4fv(mvpLoc, 1, false, mvp, 0);
            GLES20.glUniformMatrix4fv(modelLoc, 1, false, model, 0);
            GLES20.glUniform3f(colorLoc, (float) entity.r, (float) entity.g, (float) entity.b);
            Mesh mesh = meshForShape(entity.shape);
            if (mesh == null) {
                continue;
            }
            GLES20.glEnableVertexAttribArray(posLoc);
            GLES20.glVertexAttribPointer(posLoc, 3, GLES20.GL_FLOAT, false, 0, mesh.positions);
            GLES20.glEnableVertexAttribArray(normalLoc);
            GLES20.glVertexAttribPointer(normalLoc, 3, GLES20.GL_FLOAT, false, 0, mesh.normals);
            GLES20.glDrawElements(GLES20.GL_TRIANGLES, mesh.indices.length, GLES20.GL_UNSIGNED_INT, mesh.indexBuffer);
            GLES20.glDisableVertexAttribArray(posLoc);
            GLES20.glDisableVertexAttribArray(normalLoc);
        }
    }

    private XrPose entityPose(Entity entity) {
        XrPose base = new XrPose(entity.x, entity.y, entity.z, 0, 0, 0, 1);
        if (markerAnchored && markerPose != null) {
            // Anchor at the marker pose; entity offsets are in marker space.
            return new XrPose(markerPose.x + base.x, markerPose.y + base.y, markerPose.z + base.z,
                    markerPose.qx, markerPose.qy, markerPose.qz, markerPose.qw);
        }
        return base;
    }

    private static Mesh meshFor(String shape) {
        return null; // replaced by instance method below
    }

    private Mesh meshForShape(String shape) {
        switch (shape) {
            case "sphere":
                return sphereMesh;
            case "plane":
                return planeMesh;
            case "cylinder":
                return cylinderMesh;
            default:
                return cubeMesh;
        }
    }

    private static XrPose shiftedEye(XrPose head, float offsetAlongRight) {
        double[] right = rotate(head, 1.0, 0.0, 0.0);
        return new XrPose(head.x + right[0] * offsetAlongRight,
                head.y + right[1] * offsetAlongRight,
                head.z + right[2] * offsetAlongRight,
                head.qx, head.qy, head.qz, head.qw);
    }

    private static double[] rotate(XrPose pose, double vx, double vy, double vz) {
        double ux = pose.qx, uy = pose.qy, uz = pose.qz;
        double cx = uy * vz - uz * vy;
        double cy = uz * vx - ux * vz;
        double cz = ux * vy - uy * vx;
        double wcx = pose.qw * cx, wcy = pose.qw * cy, wcz = pose.qw * cz;
        double c2x = uy * cz - uz * cy;
        double c2y = uz * cx - ux * cz;
        double c2z = ux * cy - uy * cx;
        return new double[]{vx + 2.0 * (wcx + c2x), vy + 2.0 * (wcy + c2y), vz + 2.0 * (wcz + c2z)};
    }

    private static float[] viewMatrix(XrPose pose) {
        // Rigid inverse: R^T * (p - t), stored column-major.
        double[] ex = rotate(pose, 1.0, 0.0, 0.0);
        double[] ey = rotate(pose, 0.0, 1.0, 0.0);
        double[] ez = rotate(pose, 0.0, 0.0, 1.0);
        float[] m = new float[16];
        m[0] = (float) ex[0]; m[1] = (float) ey[0]; m[2] = (float) ez[0];
        m[4] = (float) ex[1]; m[5] = (float) ey[1]; m[6] = (float) ez[1];
        m[8] = (float) ex[2]; m[9] = (float) ey[2]; m[10] = (float) ez[2];
        m[12] = -(float) (ex[0] * pose.x + ex[1] * pose.y + ex[2] * pose.z);
        m[13] = -(float) (ey[0] * pose.x + ey[1] * pose.y + ey[2] * pose.z);
        m[14] = -(float) (ez[0] * pose.x + ez[1] * pose.y + ez[2] * pose.z);
        m[15] = 1.0f;
        return m;
    }

    private static float[] modelMatrix(XrPose pose, double scale) {
        float[] m = pose.toMatrix();
        m[0] *= (float) scale; m[1] *= (float) scale; m[2] *= (float) scale;
        m[4] *= (float) scale; m[5] *= (float) scale; m[6] *= (float) scale;
        m[8] *= (float) scale; m[9] *= (float) scale; m[10] *= (float) scale;
        return m;
    }

    private static float[] perspective(float fovYDeg, float aspect, float nearPlane, float farPlane) {
        float f = 1.0f / (float) Math.tan(Math.toRadians(fovYDeg) / 2.0);
        float[] m = new float[16];
        m[0] = f / aspect;
        m[5] = f;
        m[10] = (farPlane + nearPlane) / (nearPlane - farPlane);
        m[11] = -1.0f;
        m[14] = (2.0f * farPlane * nearPlane) / (nearPlane - farPlane);
        return m;
    }

    private static float[] multiply(float[] a, float[] b) {
        float[] out = new float[16];
        for (int col = 0; col < 4; col++) {
            for (int row = 0; row < 4; row++) {
                float sum = 0.0f;
                for (int k = 0; k < 4; k++) {
                    sum += a[k * 4 + row] * b[col * 4 + k];
                }
                out[col * 4 + row] = sum;
            }
        }
        return out;
    }

    private static int createProgram(String vertexSource, String fragmentSource) {
        int vertex = compileShader(GLES20.GL_VERTEX_SHADER, vertexSource);
        int fragment = compileShader(GLES20.GL_FRAGMENT_SHADER, fragmentSource);
        int program = GLES20.glCreateProgram();
        GLES20.glAttachShader(program, vertex);
        GLES20.glAttachShader(program, fragment);
        GLES20.glLinkProgram(program);
        GLES20.glDeleteShader(vertex);
        GLES20.glDeleteShader(fragment);
        return program;
    }

    private static int compileShader(int type, String source) {
        int shader = GLES20.glCreateShader(type);
        GLES20.glShaderSource(shader, source);
        GLES20.glCompileShader(shader);
        return shader;
    }

    private static FloatBuffer floatBuffer(float[] data) {
        FloatBuffer buffer = ByteBuffer.allocateDirect(data.length * 4)
                .order(ByteOrder.LITTLE_ENDIAN).asFloatBuffer();
        buffer.put(data).flip();
        return buffer;
    }

    private static class Mesh {
        final FloatBuffer positions;
        final FloatBuffer normals;
        final int[] indices;
        final ByteBuffer indexBuffer;

        Mesh(float[] positions, float[] normals, int[] indices) {
            this.positions = floatBuffer(positions);
            this.normals = floatBuffer(normals);
            this.indices = indices;
            IntBuffer ib = ByteBuffer.allocateDirect(indices.length * 4)
                    .order(ByteOrder.LITTLE_ENDIAN).asIntBuffer();
            ib.put(indices).flip();
            this.indexBuffer = ib;
        }
    }

    private static Mesh buildCube() {
        float s = 0.5f;
        float[] positions = {
                -s, -s, s, s, -s, s, s, s, s, -s, s, s,   // front (+z)
                -s, -s, -s, -s, s, -s, s, s, -s, s, -s, -s, // back
                -s, s, -s, s, s, -s, s, s, s, -s, s, s,   // top
                -s, -s, -s, -s, -s, s, s, -s, s, s, -s, -s, // bottom
                s, -s, -s, s, s, -s, s, s, s, s, -s, s,   // right
                -s, -s, -s, -s, s, -s, -s, s, s, -s, -s, s // left
        };
        float[] normals = new float[72];
        for (int i = 0; i < 6; i++) {
            float nx = 0, ny = 0, nz = 0;
            if (i == 0) nz = 1; else if (i == 1) nz = -1;
            else if (i == 2) ny = 1; else if (i == 3) ny = -1;
            else if (i == 4) nx = 1; else nx = -1;
            for (int v = 0; v < 4; v++) {
                normals[(i * 4 + v) * 3] = nx;
                normals[(i * 4 + v) * 3 + 1] = ny;
                normals[(i * 4 + v) * 3 + 2] = nz;
            }
        }
        int[] indices = new int[36];
        for (int i = 0; i < 6; i++) {
            int base = i * 4;
            int[] tris = {0, 1, 2, 0, 2, 3};
            for (int k = 0; k < 6; k++) {
                indices[i * 6 + k] = base + tris[k];
            }
        }
        return new Mesh(positions, normals, indices);
    }

    private static Mesh buildSphere(int rings, int sectors) {
        List<Float> positions = new ArrayList<>();
        List<Float> normals = new ArrayList<>();
        for (int r = 0; r <= rings; r++) {
            double phi = Math.PI * r / rings;
            for (int sIdx = 0; sIdx <= sectors; sIdx++) {
                double theta = 2.0 * Math.PI * sIdx / sectors;
                double x = Math.sin(phi) * Math.cos(theta) * 0.5;
                double y = Math.cos(phi) * 0.5;
                double z = Math.sin(phi) * Math.sin(theta) * 0.5;
                positions.add((float) x); positions.add((float) y); positions.add((float) z);
                normals.add((float) (2 * x)); normals.add((float) (2 * y)); normals.add((float) (2 * z));
            }
        }
        List<Integer> indices = new ArrayList<>();
        for (int r = 0; r < rings; r++) {
            for (int sIdx = 0; sIdx < sectors; sIdx++) {
                int a = r * (sectors + 1) + sIdx;
                int b = a + sectors + 1;
                indices.add(a); indices.add(b); indices.add(a + 1);
                indices.add(b); indices.add(b + 1); indices.add(a + 1);
            }
        }
        float[] pos = new float[positions.size()];
        float[] nor = new float[normals.size()];
        int[] idx = new int[indices.size()];
        for (int i = 0; i < pos.length; i++) pos[i] = positions.get(i);
        for (int i = 0; i < nor.length; i++) nor[i] = normals.get(i);
        for (int i = 0; i < idx.length; i++) idx[i] = indices.get(i);
        return new Mesh(pos, nor, idx);
    }

    private static Mesh buildPlane() {
        float[] positions = {-0.5f, 0.0f, -0.5f, 0.5f, 0.0f, -0.5f, 0.5f, 0.0f, 0.5f, -0.5f, 0.0f, 0.5f};
        float[] normals = {0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0};
        return new Mesh(positions, normals, new int[]{0, 2, 1, 0, 3, 2});
    }

    private static Mesh buildCylinder(int segments) {
        List<Float> positions = new ArrayList<>();
        List<Float> normals = new ArrayList<>();
        for (int i = 0; i <= segments; i++) {
            double theta = 2.0 * Math.PI * i / segments;
            double x = Math.cos(theta) * 0.5;
            double z = Math.sin(theta) * 0.5;
            positions.add((float) x); positions.add(-0.5f); positions.add((float) z);
            normals.add((float) x * 2.0f); normals.add(0.0f); normals.add((float) z * 2.0f);
            positions.add((float) x); positions.add(0.5f); positions.add((float) z);
            normals.add((float) x * 2.0f); normals.add(0.0f); normals.add((float) z * 2.0f);
        }
        List<Integer> indices = new ArrayList<>();
        for (int i = 0; i < segments; i++) {
            int a = i * 2, b = i * 2 + 2;
            indices.add(a); indices.add(b); indices.add(a + 1);
            indices.add(b); indices.add(b + 1); indices.add(a + 1);
        }
        float[] pos = new float[positions.size()];
        float[] nor = new float[normals.size()];
        int[] idx = new int[indices.size()];
        for (int i = 0; i < pos.length; i++) pos[i] = positions.get(i);
        for (int i = 0; i < nor.length; i++) nor[i] = normals.get(i);
        for (int i = 0; i < idx.length; i++) idx[i] = indices.get(i);
        return new Mesh(pos, nor, idx);
    }
}

package com.pooria.xr;

import android.content.Context;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;

/** Loads a scene JSON file from assets (same format as the examples' scene files). */
public final class SceneLoader {
    private SceneLoader() {
    }

    public static List<Entity> load(Context context, String assetName) throws Exception {
        try (InputStream in = context.getAssets().open(assetName)) {
            byte[] bytes = in.readAllBytes();
            JSONObject root = new JSONObject(new String(bytes, StandardCharsets.UTF_8));
            JSONArray entities = root.optJSONArray("entities");
            List<Entity> out = new ArrayList<>();
            if (entities == null) {
                return out;
            }
            for (int i = 0; i < entities.length(); i++) {
                JSONObject e = entities.getJSONObject(i);
                Entity entity = new Entity();
                entity.id = e.optInt("id", i + 1);
                entity.name = e.optString("name", "");
                entity.shape = e.optString("shape", "cube");
                entity.x = e.optDouble("x", 0.0);
                entity.y = e.optDouble("y", 0.0);
                entity.z = e.optDouble("z", -2.0);
                entity.scale = e.optDouble("scale", 1.0);
                entity.r = e.optDouble("r", 1.0);
                entity.g = e.optDouble("g", 1.0);
                entity.b = e.optDouble("b", 1.0);
                entity.visible = e.optBoolean("visible", true);
                out.add(entity);
            }
            return out;
        }
    }
}

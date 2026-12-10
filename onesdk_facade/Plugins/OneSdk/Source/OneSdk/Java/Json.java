// Copyright One store Co., Ltd.
package com.onestorecorp.sdk.unreal;

import org.json.JSONException;
import org.json.JSONObject;

import java.util.Iterator;

/** JSON helpers shared by the adapters - kept in the neutral implementation so every Flavor includes them */
final class Json {
    private Json() { }

    static void put(JSONObject o, String key, Object value) {
        try {
            o.put(key, value);
        } catch (JSONException ignored) {
            // Only when the key is null
        }
    }

    static String nz(String s) {
        return s != null ? s : "";
    }

    static long parseLong(String s) {
        if (s == null) return 0;
        try {
            return Long.parseLong(s.trim());
        } catch (NumberFormatException e) {
            return 0;
        }
    }

    /** Whether any value is not an empty string or false - used to detect purchase options for another store */
    static boolean hasValues(JSONObject o) {
        if (o == null) return false;
        Iterator<String> keys = o.keys();
        while (keys.hasNext()) {
            Object v = o.opt(keys.next());
            if (v instanceof String && !((String) v).isEmpty()) return true;
            if (Boolean.TRUE.equals(v)) return true;
        }
        return false;
    }
}

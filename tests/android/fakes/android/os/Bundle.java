package android.os;

import java.util.HashMap;
import java.util.Map;

public class Bundle {
    public final Map<String, Object> held = new HashMap<>();

    public boolean containsKey(String key) {
        return held.containsKey(key);
    }

    public void putInt(String key, int value) {
        held.put(key, value);
    }

    public void putBoolean(String key, boolean value) {
        held.put(key, value);
    }

    public void putString(String key, String value) {
        held.put(key, value);
    }

    public long getLong(String key) {
        return held.get(key) instanceof Long ? (Long) held.get(key) : 0;
    }

    public String getString(String key) {
        return held.get(key) instanceof String ? (String) held.get(key) : null;
    }

    @SuppressWarnings("unchecked")
    public <T> T getParcelable(String key) {
        return (T) held.get(key);
    }
}

package android.net;

public class Uri {
    private final String path;

    public Uri(String path) {
        this.path = path;
    }

    public String getEncodedPath() {
        return path;
    }
}

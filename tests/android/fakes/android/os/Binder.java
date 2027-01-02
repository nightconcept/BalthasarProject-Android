package android.os;

public class Binder {
    public static int caller;

    public static int getCallingUid() {
        return caller;
    }
}

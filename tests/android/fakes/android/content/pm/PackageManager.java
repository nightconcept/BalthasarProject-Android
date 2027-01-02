package android.content.pm;

import java.util.Arrays;
import java.util.HashMap;
import java.util.Map;

public class PackageManager {
    public static final int CERT_INPUT_SHA256 = 1;

    public final Map<Integer, String[]> packages = new HashMap<>();
    public final Map<String, byte[]> certificates = new HashMap<>();

    public String[] getPackagesForUid(int uid) {
        return packages.get(uid);
    }

    public boolean hasSigningCertificate(String name, byte[] certificate, int kind) {
        return kind == CERT_INPUT_SHA256 && Arrays.equals(certificates.get(name), certificate);
    }
}

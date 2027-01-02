package android.system;

import java.io.File;
import java.io.FileDescriptor;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.List;

/** rename as on Linux, over what is there. A folder is not forced: Windows, which may run the tests, opens none. */
public class Os {
    /** What was done to the disk, in order: a test reads it. */
    public static final List<String> done = new ArrayList<>();

    public static void rename(String from, String to) throws ErrnoException {
        try {
            Files.move(new File(from).toPath(), new File(to).toPath(), StandardCopyOption.ATOMIC_MOVE);
        } catch (IOException e) {
            throw new ErrnoException(e.toString());
        }
        done.add("rename");
    }

    public static FileDescriptor open(String path, int flags, int mode) throws ErrnoException {
        return new FileDescriptor();
    }

    /** open's descriptor is an empty one, so a valid descriptor is a file's. */
    public static void fsync(FileDescriptor file) throws ErrnoException {
        done.add(file.valid() ? "force file" : "force folder");
    }

    public static void close(FileDescriptor file) {
    }
}

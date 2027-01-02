package android.os;

import java.io.Closeable;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileNotFoundException;
import java.io.FilterInputStream;
import java.io.IOException;

public class ParcelFileDescriptor implements Closeable {
    public static final int MODE_READ_ONLY = 0x10000000;

    public final File file;
    public boolean failsToClose;

    public ParcelFileDescriptor(File file) {
        this.file = file;
    }

    public static ParcelFileDescriptor open(File file, int mode) throws FileNotFoundException {
        if (mode != MODE_READ_ONLY)
            throw new IllegalArgumentException();
        return new ParcelFileDescriptor(file);
    }

    @Override
    public void close() throws IOException {
        if (failsToClose)
            throw new IOException("the other end is gone");
    }

    /** As Android's, its constructor throws nothing that has to be caught. */
    public static class AutoCloseInputStream extends FilterInputStream {
        public AutoCloseInputStream(ParcelFileDescriptor descriptor) {
            super(opened(descriptor.file));
        }

        private static FileInputStream opened(File file) {
            try {
                return new FileInputStream(file);
            } catch (FileNotFoundException e) {
                throw new IllegalStateException(e);
            }
        }
    }
}

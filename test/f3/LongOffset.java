import java.io.File;
import java.io.RandomAccessFile;

public final class LongOffset {
    public static void main(String[] args) throws Exception {
        File path = new File(args[0]);
        if (!path.createNewFile()) throw new AssertionError("expected fresh file");
        RandomAccessFile file = new RandomAccessFile(path, "rw");
        try {
            file.write(47);
            long[] positions = { 0x80000025L, 0x100000025L, 0x200000025L };
            for (long position : positions) {
                System.err.println("BEGIN seek to " + position);
                System.err.flush();
                file.seek(position);
                if (file.getFilePointer() != position || file.read() != -1 || file.length() != 1)
                    throw new AssertionError("large seek, EOF or unchanged file size: " + position);
                System.out.println("PASS offset " + position);
            }
            file.seek(0);
            if (file.read() != 47) throw new AssertionError("low offset readback");
        } finally {
            file.close();
            if (!path.delete()) throw new AssertionError("cleanup");
        }
    }
}

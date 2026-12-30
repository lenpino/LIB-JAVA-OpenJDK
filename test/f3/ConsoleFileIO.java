import java.io.File;
import java.io.FileInputStream;
import java.io.FileNotFoundException;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.util.Arrays;

public final class ConsoleFileIO {
    private static void require(boolean ok, String operation) {
        if (!ok) {
            throw new AssertionError(operation);
        }
    }

    public static void main(String[] args) throws Exception {
        File directory = new File(args[0]);
        require(directory.mkdir(), "create directory");
        File original = new File(directory, "Mixed Case.bin");
        File renamed = new File(directory, "renamed.bin");
        try {
            require(directory.isDirectory() && directory.list().length == 0, "empty directory");
            require(original.createNewFile() && !original.createNewFile(), "exclusive create");
            require(original.isFile() && original.canRead() && original.canWrite(), "file attributes");
            require(Arrays.asList(directory.list()).contains(original.getName()), "directory listing");
            FileOutputStream output = new FileOutputStream(original);
            try {
                output.write(new byte[] {0, 10, 13, (byte)255});
                output.getFD().sync();
            } finally {
                output.close();
            }
            output.close();
            require(!output.getFD().valid(), "descriptor invalid after close");
            try {
                output.write(0);
                throw new AssertionError("write after close");
            } catch (IOException expected) {
            }

            output = new FileOutputStream(original, true);
            try {
                output.write(7);
            } finally {
                output.close();
            }
            FileInputStream input = new FileInputStream(original);
            try {
                require(input.available() == 5, "available bytes");
                require(input.skip(1) == 1 && input.read() == 10 && input.read() == 13 &&
                        input.read() == 255 && input.read() == 7 && input.read() == -1, "binary stream and EOF");
            } finally {
                input.close();
            }

            RandomAccessFile random = new RandomAccessFile(original, "rw");
            try {
                random.seek(2);
                random.write(8);
                require(random.getFilePointer() == 3 && random.length() == 5, "seek and length");
                random.seek(5);
                random.setLength(3);
                require(random.getFilePointer() == 3 && random.length() == 3,
                        "truncate and clamp position");
                random.seek(2);
                require(random.read() == 8 && random.read() == -1, "truncate and readback");
                random.seek(1);
                random.setLength(5);
                require(random.getFilePointer() == 1 && random.length() == 5,
                        "extend and preserve position");
                random.seek(3);
                require(random.read() == 0 && random.read() == 0, "zero fill on extension");
                random.setLength(3);
            } finally {
                random.close();
            }

            long timestamp = 1262304000000L;
            require(original.setLastModified(timestamp) &&
                    Math.abs(original.lastModified() - timestamp) <= 2000, "modification time");
            require(original.setReadOnly() && !original.canWrite(), "read-only attribute");
            require(original.setWritable(true) && original.canWrite(), "clear read-only attribute");
            require(original.renameTo(renamed) && !original.exists() && renamed.length() == 3, "rename");
            require(renamed.getCanonicalFile().getParentFile().equals(directory.getCanonicalFile()),
                    "canonical path");
            require(directory.getTotalSpace() > 0 && directory.getFreeSpace() > 0 &&
                    File.listRoots().length > 0, "drive capacity and roots");
            try {
                new FileInputStream(original);
                throw new AssertionError("open missing file");
            } catch (FileNotFoundException expected) {
            }
        } finally {
            if (original.exists()) {
                original.setWritable(true);
                original.delete();
            }
            if (renamed.exists()) {
                require(renamed.delete(), "delete file");
            }
            require(directory.delete(), "delete empty directory");
        }
        System.out.println("PASS java.io console files");
    }
}

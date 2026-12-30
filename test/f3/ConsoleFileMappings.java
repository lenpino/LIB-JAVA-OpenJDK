import java.io.File;
import java.io.RandomAccessFile;
import java.nio.MappedByteBuffer;
import java.nio.ReadOnlyBufferException;
import java.nio.channels.FileChannel;

public final class ConsoleFileMappings {
    private static void require(boolean ok, String operation) {
        if (!ok) throw new AssertionError(operation);
    }

    private static int read(File path, long position) throws Exception {
        RandomAccessFile file = new RandomAccessFile(path, "r");
        try {
            file.seek(position);
            return file.readUnsignedByte();
        } finally {
            file.close();
        }
    }

    public static void main(String[] args) throws Exception {
        File path = new File(args[0]);
        require(path.createNewFile(), "fresh mapping fixture");
        try {
            RandomAccessFile file = new RandomAccessFile(path, "rw");
            final MappedByteBuffer shared;
            try {
                FileChannel channel = file.getChannel();
                file.setLength(4096);
                file.seek(3);
                file.write(17);
                channel.position(101);
                MappedByteBuffer readOnly = channel.map(FileChannel.MapMode.READ_ONLY, 3, 31);
                require(readOnly.get(0) == 17, "unaligned read-only mapping");
                try {
                    readOnly.put(0, (byte)33);
                    throw new AssertionError("read-only mapping accepted a write");
                } catch (ReadOnlyBufferException expected) {
                }

                shared = channel.map(FileChannel.MapMode.READ_WRITE, 3, 31);
                require(shared.get(0) == 17, "shared initial data");
                shared.put(0, (byte)42);
                shared.force();
                require(read(path, 3) == 42, "shared force persisted through a separate open");

                MappedByteBuffer privateView = channel.map(FileChannel.MapMode.PRIVATE, 3, 31);
                require(privateView.get(0) == 42, "private initial data");
                privateView.put(0, (byte)91);
                privateView.force();
                require(privateView.get(0) == 91 && read(path, 3) == 42,
                        "private force preserved the original backing file");
                require(channel.position() == 101 && channel.size() == 4096,
                        "mapping preserves channel position and file size");
            } finally {
                file.close();
            }

            final Throwable[] workerError = new Throwable[1];
            Thread worker = new Thread(new Runnable() {
                public void run() {
                    try {
                        require(shared.get(0) == 42, "view after channel closure");
                        shared.put(0, (byte)73);
                        shared.force();
                    } catch (Throwable failure) {
                        workerError[0] = failure;
                    }
                }
            });
            worker.start();
            worker.join();
            if (workerError[0] != null) throw new AssertionError(workerError[0]);
            require(read(path, 3) == 73, "worker wrote after closing the channel");
        } finally {
            path.deleteOnExit();
        }
        System.out.println("PASS file mapping modes");
    }
}

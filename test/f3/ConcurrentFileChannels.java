import java.io.File;
import java.io.FileDescriptor;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.ByteBuffer;
import java.nio.channels.FileChannel;
import java.util.concurrent.CountDownLatch;

public final class ConcurrentFileChannels {
    private static final int SIZE = 4096;
    private static final long WRITE_OFFSET = 2L * SIZE;

    private static void require(boolean ok, String operation) {
        if (!ok) throw new AssertionError(operation);
    }

    private static int pattern(int index) {
        return (index * 31 + 7) & 255;
    }

    public static void main(String[] args) throws Exception {
        File path = new File(args[0]);
        require(path.createNewFile(), "fresh fixture");
        try {
            final RandomAccessFile file = new RandomAccessFile(path, "rw");
            try {
                byte[] initial = new byte[SIZE];
                for (int i = 0; i < initial.length; ++i) initial[i] = (byte)pattern(i);
                file.write(initial);
                file.setLength(WRITE_OFFSET + 1);
                file.seek(0);

                final FileChannel channel = file.getChannel();
                final CountDownLatch start = new CountDownLatch(1);
                final Throwable[] errors = new Throwable[2];
                Thread ordinary = new Thread(new Runnable() {
                    public void run() {
                        try {
                            start.await();
                            for (int i = 0; i < SIZE; ++i)
                                require(file.read() == pattern(i), "ordinary cursor at " + i);
                            for (int i = 0; i < SIZE; ++i)
                                file.write(pattern(i));
                        } catch (Throwable t) {
                            errors[0] = t;
                        }
                    }
                });
                Thread positioned = new Thread(new Runnable() {
                    public void run() {
                        ByteBuffer byteBuffer = ByteBuffer.allocateDirect(1);
                        try {
                            start.await();
                            for (int i = 0; i < SIZE; ++i) {
                                byteBuffer.clear();
                                require(channel.read(byteBuffer, i) == 1 &&
                                        (byteBuffer.get(0) & 255) == pattern(i), "positioned read at " + i);
                                byteBuffer.clear();
                                byteBuffer.put((byte)93).flip();
                                require(channel.write(byteBuffer, WRITE_OFFSET) == 1, "positioned write");
                            }
                        } catch (Throwable t) {
                            errors[1] = t;
                        }
                    }
                });
                ordinary.start();
                positioned.start();
                start.countDown();
                ordinary.join();
                positioned.join();
                for (Throwable t : errors) if (t != null) throw new AssertionError(t);
                require(file.getFilePointer() == WRITE_OFFSET && channel.position() == WRITE_OFFSET,
                        "positioned operations preserve the ordinary cursor");
                ByteBuffer ordinaryData = ByteBuffer.allocateDirect(SIZE);
                require(channel.read(ordinaryData, SIZE) == SIZE, "ordinary write readback length");
                for (int i = 0; i < SIZE; ++i)
                    require((ordinaryData.get(i) & 255) == pattern(i), "ordinary write at " + i);
                ByteBuffer check = ByteBuffer.allocateDirect(1);
                require(channel.read(check, WRITE_OFFSET) == 1 && check.get(0) == 93,
                        "positioned write readback");
                check.clear();
                require(channel.read(check, 0x100000000L) == -1 && channel.position() == WRITE_OFFSET,
                        "64-bit positioned EOF preserves the cursor");

                final FileDescriptor descriptor = file.getFD();
                final CountDownLatch closing = new CountDownLatch(1);
                final Throwable[] closeError = new Throwable[1];
                Thread closer = new Thread(new Runnable() {
                    public void run() {
                        closing.countDown();
                        try {
                            channel.close();
                        } catch (Throwable t) {
                            closeError[0] = t;
                        }
                    }
                });
                // Hold the same monitor as a regular native operation while
                // close marks the channel closed and waits to retire the fd.
                synchronized (descriptor) {
                    closer.start();
                    closing.await();
                    long deadline = System.currentTimeMillis() + 3000;
                    while (channel.isOpen() && System.currentTimeMillis() < deadline)
                        Thread.sleep(1);
                    require(!channel.isOpen() && descriptor.valid() && closer.isAlive(),
                            "close retires the descriptor after its protected operation");
                }
                closer.join(3000);
                require(!closer.isAlive() && !descriptor.valid(), "descriptor retired");
                if (closeError[0] != null) throw new AssertionError(closeError[0]);
                try {
                    file.read();
                    throw new AssertionError("ordinary read after close");
                } catch (IOException expected) {
                }
                channel.close();
            } finally {
                file.close();
            }
        } finally {
            require(path.delete(), "remove fixture");
        }
        System.out.println("PASS mixed LIBCx file operations and coordinated close");
    }
}

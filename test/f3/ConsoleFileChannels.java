import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.ByteBuffer;
import java.nio.channels.ClosedByInterruptException;
import java.nio.channels.FileChannel;

public final class ConsoleFileChannels {
    private static void require(boolean ok, String operation) {
        if (!ok) throw new AssertionError(operation);
    }

    public static void main(String[] args) throws Exception {
        if ("stdin".equals(args[0])) {
            require(System.in.read() == 'F' && System.in.read() == '3' &&
                    System.in.read() == -1, "inherited stdin and EOF");
            System.out.println("PASS inherited stdin");
            return;
        }
        File path = new File(args[0]);
        require(path.createNewFile(), "fresh channel fixture");
        try {
            RandomAccessFile file = new RandomAccessFile(path, "rw");
            try {
                FileChannel channel = file.getChannel();
                file.write(new byte[] { 10, 20, 30, 40 });
                require(channel.position() == 4 && channel.size() == 4, "shared position and size");
                ByteBuffer direct = ByteBuffer.allocateDirect(8);
                require(channel.read(direct, 2) == 2 && direct.get(0) == 30 &&
                        direct.get(1) == 40, "partial positioned read");
                require(file.getFilePointer() == 4, "positioned read preserves position");
                direct.clear();
                require(channel.read(direct, 4) == -1, "channel EOF");
                direct.put((byte)99).flip();
                require(channel.write(direct, 1) == 1 && file.getFilePointer() == 4,
                        "positioned write preserves position");
                file.seek(1);
                require(file.read() == 99, "channel write read back through java.io");
                final long high = 0x100000025L;
                channel.position(high);
                direct.clear();
                require(file.getFilePointer() == high && channel.read(direct) == -1 &&
                        channel.size() == 4, "64-bit channel position and EOF");
                channel.truncate(3);
                require(channel.position() == 3 && file.length() == 3, "channel truncate and clamp");
                channel.force(true);
                channel.close();
                channel.close();
                require(!file.getFD().valid(), "channel retires the shared descriptor");
                try {
                    file.read();
                    throw new AssertionError("read after channel close");
                } catch (IOException expected) {
                }
            } finally {
                file.close();
            }

            FileOutputStream stream = new FileOutputStream(path, true);
            try {
                require(stream.getChannel().write(ByteBuffer.wrap(new byte[] { 61 })) == 1,
                        "channel append");
            } finally {
                stream.close();
            }
            FileInputStream streamIn = new FileInputStream(path);
            try {
                FileChannel channel = streamIn.getChannel();
                ByteBuffer last = ByteBuffer.allocate(1);
                require(channel.position(3).read(last) == 1 && last.get(0) == 61 &&
                        channel.read(ByteBuffer.allocate(1)) == -1, "append data and EOF");
                Thread.currentThread().interrupt();
                try {
                    channel.read(ByteBuffer.allocate(1));
                    throw new AssertionError("read on a pre-interrupted thread");
                } catch (ClosedByInterruptException expected) {
                    require(!channel.isOpen() && !streamIn.getFD().valid(), "interrupt closes descriptor");
                } finally {
                    Thread.interrupted();
                }
            } finally {
                streamIn.close();
            }
        } finally {
            require(path.delete(), "remove channel fixture");
        }
        System.out.println("PASS java.io and regular file channels");
    }
}

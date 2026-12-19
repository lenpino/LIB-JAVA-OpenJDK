import java.io.File;
import java.io.FileInputStream;
import java.io.RandomAccessFile;
import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.ByteBuffer;
import java.nio.channels.FileChannel;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;
import java.util.zip.ZipOutputStream;
import java.io.FileOutputStream;

public final class Baseline {
    private static volatile int depth;
    private static int count;
    private static final int MARKER = 42;

    private static void check(boolean condition) {
        if (!condition) throw new AssertionError("Resultado inesperado");
    }

    private static void allocate(boolean stress) {
        int iterations = stress ? 20000 : 100;
        byte[][] retained = new byte[64][];
        for (int i = 0; i < iterations; i++) {
            byte[] block = new byte[8192];
            block[0] = (byte)i;
            retained[i % retained.length] = block;
        }
        check(retained[(iterations - 1) % retained.length][0] == (byte)(iterations - 1));
    }

    private static void threads(int workers, final int iterations) throws InterruptedException {
        Thread[] threads = new Thread[workers];
        for (int i = 0; i < workers; i++) {
            threads[i] = new Thread(new Runnable() {
                public void run() {
                    for (int j = 0; j < iterations; j++) {
                        synchronized (Baseline.class) {
                            count++;
                        }
                    }
                }
            });
            threads[i].setDaemon(true);
            threads[i].start();
        }
        for (Thread thread : threads) {
            thread.join(30000);
            check(!thread.isAlive());
        }
        check(count == workers * iterations);
    }

    private static void recurse() {
        depth++;
        recurse();
    }

    private static void fileTest(String scenario, File directory) throws Exception {
        File file = File.createTempFile("f0-", ".tmp", directory);
        try {
            if ("paths".equals(scenario)) {
                File folder = new File(directory, "F0 paths with spaces");
                check(folder.mkdir());
                File named = new File(folder, "Mixed Case.txt");
                try {
                    check(named.createNewFile());
                    check(named.getCanonicalFile().isFile());
                    check(folder.list() != null && folder.list().length == 1);
                } finally {
                    if (named.exists()) check(named.delete());
                    check(folder.delete());
                }
            } else if ("nio".equals(scenario)) {
                ByteBuffer direct = ByteBuffer.allocateDirect(4);
                direct.putInt(0, MARKER);
                RandomAccessFile stream = new RandomAccessFile(file, "rw");
                try {
                    stream.setLength(4);
                    stream.getChannel().map(FileChannel.MapMode.READ_WRITE, 0, 4)
                            .putInt(0, direct.getInt(0));
                    check(stream.readInt() == MARKER);
                } finally {
                    stream.close();
                }
            } else if ("zip".equals(scenario)) {
                ZipOutputStream out = new ZipOutputStream(new FileOutputStream(file));
                try {
                    out.putNextEntry(new ZipEntry("f0.txt"));
                    out.write(MARKER);
                    out.closeEntry();
                } finally {
                    out.close();
                }
                ZipFile zip = new ZipFile(file);
                try {
                    check(zip.getInputStream(zip.getEntry("f0.txt")).read() == MARKER);
                } finally {
                    zip.close();
                }
            } else {
                FileOutputStream out = new FileOutputStream(file);
                try {
                    out.write(MARKER);
                } finally {
                    out.close();
                }
                FileInputStream in = new FileInputStream(file);
                try {
                    check(in.read() == MARKER && in.read() == -1);
                } finally {
                    in.close();
                }
            }
        } finally {
            // An active OS/2 file mapping may defer deletion until the JVM terminates.
            if ("nio".equals(scenario)) file.deleteOnExit();
            else check(file.delete());
        }
    }

    private static void loopback(boolean udp) throws Exception {
        InetAddress host = InetAddress.getByName("127.0.0.1");
        byte[] data = {(byte)MARKER};
        if (udp) {
            DatagramSocket receiver = new DatagramSocket(0, host);
            DatagramSocket sender = new DatagramSocket();
            try {
                receiver.setSoTimeout(5000);
                sender.send(new DatagramPacket(data, 1, host, receiver.getLocalPort()));
                DatagramPacket received = new DatagramPacket(new byte[1], 1);
                receiver.receive(received);
                check(received.getLength() == 1 && received.getData()[0] == MARKER);
            } finally {
                sender.close();
                receiver.close();
            }
        } else {
            ServerSocket listener = new ServerSocket(0, 1, host);
            try {
                listener.setSoTimeout(5000);
                Socket client = new Socket();
                try {
                    client.connect(listener.getLocalSocketAddress(), 5000);
                    Socket server = listener.accept();
                    try {
                        server.setSoTimeout(5000);
                        client.getOutputStream().write(MARKER);
                        check(server.getInputStream().read() == MARKER);
                    } finally {
                        server.close();
                    }
                } finally {
                    client.close();
                }
            } finally {
                listener.close();
            }
        }
    }

    public static void main(String[] args) throws Exception {
        String test = args[0];
        long start = System.nanoTime();
        if ("allocate".equals(test) || "gc".equals(test)) {
            allocate("gc".equals(test));
        } else if ("threads".equals(test)) {
            threads(1, 1);
        } else if ("sync".equals(test)) {
            threads(4, 10000);
        } else if ("smp".equals(test)) {
            check(Runtime.getRuntime().availableProcessors() > 1);
            threads(8, 50000);
        } else if ("exception".equals(test)) {
            try {
                Integer.parseInt("not a number");
                throw new AssertionError("Se esperaba NumberFormatException");
            } catch (NumberFormatException expected) {
                check(expected.getStackTrace().length > 0);
            }
        } else if ("stack".equals(test)) {
            try {
                recurse();
                throw new AssertionError("Se esperaba StackOverflowError");
            } catch (StackOverflowError expected) {
                check(depth > 0);
            }
        } else if ("tcp".equals(test) || "udp".equals(test)) {
            loopback("udp".equals(test));
        } else if ("process".equals(test)) {
            Process child = new ProcessBuilder(new String[] {
                args[1], "-cp", args[2], "Hello"
            }).redirectErrorStream(true).start();
            try {
                java.io.BufferedReader output = new java.io.BufferedReader(
                        new java.io.InputStreamReader(child.getInputStream()));
                check("F0 Hello".equals(output.readLine()));
                check(child.waitFor() == 0);
            } finally {
                child.destroy();
            }
        } else if ("file".equals(test) || "paths".equals(test) || "nio".equals(test) ||
                   "zip".equals(test)) {
            fileTest(test, new File(args[1]));
        } else {
            throw new IllegalArgumentException(test);
        }
        System.out.println("PASS " + test + " elapsed_ns=" + (System.nanoTime() - start));
    }
}

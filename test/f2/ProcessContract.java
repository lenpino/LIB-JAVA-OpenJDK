import java.io.BufferedReader;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.io.PrintStream;
import java.util.Arrays;

public class ProcessContract {
    private static final int SIZE = 256 * 1024;

    private abstract static class Worker extends Thread {
        Throwable failure;

        abstract void work() throws Exception;

        public void run() {
            try {
                work();
            } catch (Throwable error) {
                failure = error;
            }
        }

        void check() throws Exception {
            join(10000);
            require(!isAlive(), "stream or waiter hung");
            if (failure != null) throw new AssertionError(failure);
        }
    }

    private static void require(boolean condition, String message) {
        if (!condition) throw new AssertionError(message);
    }

    private static Worker reader(final InputStream stream, final int size,
                                 final int firstByte, final int secondByte, final boolean eof) {
        return new Worker() {
            void work() throws Exception {
                byte[] data = new byte[1024];
                int total = 0;
                int first = 0;
                while (total < size) {
                    int count = stream.read(data, 0, Math.min(data.length, size - total));
                    require(count > 0, "early stream EOF");
                    for (int i = 0; i < count; i++) {
                        int value = data[i] & 255;
                        require(value == firstByte || value == secondByte, "wrong stream data");
                        if (value == firstByte) first++;
                    }
                    total += count;
                }
                if (firstByte != secondByte) require(first == size / 2, "incorrect merged byte counts");
                if (eof) require(stream.read() == -1, "missing stream EOF");
                stream.close();
            }
        };
    }

    private static void transfers(String executable, boolean merge, boolean shortRead) throws Exception {
        final Process process = new ProcessBuilder(executable, shortRead ? "short" : "streams")
                .redirectErrorStream(merge).start();
        try {
            Worker stdin = new Worker() {
                void work() throws IOException {
                    OutputStream stream = process.getOutputStream();
                    byte[] data = new byte[1024];
                    Arrays.fill(data, (byte)'I');
                    for (int offset = 0; offset < SIZE; offset += data.length) stream.write(data);
                    stream.close();
                }
            };
            Worker stdout = reader(process.getInputStream(), shortRead ? 16384 : (merge ? SIZE * 2 : SIZE),
                                   'O', merge ? 'E' : 'O', !shortRead);
            Worker stderr = reader(process.getErrorStream(), merge ? 0 : SIZE, 'E', 'E', true);
            stdout.start();
            stderr.start();
            stdin.start();
            stdin.check();
            stdout.check();
            stderr.check();
            require(process.waitFor() == 37 && process.exitValue() == 37, "payload exit status");
            process.destroy();
            require(process.exitValue() == 37, "destroy after exit changed result");
            System.out.println("PASS java streams merged=" + merge + " short=" + shortRead);
        } finally {
            process.destroy();
        }
    }

    private static void lifecycle(String executable) throws Exception {
        final Process child = new ProcessBuilder(executable, "hold").start();
        try {
            String ids = new BufferedReader(new InputStreamReader(child.getInputStream())).readLine();
            require(ids != null && ids.matches("[0-9]+ [0-9]+"), "native process identity record");
            try {
                child.exitValue();
                throw new AssertionError("exitValue succeeded while live");
            } catch (IllegalThreadStateException expected) {
                // The payload remains blocked on stdin.
            }
            Worker interrupted = new Worker() {
                void work() throws Exception {
                    try {
                        child.waitFor();
                        throw new AssertionError("wait returned after interruption");
                    } catch (InterruptedException expected) {
                        require(!Thread.currentThread().isInterrupted(), "interrupt was not consumed");
                    }
                }
            };
            interrupted.start();
            Thread.sleep(50);
            interrupted.interrupt();
            interrupted.check();

            final int[] codes = {-1, -1};
            Worker[] waiters = new Worker[codes.length];
            for (int i = 0; i < codes.length; i++) {
                final int index = i;
                waiters[i] = new Worker() {
                    void work() throws Exception {
                        codes[index] = child.waitFor();
                    }
                };
                waiters[i].start();
            }
            child.destroy();
            for (Worker waiter : waiters) waiter.check();
            require(codes[0] == codes[1] && codes[0] == child.exitValue(), "distinct terminal results");
            require(codes[0] == 1 || codes[0] == 127, "unexpected GA5 destroy exit code " + codes[0]);
            System.out.println("PASS java lifecycle ids=" + ids + " destroy-exit=" + codes[0]);
        } finally {
            child.destroy();
        }
    }

    private static Worker payloadWriter(final PrintStream stream, final byte value) {
        return new Worker() {
            void work() {
                byte[] bytes = new byte[1024];
                Arrays.fill(bytes, value);
                for (int offset = 0; offset < SIZE; offset += bytes.length) {
                    stream.write(bytes, 0, bytes.length);
                }
                stream.flush();
                require(!stream.checkError(), "Java payload stream error");
            }
        };
    }

    private static void javaPayload() throws Exception {
        Worker out = payloadWriter(System.out, (byte)'O');
        Worker err = payloadWriter(System.err, (byte)'E');
        out.start();
        err.start();
        byte[] data = new byte[1024];
        int received = 0;
        while (received < SIZE) {
            int count = System.in.read(data, 0, Math.min(data.length, SIZE - received));
            require(count > 0, "Java payload stdin ended early");
            for (int i = 0; i < count; i++) require(data[i] == 'I', "Java payload stdin byte");
            received += count;
        }
        out.check();
        err.check();
        System.exit(37);
    }

    public static void main(String[] args) throws Exception {
        if ("child".equals(args[0])) {
            javaPayload();
            return;
        }
        String executable = new File(args[0]).getAbsolutePath();
        transfers(executable, false, false);
        transfers(executable, false, true);
        transfers(executable, true, false);
        lifecycle(executable);
        try {
            new ProcessBuilder(executable + ".missing").start();
            throw new AssertionError("missing executable was published");
        } catch (IOException expected) {
            System.out.println("PASS java failed launch");
        }
    }
}

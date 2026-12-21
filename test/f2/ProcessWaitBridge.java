import java.io.BufferedReader;
import java.io.File;
import java.io.IOException;
import java.io.InputStreamReader;
import java.lang.reflect.Field;
import java.util.concurrent.CountDownLatch;

public final class ProcessWaitBridge {
    private static final int WAIT_SLICE_MS = 20;

    private static native boolean waitForProcess(long handle, int millis) throws IOException;

    private static void require(boolean condition, String message) {
        if (!condition) throw new AssertionError(message);
    }

    private static void checkInterrupted() throws InterruptedException {
        if (Thread.interrupted()) throw new InterruptedException();
    }

    private static int waitFor(Process child, boolean bridge) throws Exception {
        if (!bridge) return child.waitFor();
        Field field = child.getClass().getDeclaredField("handle");
        field.setAccessible(true);
        long handle = field.getLong(child);
        for (;;) {
            checkInterrupted();
            boolean exited = waitForProcess(handle, WAIT_SLICE_MS);
            checkInterrupted();
            if (exited) return child.exitValue();
        }
    }

    private static Process start(String executable) throws IOException {
        Process result = new ProcessBuilder(executable, "hold").start();
        BufferedReader stdout = new BufferedReader(new InputStreamReader(result.getInputStream()));
        String ids = stdout.readLine();
        require(ids != null && ids.matches("[0-9]+ [0-9]+"), "running payload identity");
        return result;
    }

    private static void expectInterrupt(Process child, boolean bridge) throws Exception {
        try {
            waitFor(child, bridge);
            throw new AssertionError("wait returned with a pending interrupt");
        } catch (InterruptedException expected) {
            require(!Thread.currentThread().isInterrupted(), "wait did not consume interrupt");
        }
    }

    private static final class Waiter extends Thread {
        private final Process child;
        private final boolean bridge;
        private final boolean interruptibleCase;
        private final CountDownLatch entered = new CountDownLatch(1);
        private Throwable failure;
        private int exit = -1;

        Waiter(Process child, boolean bridge, boolean interruptibleCase) {
            this.child = child;
            this.bridge = bridge;
            this.interruptibleCase = interruptibleCase;
        }

        public void run() {
            try {
                entered.countDown();
                if (interruptibleCase) expectInterrupt(child, bridge);
                else exit = waitFor(child, bridge);
            } catch (Throwable problem) {
                failure = problem;
            }
        }

        void finish() throws InterruptedException {
            join(5000);
            require(!isAlive(), "process waiter did not finish");
            if (failure != null) throw new AssertionError(failure);
        }
    }

    private static int run(String executable, boolean bridge, boolean destroy) throws Exception {
        Process child = start(executable);
        try {
            Thread.currentThread().interrupt();
            expectInterrupt(child, bridge);
            Waiter canceled = new Waiter(child, bridge, true);
            Waiter first = new Waiter(child, bridge, false);
            Waiter second = new Waiter(child, bridge, false);
            canceled.start();
            first.start();
            second.start();
            canceled.entered.await();
            first.entered.await();
            second.entered.await();
            Thread.sleep(100);
            long cancelAt = System.nanoTime();
            canceled.interrupt();
            canceled.finish();
            long cancelMillis = (System.nanoTime() - cancelAt) / 1000000;
            require(first.isAlive() && second.isAlive(), "interrupt affected other waiters");
            if (destroy) {
                child.destroy();
            } else {
                child.getOutputStream().write('Q');
                child.getOutputStream().flush();
            }
            first.finish();
            second.finish();
            int exit = child.exitValue();
            require(destroy || exit == 37, "natural exit status");
            require(first.exit == exit && second.exit == exit, "waiters agreed with the Odin result");
            child.destroy();
            require(waitFor(child, bridge) == exit, "completed process returned the same result after destroy");
            Thread.currentThread().interrupt();
            expectInterrupt(child, bridge);
            System.out.println("PASS wait mode=" + (bridge ? "single-handle" : "ga5")
                               + " termination=" + (destroy ? "destroy" : "natural")
                               + " cancel-ms=" + cancelMillis + " exit=" + exit);
            return exit;
        } finally {
            child.getInputStream().close();
            child.getOutputStream().close();
            child.getErrorStream().close();
            child.destroy();
        }
    }

    public static void main(String[] args) throws Exception {
        System.load(new File(args[0]).getAbsolutePath());
        String executable = new File(args[1]).getAbsolutePath();
        run(executable, false, false);
        run(executable, true, false);
        int original = run(executable, false, true);
        int singleHandle = run(executable, true, true);
        require(original == singleHandle, "destroy returned different Java results on the two wait paths");
    }
}

import java.io.BufferedReader;
import java.io.File;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.lang.management.ManagementFactory;
import java.lang.management.ThreadMXBean;
import java.lang.ref.WeakReference;
import java.util.Arrays;

public final class ProcessWait {
    private static final int ROUNDS = 12;
    private static final long DEADLINE_MS = 5000;

    private static void require(boolean condition, String message) {
        if (!condition) throw new AssertionError(message);
    }

    private static Process start(String executable) throws Exception {
        Process child = new ProcessBuilder(executable, "hold").start();
        BufferedReader stdout = new BufferedReader(new InputStreamReader(child.getInputStream()));
        String identity = stdout.readLine();
        require(identity != null && identity.matches("[0-9]+ [0-9]+"), "child reached its live gate");
        return child;
    }

    private static void expectRunning(Process child) {
        try {
            child.exitValue();
            throw new AssertionError("live child has an exit code");
        } catch (IllegalThreadStateException expected) {
        }
    }

    private static void expectInterrupted(Process child) throws Exception {
        try {
            child.waitFor();
            throw new AssertionError("wait returned with a pending interrupt");
        } catch (InterruptedException expected) {
            require(!Thread.currentThread().isInterrupted(), "wait did not clear the interrupt");
        }
    }

    private static final class Waiter extends Thread {
        private Process child;
        private Throwable failure;
        private final boolean expectInterrupt;
        private int exit = -1;

        Waiter(Process child, boolean expectInterrupt) {
            this.child = child;
            this.expectInterrupt = expectInterrupt;
            setDaemon(true);
        }

        public void run() {
            Process process = child;
            child = null;
            try {
                if (expectInterrupt) expectInterrupted(process);
                else exit = process.waitFor();
            } catch (Throwable problem) {
                failure = problem;
            }
        }

        void awaitNativeWait() throws InterruptedException {
            long start = System.nanoTime();
            while (isAlive() && elapsedMillis(start) < DEADLINE_MS) {
                for (StackTraceElement frame : getStackTrace()) {
                    if (frame.isNativeMethod() && frame.getClassName().equals("java.lang.ProcessImpl")
                            && frame.getMethodName().equals("waitForInterruptibly")) return;
                }
                Thread.sleep(1);
            }
            if (failure != null) throw new AssertionError(failure);
            throw new AssertionError("waiter did not enter ProcessImpl");
        }

        void finish() throws InterruptedException {
            join(DEADLINE_MS);
            require(!isAlive(), "waiter did not return");
            if (failure != null) throw new AssertionError(failure);
        }
    }

    private static long elapsedMillis(long start) {
        return (System.nanoTime() - start) / 1000000;
    }

    private static void release(OutputStream input) throws Exception {
        input.write('Q');
        input.flush();
    }

    private static void measureIdleWait(Waiter waiter) throws Exception {
        ThreadMXBean threads = ManagementFactory.getThreadMXBean();
        boolean supported = threads.isThreadCpuTimeSupported() && threads.isThreadCpuTimeEnabled();
        long before = supported ? threads.getThreadCpuTime(waiter.getId()) : -1;
        long start = System.nanoTime();
        Thread.sleep(1200);
        long elapsed = elapsedMillis(start);
        long after = supported ? threads.getThreadCpuTime(waiter.getId()) : -1;
        require(waiter.isAlive(), "idle waiter terminated before its child");
        if (before >= 0 && after >= before) {
            long cpu = (after - before) / 1000000;
            require(cpu < elapsed / 4, "idle waiter consumed " + cpu + " ms CPU in " + elapsed + " ms");
            System.out.println("PASS idle wait elapsed-ms=" + elapsed + " thread-cpu-ms=" + cpu);
        } else {
            System.out.println("PASS idle wait elapsed-ms=" + elapsed + " thread-cpu=unavailable");
        }
    }

    private static long run(String executable, boolean destroy, boolean measureIdle) throws Exception {
        Process child = start(executable);
        try {
            expectRunning(child);
            Thread.currentThread().interrupt();
            expectInterrupted(child);

            Waiter canceled = new Waiter(child, true);
            Waiter first = new Waiter(child, false);
            Waiter second = new Waiter(child, false);
            canceled.start();
            first.start();
            second.start();
            canceled.awaitNativeWait();
            first.awaitNativeWait();
            second.awaitNativeWait();
            if (measureIdle) measureIdleWait(first);

            long interruptAt = System.nanoTime();
            canceled.interrupt();
            canceled.finish();
            long latency = elapsedMillis(interruptAt);
            require(first.isAlive() && second.isAlive(), "interrupt interfered with other waiters");
            expectRunning(child);

            if (destroy) child.destroy();
            else release(child.getOutputStream());
            first.finish();
            second.finish();
            int expected = destroy ? 127 : 37;
            require(first.exit == expected && second.exit == expected && child.exitValue() == expected,
                    "unexpected process result " + first.exit + "/" + second.exit + "/" + child.exitValue());
            child.destroy();
            require(child.waitFor() == expected, "repeat destroy changed terminal result");
            Thread.currentThread().interrupt();
            expectInterrupted(child);
            return latency;
        } finally {
            try {
                child.getOutputStream().close();
                child.getInputStream().close();
                child.getErrorStream().close();
            } finally {
                child.destroy();
            }
        }
    }

    private static void verifyReachability(String executable) throws Exception {
        Process child = start(executable);
        WeakReference<Process> reference = new WeakReference<Process>(child);
        OutputStream input = child.getOutputStream();
        Waiter waiter = new Waiter(child, false);
        child = null;
        try {
            waiter.start();
            waiter.awaitNativeWait();
            for (int i = 0; i < 4; i++) {
                System.gc();
                System.runFinalization();
            }
            require(reference.get() != null, "process was collected during its native wait");
            release(input);
            waiter.finish();
            require(waiter.exit == 37, "wait lost its handle during collection");
        } finally {
            input.close();
        }
        System.out.println("PASS process handle owner reachable through GC and finalization");
    }

    public static void main(String[] args) throws Exception {
        String executable = new File(args[0]).getAbsolutePath();
        long[] latency = new long[ROUNDS];
        for (int i = 0; i < latency.length; i++) latency[i] = run(executable, (i & 1) != 0, i == 0);
        Arrays.sort(latency);
        System.out.println("PASS ProcessImpl wait rounds=" + latency.length + " natural=37 destroyed=127"
                + " cancel-ms min=" + latency[0] + " median=" + latency[latency.length / 2]
                + " max=" + latency[latency.length - 1]);
        verifyReachability(executable);
    }
}

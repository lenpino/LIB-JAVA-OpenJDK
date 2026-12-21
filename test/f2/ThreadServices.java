import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicReference;

public final class ThreadServices {
    private static final int ROUNDS = 128;
    private static final int POSTERS = 3;
    private static volatile int readyRound;
    private static volatile int postRound;
    private static volatile int releaseRound;
    private static final AtomicInteger posted = new AtomicInteger();
    private static final AtomicReference<Throwable> failure = new AtomicReference<Throwable>();

    private static void require(boolean condition, String message) {
        if (!condition) {
            throw new AssertionError(message);
        }
    }

    private static void checkFailure() {
        Throwable error = failure.get();
        if (error != null) {
            throw new AssertionError(error);
        }
    }

    private static void join(Thread thread) throws InterruptedException {
        thread.join(20000);
        require(!thread.isAlive(), "Timed out joining " + thread.getName());
        checkFailure();
    }

    private static void interruptRounds() throws InterruptedException {
        final Thread sleeper = new Thread("interrupt sleeper") {
            public void run() {
                try {
                    for (int round = 1; round <= ROUNDS; round++) {
                        readyRound = round;
                        if ((round & 1) != 0) {
                            while (releaseRound < round) {
                                Thread.yield();
                            }
                        }
                        try {
                            Thread.sleep((round & 3) == 2 ? 3000 : Long.MAX_VALUE);
                            throw new AssertionError("Lost interrupt in round " + round);
                        } catch (InterruptedException expected) {
                            // A round permits coalescing of its three posts.
                        }
                        while (posted.get() < round * POSTERS) {
                            Thread.yield();
                        }
                        Thread.interrupted();
                        require(!isInterrupted(), "Interrupt remained set after clear");
                        if (round % 16 == 0) {
                            long start = System.nanoTime();
                            Thread.sleep(40);
                            require(System.nanoTime() - start >= 20000000,
                                    "Sleep returned before the timeout");
                        }
                    }
                } catch (Throwable error) {
                    failure.set(error);
                }
            }
        };
        Thread[] posters = new Thread[POSTERS];
        sleeper.start();
        for (int index = 0; index < posters.length; index++) {
            posters[index] = new Thread("interrupt poster " + index) {
                public void run() {
                    for (int round = 1; round <= ROUNDS; round++) {
                        while (postRound < round && failure.get() == null) {
                            Thread.yield();
                        }
                        if (failure.get() != null) {
                            return;
                        }
                        sleeper.interrupt();
                        posted.incrementAndGet();
                    }
                }
            };
            posters[index].start();
        }
        for (int round = 1; round <= ROUNDS; round++) {
            while (readyRound < round ||
                    ((round & 1) == 0 && sleeper.getState() != Thread.State.TIMED_WAITING)) {
                checkFailure();
                Thread.yield();
            }
            postRound = round;
            while (posted.get() < round * POSTERS) {
                checkFailure();
                Thread.yield();
            }
            releaseRound = round;
        }
        join(sleeper);
        for (Thread poster : posters) {
            join(poster);
        }
        System.out.println("PASS interrupt rounds=" + ROUNDS + " posts=" + posted.get());
    }

    private static void interruptProcessWait(String sleepExecutable) throws Exception {
        final Process child = new ProcessBuilder(sleepExecutable, "8").start();
        final CountDownLatch entered = new CountDownLatch(1);
        Thread waiter = new Thread("GA5 process waiter") {
            public void run() {
                try {
                    entered.countDown();
                    child.waitFor();
                    throw new AssertionError("Process wait returned without interrupt");
                } catch (InterruptedException expected) {
                    if (isInterrupted()) {
                        failure.set(new AssertionError("Process wait did not clear interrupt"));
                    }
                } catch (Throwable error) {
                    failure.set(error);
                }
            }
        };
        try {
            waiter.start();
            require(entered.await(2, TimeUnit.SECONDS), "Process waiter did not enter");
            Thread.sleep(150);
            waiter.interrupt();
            waiter.join(2500);
            require(!waiter.isAlive(), "Process wait did not wake before child exit");
            checkFailure();
            try {
                child.exitValue();
                throw new AssertionError("Child exited before the process-wait check");
            } catch (IllegalThreadStateException expected) {
                System.out.println("PASS GA5 process wait interrupted");
            }
        } finally {
            child.destroy();
            waiter.join(4000);
        }
    }

    public static void main(String[] args) throws Exception {
        Runtime.getRuntime().addShutdownHook(new Thread("completion hook") {
            public void run() {
                System.out.println("PASS shutdown hook");
            }
        });
        if (args.length == 0) {
            interruptRounds();
        } else {
            interruptProcessWait(args[0]);
        }
    }
}

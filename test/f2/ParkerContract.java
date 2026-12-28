import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.locks.LockSupport;

public class ParkerContract {
    private static final long SECOND = TimeUnit.SECONDS.toNanos(1);

    private static void check(boolean condition, String message) {
        if (!condition) throw new AssertionError(message);
    }

    private static void checkCurrentThread() {
        Thread current = Thread.currentThread();
        LockSupport.unpark(current);
        LockSupport.unpark(current);
        long start = System.nanoTime();
        LockSupport.parkUntil(System.currentTimeMillis() - 1);
        LockSupport.parkNanos(3 * SECOND);
        check(System.nanoTime() - start < SECOND, "expired deadline consumed the permit");

        current.interrupt();
        start = System.nanoTime();
        LockSupport.parkNanos(3 * SECOND);
        check(System.nanoTime() - start < SECOND, "an interrupted park blocked");
        check(Thread.interrupted(), "park cleared the Java interrupt bit");
    }

    private static void checkBlockedThread(final boolean absolute, final boolean wide)
            throws Exception {
        final CountDownLatch ready = new CountDownLatch(1);
        final CountDownLatch returned = new CountDownLatch(1);
        Thread waiter = new Thread(new Runnable() {
            public void run() {
                ready.countDown();
                if (absolute) {
                    LockSupport.parkUntil(System.currentTimeMillis() + 5000);
                } else if (wide) {
                    LockSupport.parkNanos(TimeUnit.MILLISECONDS.toNanos(1L << 32));
                } else {
                    LockSupport.park();
                }
                returned.countDown();
            }
        }, "parker-waiter");
        waiter.setDaemon(true);
        waiter.start();
        check(ready.await(3, TimeUnit.SECONDS), "parker worker did not start");
        long deadline = System.nanoTime() + 2 * SECOND;
        Thread.State expected = absolute || wide ? Thread.State.TIMED_WAITING : Thread.State.WAITING;
        while (waiter.getState() != expected && returned.getCount() != 0) {
            check(System.nanoTime() < deadline, "parker worker did not block");
            Thread.yield();
        }
        // While this Java thread observes the waiter, it has no outstanding permit.
        check(!returned.await(60, TimeUnit.MILLISECONDS), "park returned before unpark");
        LockSupport.unpark(waiter);
        check(returned.await(3, TimeUnit.SECONDS), "unpark failed to wake the waiter");
        waiter.join(3000);
        check(!waiter.isAlive(), "parker worker did not terminate");
    }

    public static void main(String[] args) throws Exception {
        checkCurrentThread();
        // A long relative park is also an integration check for native timeout slicing.
        boolean wide = args.length != 0 && "wide".equals(args[0]);
        checkBlockedThread(false, false);
        checkBlockedThread(true, false);
        if (wide) checkBlockedThread(false, true);
        System.out.println("PASS Parker contract wide=" + wide);
    }
}

import java.lang.management.GarbageCollectorMXBean;
import java.lang.management.ManagementFactory;
import java.util.List;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicIntegerArray;
import java.util.concurrent.atomic.AtomicReference;
import sun.management.counter.Counter;
import sun.management.counter.LongCounter;
import sun.management.counter.perf.PerfInstrumentation;
import sun.misc.Perf;

public final class VMWorkerContract {
    private static final int WORKERS = 4;
    private static final int COLLECTIONS = 8;

    private static LongCounter watcherTicks() throws Exception {
        PerfInstrumentation perf = new PerfInstrumentation(Perf.getPerf().attach(0, "r"));
        List<Counter> counters = perf.findByPattern("^sun\\.os\\.hrt\\.ticks$");
        if (counters.size() != 1 || !(counters.get(0) instanceof LongCounter)) {
            throw new AssertionError("Missing WatcherThread timer sample");
        }
        return (LongCounter) counters.get(0);
    }

    private static long collectionCount(List<GarbageCollectorMXBean> collectors) {
        long total = 0;
        for (GarbageCollectorMXBean collector : collectors) {
            long count = collector.getCollectionCount();
            if (count >= 0) {
                total += count;
            }
        }
        return total;
    }

    public static void main(String[] args) throws Exception {
        final AtomicBoolean stopping = new AtomicBoolean();
        final AtomicIntegerArray batches = new AtomicIntegerArray(WORKERS);
        final AtomicReference<Throwable> failure = new AtomicReference<Throwable>();
        final CountDownLatch ready = new CountDownLatch(WORKERS);
        Thread[] workers = new Thread[WORKERS];
        LongCounter ticks = watcherTicks();
        long initialTicks = ticks.longValue();
        List<GarbageCollectorMXBean> collectors = ManagementFactory.getGarbageCollectorMXBeans();
        long initialCollections = collectionCount(collectors);

        for (int i = 0; i < WORKERS; i++) {
            final int worker = i;
            workers[i] = new Thread(new Runnable() {
                public void run() {
                    byte[][] retained = new byte[32][];
                    ready.countDown();
                    try {
                        int batch = 0;
                        while (!stopping.get()) {
                            for (int slot = 0; slot < retained.length; slot++) {
                                byte[] data = new byte[4096];
                                data[0] = (byte) (batch + slot + worker);
                                retained[slot] = data;
                            }
                            if (retained[0][0] != (byte) (batch + worker)) {
                                throw new AssertionError("Retained data changed across GC");
                            }
                            batches.set(worker, ++batch);
                            Thread.sleep(1);
                        }
                    } catch (Throwable error) {
                        failure.compareAndSet(null, error);
                    }
                }
            }, "vm-worker-contract-allocator-" + i);
            workers[i].start();
        }

        try {
            ready.await();
            for (int round = 0; round < COLLECTIONS; round++) {
                System.gc();
                Thread.sleep(40);
            }
            long completedCollections = collectionCount(collectors) - initialCollections;
            if (completedCollections < COLLECTIONS) {
                throw new AssertionError("Only " + completedCollections + " collections completed");
            }
            if (ticks.longValue() <= initialTicks) {
                throw new AssertionError("WatcherThread samples did not advance");
            }
            System.out.println("PASS concurrent collections=" + completedCollections +
                               " watcher ticks advanced");
        } finally {
            stopping.set(true);
            for (Thread worker : workers) {
                worker.join();
            }
        }

        if (failure.get() != null) {
            throw new AssertionError(failure.get());
        }
        for (int i = 0; i < WORKERS; i++) {
            if (batches.get(i) < 2) {
                throw new AssertionError("Allocator did not make progress: " + i);
            }
        }
        Runtime.getRuntime().addShutdownHook(new Thread(new Runnable() {
            public void run() {
                System.out.println("PASS shutdown hook");
            }
        }));
        System.out.println("PASS allocator threads joined=" + WORKERS);
    }
}

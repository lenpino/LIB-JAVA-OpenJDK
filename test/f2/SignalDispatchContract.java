import java.io.FileOutputStream;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;
import sun.misc.Signal;
import sun.misc.SignalHandler;

public class SignalDispatchContract {
    private static final int ROUNDS = 12;

    private static Thread producer(final Signal signal, final CountDownLatch start) {
        return new Thread(new Runnable() {
            public void run() {
                try {
                    if (!start.await(5, TimeUnit.SECONDS)) return;
                } catch (InterruptedException interrupted) {
                    Thread.currentThread().interrupt();
                    return;
                }
                for (int i = 0; i < ROUNDS; ++i) Signal.raise(signal);
            }
        }, "post-" + signal.getName());
    }

    private static void checkDelivery(final Signal interrupt, final Signal terminate,
                                      boolean concurrent) throws Exception {
        final AtomicInteger interrupts = new AtomicInteger();
        final AtomicInteger terminations = new AtomicInteger();
        final CountDownLatch delivered = new CountDownLatch(2 * ROUNDS);
        SignalHandler handler = new SignalHandler() {
            public void handle(Signal signal) {
                if (signal.getNumber() == interrupt.getNumber()) interrupts.incrementAndGet();
                if (signal.getNumber() == terminate.getNumber()) terminations.incrementAndGet();
                delivered.countDown();
            }
        };
        SignalHandler oldInterrupt = Signal.handle(interrupt, handler);
        SignalHandler oldTerminate = Signal.handle(terminate, handler);
        try {
            if (concurrent) {
                CountDownLatch start = new CountDownLatch(1);
                Thread first = producer(interrupt, start);
                Thread second = producer(terminate, start);
                first.setDaemon(true);
                second.setDaemon(true);
                first.start();
                second.start();
                start.countDown();
                first.join(5000);
                second.join(5000);
                if (first.isAlive() || second.isAlive()) throw new AssertionError("Signal producer timed out");
            } else {
                for (int i = 0; i < ROUNDS; ++i) {
                    Signal.raise(interrupt);
                    Signal.raise(terminate);
                }
            }
            if (!delivered.await(5, TimeUnit.SECONDS) ||
                interrupts.get() != ROUNDS || terminations.get() != ROUNDS) {
                throw new AssertionError("Signal counts INT=" + interrupts + " TERM=" + terminations);
            }
            System.out.println("PASS signal dispatch " + (concurrent ? "concurrent" : "sequential") +
                               " INT=" + interrupts + " TERM=" + terminations);
        } finally {
            Signal.handle(terminate, oldTerminate);
            Signal.handle(interrupt, oldInterrupt);
        }
    }

    public static void main(String[] args) throws Exception {
        Signal interrupt = new Signal("INT");
        if (args.length == 1 && "console".equals(args[0])) {
            checkConsole(interrupt);
            return;
        }
        Signal terminate = new Signal("TERM");
        checkDelivery(interrupt, terminate, false);
        if (args.length == 0) {
            Thread.sleep(50);
            checkDelivery(interrupt, terminate, true);
            Thread.sleep(50);
            checkDelivery(interrupt, terminate, false);
        }
        Runtime.getRuntime().addShutdownHook(new Thread(new Runnable() {
            public void run() {
                System.out.println("PASS signal workload shutdown");
            }
        }));
    }

    private static void checkConsole(Signal interrupt) throws Exception {
        final AtomicInteger count = new AtomicInteger();
        final CountDownLatch delivered = new CountDownLatch(1);
        SignalHandler old = Signal.handle(interrupt, new SignalHandler() {
            public void handle(Signal signal) {
                count.incrementAndGet();
                delivered.countDown();
            }
        });
        try {
            Thread.currentThread().setName("console-signal-probe");
            System.out.println("READY console signal probe");
            System.out.flush();
            FileOutputStream ready = new FileOutputStream("console.ready");
            ready.close();
            if (!delivered.await(20, TimeUnit.SECONDS) || count.get() != 1) {
                throw new AssertionError("Console Ctrl+C count=" + count);
            }
            System.out.println("PASS console Ctrl+C INT=1");
        } finally {
            Signal.handle(interrupt, old);
        }
    }
}

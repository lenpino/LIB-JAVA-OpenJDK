public class GuardContract {
    private static native int probe();
    private static native int relay();
    private static native void fault(boolean red);
    private static native int stackBounds(String thread);
    private static native int attachedStackBounds();
    private static native int attachedStackLifecycle(int redPages, int yellowPages);
    private static native int existingStackGuard();
    private static native int committedStackLifecycle();
    private static native int changedStackBoundary();
    private static native int failedAttach(ThreadGroup group);
    private static native int klibcStackLifecycle(boolean useBridge);
    private static native boolean nativeWorkerPriority(boolean aboveNormal);
    private static native int ordinaryWorkerLayout(int priorityLevel);
    private static native boolean checkInterruptEvent(boolean expected);

    private static void nativeWorkerBody() {
        Thread worker = Thread.currentThread();
        int originalPriority = worker.getPriority();
        try {
            worker.setPriority(3);
            if (!nativeWorkerPriority(false)) {
                throw new AssertionError("Native worker did not report below-normal priority");
            }
            worker.setPriority(7);
            if (!nativeWorkerPriority(true)) {
                throw new AssertionError("Native worker did not report above-normal priority");
            }
        } finally {
            worker.setPriority(originalPriority);
        }

        java.util.concurrent.locks.LockSupport.unpark(worker);
        java.util.concurrent.locks.LockSupport.park();
        worker.interrupt();
        try {
            Thread.sleep(1);
            throw new AssertionError("Native worker sleep ignored interruption");
        } catch (InterruptedException expected) {
            if (worker.isInterrupted()) {
                throw new AssertionError("Native worker interrupt remained set");
            }
        }
        checkGuardChain("kLIBC worker");
        System.out.println("PASS kLIBC worker Java callback");
    }

    private static void checkGuardChain(String thread) {
        int result = probe();
        if (result != 0) throw new AssertionError(thread + " native guard probe result=" + result);
        System.out.println("PASS native guard chain on " + thread);
    }

    private static int recurse(int depth) {
        return recurse(depth + 1) + depth;
    }

    private static void checkRejectedNativeStack() {
        Thread rejected = new Thread(null, new Runnable() {
            public void run() {
                throw new AssertionError("rejected native worker ran");
            }
        }, "oversized-native-stack", Long.MAX_VALUE);
        try {
            rejected.start();
            throw new AssertionError("oversized native stack was accepted");
        } catch (OutOfMemoryError expected) {
            if (rejected.isAlive() || rejected.getState() != Thread.State.NEW)
                throw new AssertionError("rejected native worker was published");
        }
        System.out.println("PASS rejected native stack leaves the Java thread unstarted");
    }

    public static void primordial(String library) {
        System.load(library);
        checkGuardChain("primordial thread");
        for (int round = 0; round < 2; ++round) {
            try {
                recurse(0);
                throw new AssertionError("primordial recursion returned");
            } catch (StackOverflowError expected) {
                checkGuardChain("primordial thread after overflow " + (round + 1));
            }
        }
        System.out.println("PASS primordial stack overflow recovery");
    }

    private static void checkStackBounds() throws InterruptedException {
        int primordial = stackBounds("primordial");
        final int[] worker = {-1};
        Thread thread = new Thread(new Runnable() {
            public void run() {
                worker[0] = stackBounds("java-worker");
            }
        }, "stack-bounds");
        thread.setDaemon(true);
        thread.start();
        thread.join(10000);
        if (thread.isAlive()) throw new AssertionError("stack bounds worker timed out");
        int attached = attachedStackBounds();
        if (primordial != 0 || worker[0] != 0 || attached != 0) {
            throw new AssertionError("stack bounds probe results=" + primordial + "," +
                                     worker[0] + "," + attached);
        }
        System.out.println("PASS native stack bounds match Odin");
    }

    public static void main(String[] args) throws Exception {
        if (args.length == 2 && "primordial".equals(args[1])) {
            primordial(args[0]);
            return;
        }
        System.load(args[0]);
        if (args.length == 2 && ("klibc-stack".equals(args[1]) || "klibc-stack-raw".equals(args[1]))) {
            boolean useBridge = "klibc-stack".equals(args[1]);
            int result = klibcStackLifecycle(useBridge);
            if (result != 0) throw new AssertionError("kLIBC stack lifecycle result=" + result);
            System.out.println("PASS kLIBC worker attaches, executes Java and detaches, bridge=" + useBridge);
            return;
        }
        if (args.length == 2 && "existing-guard".equals(args[1])) {
            int result = existingStackGuard();
            if (result != 0) throw new AssertionError("existing stack guard result=" + result);
            System.out.println("PASS external attach preserves existing stack guard");
            return;
        }
        if (args.length == 2 && "committed-stack".equals(args[1])) {
            int result = committedStackLifecycle();
            if (result != 0) throw new AssertionError("committed stack lifecycle result=" + result);
            System.out.println("PASS external lifecycle restores committed stack");
            return;
        }
        if (args.length == 2 && "changed-boundary".equals(args[1])) {
            int result = changedStackBoundary();
            if (result != 0) throw new AssertionError("changed stack boundary result=" + result);
            System.out.println("PASS external detach preserves changed stack boundary");
            return;
        }
        if (args.length == 2 && "failed-attach".equals(args[1])) {
            ThreadGroup group = new ThreadGroup("obsolete");
            group.destroy();
            int result = failedAttach(group);
            if (result != 0) throw new AssertionError("failed attach rollback result=" + result);
            System.out.println("PASS failed external attach restores the stack");
            return;
        }
        if (args.length == 2 && "shutdown".equals(args[1])) {
            Runtime.getRuntime().addShutdownHook(new Thread(new Runnable() {
                public void run() {
                    System.out.println("PASS VM shutdown hook");
                }
            }));
            return;
        }
        if (args.length == 4 && "lifecycle".equals(args[1])) {
            int result = attachedStackLifecycle(Integer.parseInt(args[2]),
                                                Integer.parseInt(args[3]));
            if (result != 0) throw new AssertionError("external thread lifecycle result=" + result);
            System.out.println("PASS external thread lifecycle");
            return;
        }
        if (args.length == 2 && "bounds".equals(args[1])) {
            checkStackBounds();
            return;
        }
        final boolean verifyNativeWorker = args.length == 2 && "ordinary-native".equals(args[1]);
        final boolean verifyEvent = args.length == 2 &&
            ("native-interrupt-event".equals(args[1]) || "hybrid-interrupt-event".equals(args[1]));
        final boolean expectMirroredEvent = verifyEvent && "hybrid-interrupt-event".equals(args[1]);
        if (verifyNativeWorker) checkRejectedNativeStack();
        final boolean verifyRouting = args.length == 2 && "route".equals(args[1]);
        final boolean red = args.length == 2 && "red".equals(args[1]);
        final boolean access = args.length == 2 && "access".equals(args[1]);
        checkGuardChain("primordial thread");

        final Throwable[] failure = new Throwable[1];
        Thread worker = new Thread(new Runnable() {
            public void run() {
                try {
                    if (verifyEvent && !checkInterruptEvent(expectMirroredEvent)) {
                        throw new AssertionError("unexpected interrupt event");
                    }
                    if (verifyNativeWorker) {
                        int layout = ordinaryWorkerLayout(0);
                        if (layout != 0) throw new AssertionError("native worker startup=" + layout);
                        Thread.currentThread().setPriority(7);
                        layout = ordinaryWorkerLayout(15);
                        if (layout != 0) throw new AssertionError("native worker live=" + layout);
                    }
                    if (red || access) {
                        fault(red);
                        throw new AssertionError("fatal fault returned");
                    }
                    if (verifyRouting && relay() != 0) {
                        throw new AssertionError("foreign fault did not reach the lower observer");
                    }
                    checkGuardChain("Java worker");
                    for (int round = 0; round < 2; ++round) {
                        try {
                            recurse(0);
                            throw new AssertionError("recursion returned");
                        } catch (StackOverflowError expected) {
                            checkGuardChain("Java worker after overflow " + (round + 1));
                        }
                    }
                } catch (Throwable error) {
                    failure[0] = error;
                }
            }
        }, "guard-contract");
        if (verifyNativeWorker) worker.setPriority(3);
        worker.setDaemon(true);
        worker.start();
        worker.join(10000);
        if (worker.isAlive()) throw new AssertionError("guard worker timed out");
        if (failure[0] != null) throw new AssertionError(failure[0]);
        System.out.println("PASS repeated Java stack overflow recovery");
    }
}

public final class FatalReporters {
    private static native void prepare();
    private static native void fail(boolean secondary);

    public static void main(String[] args) throws InterruptedException {
        System.load(args[0]);
        prepare();
        Thread secondary = new Thread("secondary-fatal-reporter") {
            public void run() {
                fail(true);
            }
        };
        secondary.start();
        Thread primary = new Thread("primary-fatal-reporter") {
            public void run() {
                fail(false);
            }
        };
        primary.start();
        primary.join();
        secondary.join();
        throw new AssertionError("Both reporters unexpectedly returned");
    }
}

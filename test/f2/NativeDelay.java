public final class NativeDelay {
    public static void main(String[] args) throws Exception {
        long started = System.nanoTime();
        for (int i = 0; i < 4; i++) {
            Thread.currentThread().interrupt();
            Thread.yield();
            if (!Thread.interrupted()) throw new AssertionError("yield cleared interruption");
            Thread.sleep(0);
        }
        long elapsed = (System.nanoTime() - started) / 1000000;
        if (elapsed <= 0) throw new AssertionError("converted delays did not advance time");
        System.out.println("PASS converted yield and sleep elapsed-ms=" + elapsed);
    }
}

public class ClockContract {
    private static void require(boolean condition, String message) {
        if (!condition) throw new AssertionError(message);
    }

    public static void main(String[] args) throws Exception {
        long startWall = System.currentTimeMillis();
        long start = System.nanoTime();
        boolean wallOrigin = Math.abs(start / 1000000 - startWall) < 10000;
        require(wallOrigin == "startup-fallback".equals(args[0]), "clock origin " + args[0]);

        Thread.sleep(250);
        long now = System.nanoTime();
        long wallMillis = System.currentTimeMillis() - startWall;
        long elapsedMillis = (now - start) / 1000000;
        require(elapsedMillis >= 150 && elapsedMillis < 5000,
                "nanosecond conversion elapsed-ms=" + elapsedMillis + " wall-ms=" + wallMillis);
        require(Math.abs(elapsedMillis - wallMillis) < 150, "elapsed conversion compared with wall clock");

        final int[] iterations = new int[4];
        Thread[] workers = new Thread[iterations.length];
        for (int i = 0; i < workers.length; ++i) {
            final int index = i;
            workers[i] = new Thread(new Runnable() {
                public void run() {
                    long previous = System.nanoTime();
                    while (iterations[index] < 10000) {
                        long current = System.nanoTime();
                        require(current >= previous, "clock decreased in a worker");
                        previous = current;
                        ++iterations[index];
                    }
                }
            });
            workers[i].start();
        }
        for (int i = 0; i < workers.length; ++i) {
            workers[i].join();
            require(iterations[i] == 10000, "worker did not finish");
        }
        System.out.println("PASS clock mode=" + args[0] + " elapsed-ms=" + elapsedMillis
                           + " wall-ms=" + wallMillis + " samples=40000");
    }
}

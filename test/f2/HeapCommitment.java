public final class HeapCommitment {
    private static final int MEBIBYTE = 1024 * 1024;
    private static final int BLOCK_COUNT = 24;

    private static long expandHeap(Runtime runtime) {
        byte[][] retained = new byte[BLOCK_COUNT][];
        for (int i = 0; i < retained.length; ++i) {
            retained[i] = new byte[MEBIBYTE];
            retained[i][0] = (byte) i;
        }
        for (int i = 0; i < retained.length; ++i) {
            if (retained[i][0] != (byte) i) {
                throw new AssertionError("Retained block changed");
            }
        }
        return runtime.totalMemory();
    }

    public static void main(String[] args) {
        Runtime runtime = Runtime.getRuntime();
        for (int cycle = 1; cycle <= 3; ++cycle) {
            long initial = runtime.totalMemory();
            long expanded = expandHeap(runtime);
            if (expanded <= initial) {
                throw new AssertionError("Heap did not expand");
            }
            long shrinkTarget = (BLOCK_COUNT - 1L) * MEBIBYTE;
            for (int attempt = 0; attempt < 10 && runtime.totalMemory() >= shrinkTarget; ++attempt) {
                System.gc();
            }
            long shrunk = runtime.totalMemory();
            if (shrunk >= shrinkTarget) {
                throw new AssertionError("Heap did not shrink below the next allocation");
            }
            System.out.println("cycle=" + cycle + " initial=" + initial
                    + " expanded=" + expanded + " shrunk=" + shrunk);
        }
        System.out.println("PASS heap commitment");
    }
}

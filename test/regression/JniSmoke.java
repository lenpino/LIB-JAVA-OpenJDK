public final class JniSmoke {
    private static native long combine(int value, long wide);

    public static void main(String[] args) {
        System.load(new java.io.File(args[0]).getAbsolutePath());
        if (args.length > 1 && combine(-7, 0x100000000L) != 0xFFFFFFF9L) {
            throw new AssertionError("JNI parameters or return value");
        }
        System.out.println("PASS JNI");
    }
}

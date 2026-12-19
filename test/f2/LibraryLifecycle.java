import java.io.File;
import java.lang.ref.WeakReference;
import java.net.URL;
import java.net.URLClassLoader;

public final class LibraryLifecycle {
    private static WeakReference<ClassLoader> load(File classes, String library)
            throws Exception {
        URLClassLoader loader = new URLClassLoader(new URL[] {classes.toURI().toURL()}, null);
        Class<?> smoke = Class.forName("JniSmoke", true, loader);
        smoke.getMethod("main", String[].class).invoke(null, (Object) new String[] {library});
        return new WeakReference<ClassLoader>(loader);
    }

    private static void awaitRelease(WeakReference<ClassLoader> loader)
            throws InterruptedException {
        for (int attempt = 0; attempt < 100; ++attempt) {
            System.gc();
            System.runFinalization();
            if (loader.get() == null) {
                return;
            }
            Thread.sleep(20);
        }
        throw new AssertionError("JNI class loader was not collected");
    }

    public static void main(String[] args) throws Exception {
        File expectedHome = new File(args[0]).getCanonicalFile();
        File actualHome = new File(System.getProperty("java.home")).getCanonicalFile();
        if (!expectedHome.getPath().equalsIgnoreCase(actualHome.getPath())) {
            throw new AssertionError("Unexpected java.home: " + actualHome);
        }
        System.out.println("java.home=" + actualHome);
        File classes = new File(args[1]);
        for (int cycle = 0; cycle < 2; ++cycle) {
            awaitRelease(load(classes, args[2]));
        }
        System.out.println("PASS LX lifecycle");
    }
}

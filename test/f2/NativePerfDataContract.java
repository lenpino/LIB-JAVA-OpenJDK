import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import sun.misc.Perf;

public class NativePerfDataContract {
    public static void main(String[] args) throws Exception {
        Perf perf = Perf.getPerf();
        ByteBuffer local = perf.attach(0, "r");
        if (!local.isDirect() || local.capacity() < 4 ||
                local.getInt(0) != 0xcafec0c0) {
            throw new AssertionError("Invalid local PerfData prologue");
        }

        ByteBuffer counter = perf.createLong("f2.perf.contract", 3, 1, 123L);
        if (counter.capacity() != 8 ||
                counter.order(ByteOrder.nativeOrder()).getLong(0) != 123L) {
            throw new AssertionError("Invalid local PerfData counter");
        }

        try {
            perf.attach(Integer.MAX_VALUE, "r");
            throw new AssertionError("Cross-process attachment unexpectedly succeeded");
        } catch (UnsupportedOperationException expected) {
            System.out.println("PASS private PerfData and explicit cross-process rejection");
        }
    }
}

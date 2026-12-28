import java.lang.reflect.Method;
import sun.misc.VMSupport;

public final class LxJvmLookup {
    public static void main(String[] args) throws Exception {
        Class<?> version = Class.forName("sun.misc.Version");
        Method getJvmVersionInfo = version.getDeclaredMethod("getJvmVersionInfo");
        getJvmVersionInfo.setAccessible(true);
        if (!Boolean.TRUE.equals(getJvmVersionInfo.invoke(null))) {
            throw new AssertionError("JVM_GetVersionInfo was not resolved");
        }
        if (VMSupport.getAgentProperties() == null) {
            throw new AssertionError("JVM_InitAgentProperties returned no properties");
        }
        System.out.println("PASS native JVM version and agent property lookups");
    }
}

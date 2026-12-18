public class Codes {
  static int num(String name, String key) throws Exception {
    java.lang.reflect.Field f =
        Class
            .forName(name.startsWith("android.os.") ? name
                                                    : "android.app." + name)
            .getDeclaredField(key);
    f.setAccessible(true);
    return f.getInt(null);
  }
  public static void main(String[] a) throws Exception {
    System.out.println(
        num("IActivityManager$Stub", "TRANSACTION_registerUidObserverForUids") +
        " " + num("IActivityManager$Stub", "TRANSACTION_getUidProcessState") +
        " " + num("IUidObserver$Stub", "TRANSACTION_onUidStateChanged") +
        " " + num("ActivityManager", "PROCESS_STATE_TOP") + " " +
        num("ActivityManager", "UID_OBSERVER_PROCSTATE") + " " +
        num("android.os.IPowerManager$Stub", "TRANSACTION_isInteractive") +
        " " +
        num("android.os.IPowerManager$Stub", "TRANSACTION_isPowerSaveMode") +
        " " +
        num("android.os.IPowerManager$Stub", "TRANSACTION_setPowerBoost") +
        " " + num("android.os.PowerManagerInternal", "BOOST_INTERACTION"));
  }
}

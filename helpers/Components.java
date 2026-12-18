import android.content.ComponentName;
import java.io.*;
import java.lang.reflect.*;
public class Components {
  public static void main(String[] a) throws Exception {
    Object pm = Class.forName("android.app.ActivityThread")
                    .getMethod("getPackageManager")
                    .invoke(null);
    Class<?> c = Class.forName("android.content.pm.IPackageManager");
    Method get = c.getMethod("getComponentEnabledSetting", ComponentName.class,
                             int.class);
    Method set = c.getMethod("setComponentEnabledSetting", ComponentName.class,
                             int.class, int.class, int.class, String.class);
    Method service = c.getMethod("getServiceInfo", ComponentName.class,
                                 long.class, int.class);
    Method receiver = c.getMethod("getReceiverInfo", ComponentName.class,
                                  long.class, int.class);
    String mode = a.length == 0 ? "status" : a[0];
    if (!(mode.equals("apply") || mode.equals("restore") ||
          mode.equals("status")))
      throw new IllegalArgumentException();
    BufferedReader reader =
        new BufferedReader(new InputStreamReader(System.in));
    int ok = 0, skipped = 0, failed = 0;
    for (String l; (l = reader.readLine()) != null;) {
      String[] f = l.trim().split("\\s+");
      if (f[0].isEmpty() || f[0].startsWith("#"))
        continue;
      try {
        ComponentName n = ComponentName.unflattenFromString(f[0]);
        int saved = Integer.parseInt(f[1]);
        if (n == null || saved < 0 || saved > 1)
          throw new IllegalArgumentException();
        long flags = 0x200L | 0x40000L | 0x80000L;
        if (service.invoke(pm, n, flags, 0) == null &&
            receiver.invoke(pm, n, flags, 0) == null) {
          System.out.println("skip missing " + f[0]);
          skipped++;
          continue;
        }
        int old = (int)get.invoke(pm, n, 0);
        if (mode.equals("status")) {
          System.out.println(f[0] + " " + old);
          continue;
        }
        int goal = mode.equals("restore") ? saved : 2;
        if (old != goal) {
          if (old != (mode.equals("restore") ? 2 : saved)) {
            System.out.println("skip changed " + f[0]);
            skipped++;
            continue;
          }
          set.invoke(pm, n, goal, 1, 0, "com.android.shell");
        }
        if ((int)get.invoke(pm, n, 0) != goal)
          throw new IllegalStateException();
        ok++;
      } catch (Exception e) {
        failed++;
        System.err.println("error " + f[0] + " " +
                           e.getClass().getSimpleName());
      }
    }
    if (!mode.equals("status"))
      System.out.println("verified=" + ok + " skipped=" + skipped +
                         " errors=" + failed);
    if (failed > 0)
      System.exit(1);
  }
}

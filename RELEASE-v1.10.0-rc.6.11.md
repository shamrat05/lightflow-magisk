# LightFlow 1.10.0-rc.6.11

For the RMX3741 running Android 15. This prerelease fixes a failure during Magisk startup that could leave the frame helper, DNS scheduling and package watcher inactive until manual launch.

- Android could reject the package lookup when it inherited the Magisk log descriptor. The launcher now isolates that command's input and error streams.
- The launcher resolves the executable path before checking a running process. Relative paths and stale PID files are supported.
- Magisk uses the same system shell as manual startup. If needed, it retries after 5 seconds and then 20 seconds. The helper respects its off switch and the module's disable and remove flags. There is no continuing retry timer.
- Failure messages in `/data/adb/lightflow.log` identify the startup stage without listing installed packages.

## Verification

Android checks reproduced the package lookup failure with redirected output and tested recovery with a stale PID, relative script path, a simulated first-attempt failure and a second startup. The test also checked the off switch. A fresh device reboot with this build remains unverified.

The [previous prerelease](https://github.com/shamrat05/lightflow-magisk/releases/tag/v1.10.0-rc.6.10) documents optional app enrollment and status. This release leaves app policies, thermal checks and battery thresholds unchanged.

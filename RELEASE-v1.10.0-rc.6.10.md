# LightFlow 1.10.0-rc.6.10

For the RMX3741 on Android 15. This prerelease fixes a startup failure when a supported app is missing.

- YouTube, Facebook, Instagram and X are optional. The helper reads the owner profile once at startup and registers only installed app UIDs. X remains limited to DNS scheduling.
- The existing package watcher drops removed or reassigned UIDs. With no supported apps, it continues checking relevant package updates without registering a foreground observer.
- In the helper status, the four digits after `apps=` show which apps are enrolled in the order above. For example, `1101` means YouTube, Facebook and X.
- After installing or reinstalling a target app, restart the helper or reboot to enroll its new identity. If the helper is enabled, run `su -c 'sh /data/adb/modules/lightflow/smooth.sh stop && sh /data/adb/modules/lightflow/smooth.sh boot'`.

The [previous release notes](https://github.com/shamrat05/lightflow-magisk/releases/tag/v1.10.0-rc.6.9) describe background limits, notification effects and controls. This update keeps those policies and the thermal and battery safeguards.

## Verification

Launcher and native tests cover all 16 app combinations. The Android test also checks removal, UID replacement, update batching and invalid UIDs. On-device checks exercised startup in observation mode with Instagram missing, individual apps and no targets. A full phone reboot and long-term battery savings have not been verified.

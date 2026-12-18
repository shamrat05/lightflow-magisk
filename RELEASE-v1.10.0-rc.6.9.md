# LightFlow v1.10.0-rc.6.9

This prerelease targets rooted Realme RMX3741 devices running Android 15 with the existing Vector guard setup. Install through Magisk while Android is running. Review the app policies before installing.

- A native foreground observer requests short Android interaction boosts when the main thread of YouTube, Facebook or Instagram spends time waiting for CPU. It checks temperature, battery level, screen state and power saver before requesting a boost.
- On devices where repeated local lookups scan a large hosts file, the helper can temporarily raise the DNS listener's scheduling minimum. The window lasts up to 30 seconds when YouTube or X comes forward. Switching away restores the prior minimum. The resolver is shared with other apps. DNS providers, hosts mappings and traffic routes stay unchanged.
- Android package list changes trigger a version check for Instagram, Threads, Messenger, Facebook Lite and CapCut. The helper batches changes and rechecks only the matching configured components. Missing components and different app IDs are skipped.
- Boot leaves refresh rate and animation preferences under Settings control. The Wi-Fi scan switch uses Android's Wi-Fi service.
- Magisk Action reports memory pressure, storage stalls, low-memory exits and helper status.

## App behavior and scope

This device profile disables five Meta analytics components and CapCut's push receiver. It restricts background execution for CapCut and the MultiApp YouTube copy on user 999. CapCut and cloned YouTube notifications may be delayed or unavailable. Review the two component lists and the background policies if your defaults differ. Telemetry job cancellation is manual and apps can reschedule work.

The native process sleeps between events. Run `su -c 'sh /data/adb/modules/lightflow/smooth.sh off'` to stop the helper and keep it off across boots. Replace `off` with `on` to restart or `status` to inspect it. This switch controls the observer, including package update monitoring. Separate boot policies remain in effect.

## Verification

Device checks covered listener restoration, foreground transitions, the timeout, component readback, and rollback. The update test used a synthetic package list. Full reboot behavior and long-term battery savings remain unverified. Controlled DNS measurements improved, while download times and frame pacing varied under load.

The ZIP contains LightFlow only. It leaves separate button, Zygisk mount and YouTube playback configuration untouched.

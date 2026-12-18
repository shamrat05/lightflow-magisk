#!/system/bin/sh

# Magisk's generic module extraction can leave files at 0644 on this ROM even
# when the ZIP contains Unix executable bits. Restore the modes required by
# the boot scripts during installation; this is reversible with the module.
if [ "${BOOTMODE:-false}" != true ]; then
  abort 'Install LightFlow from Magisk after Android and Vector are running; recovery cannot prepare the injected guard.'
fi
for required in service.sh action.sh uninstall.sh guard-policy.sh guard.apk memory-pressure-policy.sh memory-watchdog.sh codex-launcher.sh codex-policy.sh codex-user-install.sh oem-diagnostics-policy.sh radio-scan-policy.sh hosts-policy.sh bin/hosts-bind frame-watch frame-check.jar analytics.jar analytics.sh analytics-original.conf capcut-original.conf smooth.sh on-update.sh multiapp.sh health.sh telemetry.sh; do
  if [ ! -s "$MODPATH/$required" ]; then
    abort "LightFlow archive incomplete: missing $required"
  fi
done
if command -v set_perm >/dev/null 2>&1; then
  for script in "$MODPATH"/*.sh; do
    [ -f "$script" ] || continue
    set_perm "$script" 0 0 0755
  done
  set_perm "$MODPATH/module.prop" 0 0 0644
  set_perm "$MODPATH/frame-watch" 0 0 0755
  set_perm "$MODPATH/frame-check.jar" 0 0 0444
  set_perm "$MODPATH/analytics.jar" 0 0 0444
  set_perm "$MODPATH/bin" 0 0 0755
  set_perm "$MODPATH/bin/hosts-bind" 0 0 0755
  for config in "$MODPATH"/*.conf; do
    [ -f "$config" ] || continue
    set_perm "$config" 0 0 0644
  done
else
  chmod 0755 "$MODPATH"/*.sh 2>/dev/null || true
  chmod 0644 "$MODPATH/module.prop" "$MODPATH"/*.conf 2>/dev/null || true
  chmod 0444 "$MODPATH/analytics.jar" "$MODPATH/frame-check.jar" || abort 'Read-only DEX permissions failed.'
  chmod 0755 "$MODPATH/frame-watch" "$MODPATH/bin" "$MODPATH/bin/hosts-bind" || abort 'Native hosts helper permissions failed.'
fi

# Prepare the APK before the reboot that loads it into system_server.
if ! sh "$MODPATH/guard-policy.sh" prepare; then
  abort 'Guard preparation failed. A verified helper APK may already be installed; Android data was preserved. Fix the reported PM/Vector error and retry.'
fi

# Prepare the optional known Termux wrapper while Android is interactive.
# Unknown or edited launchers retain the installer's existing hash protections.
if ! /system/bin/timeout -k 2 20 sh "$MODPATH/codex-launcher.sh"; then
  ui_print 'Codex launch helper preparation failed; existing launcher preserved. System guard preparation succeeded.'
fi

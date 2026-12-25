# Root Hosts Blocker Companion

This small offline tool makes documented DNS exceptions in an existing, lawfully
obtained hosts list without rewriting the rest of the list. It contains no hosts
blocklist, Android module ZIP, remote updater, runtime hook, mount operation,
app exclusion, or security bypass. It is **not flashable in Magisk**.

## Prepare and verify a corrected copy

1. Back up your existing Root Hosts Blocker module and its source hosts file
   before updating. Use a copy of that source on a computer with Python 3.9+
   (never edit a live mounted hosts file). Keep the backup and its checksum.
   Use the original module's own supported installation/update mechanism to
   apply a corrected list.
2. Create an allowlist text file containing one exact DNS hostname per line.
   Blank lines and comments beginning with # are accepted. No wildcard,
   suffix-wide or app-wide exemption. The optional example here contains four
   concrete service endpoints that had unintentionally resolved to 0.0.0.0
   during normal application startup. Review it before use: allowing telemetry
   means it may transmit analytics.
3. Run:

       python3 hosts_allowlist.py original-hosts --allowlist allowlist.example.txt --output corrected-hosts
       python3 hosts_allowlist.py original-hosts --allowlist allowlist.example.txt --verify corrected-hosts

   Both commands report source and expected output SHA-256 and removed mapping
   counts. Input stays unchanged. An existing output is refused. Only exact
   matching aliases on zero/loopback sink addresses are removed, including
   compact multi-alias lines. Ordinary nonzero IP mappings remain; unaffected
   lines are retained byte-for-byte. A zero count indicates no matching blocked
   mapping was present, not proof of network accessibility.
4. Review the corrected file and checksum, then import it through the owner
   module's supported installation process. Keep a known-good original module
   and this allowlist outside the module directory so an updater can't replace
   your recovery copy. Re-run this preparation after an update if necessary.

## One authoritative source

LightFlow's hosts optimization compacts Root Hosts Blocker's existing source
but does not own its DNS blocking policy. It keeps every ordered mapping.
If a second Systemless Hosts module was independently verified to contain only
an equivalent duplicate list, disable it in Magisk and reboot. Verify the
intended ad-block source and legitimate DNS resolution before using Magisk's
normal Remove action on the duplicate; removal completes on the next reboot.
Do not remove a different list whose mappings or ownership are unknown. Leave
LightFlow compaction unchanged. Do not place two competing hosts modules into
the same installation.

## Rollback and scope

If a corrected list causes a problem, restore the original backed-up source
using the module owner's normal update/install route, then reboot and verify the
active list. Restore a disabled duplicate only if that was your prior decision.
For updates, preserve this example separately; the companion intentionally
does not automatically reapply rules at boot.

On the audited device the four observed blocked mappings were removed;
after reboot all four names resolved publicly and the application UI rendered.
That confirms ordinary connectivity and initial rendering only, not
authentication, account eligibility, session persistence, application security,
or future feature access. No other application/security settings need be altered
by this tool.

Run the tests from the companion directory:

    python3 -m unittest -v test_hosts_allowlist.py

#!/usr/bin/env python3
"""Prepare or verify a new, offline hosts copy with exact global DNS exceptions.

Never mounts, writes an existing file, changes a device security setting,
or touches a running Android installation.
"""
import argparse
import hashlib
import ipaddress
import os
from pathlib import Path
import re
import sys

LABEL = re.compile(rb"[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?")
# Match only the known ad-blocking sink addresses, not ordinary IP overrides.
SINKS = {ipaddress.ip_address(s) for s in ("0.0.0.0", "127.0.0.1", "::", "::1")}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def normalize_name(name):
    return name.lower().removesuffix(b".")


def load_allowlist(data):
    names = set()
    for line_no, line in enumerate(data.splitlines(), 1):
        name = normalize_name(line.split(b"#", 1)[0].strip())
        if not name:
            continue
        labels = name.split(b".")
        if (len(name) > 253 or len(labels) < 2 or
                any(not LABEL.fullmatch(label) for label in labels) or
                all(label.isdigit() for label in labels) or
                labels[-1] in (b"localhost", b"local", b"localdomain")):
            raise ValueError(f"invalid exact public DNS name on allowlist line {line_no}")
        names.add(name)
    if not names:
        raise ValueError("allowlist is empty")
    return names


def filter_hosts(source, allow):
    # Input and output remain bytes, including original encoding/newlines.
    counts = dict.fromkeys(allow, 0)
    output = []
    for line in source.splitlines(keepends=True):
        body = line.rstrip(b"\r\n")
        ending = line[len(body):]
        records, sep, comment = body.partition(b"#")
        tokens = list(re.finditer(rb"\S+", records))
        if len(tokens) < 2:
            output.append(line)
            continue
        try:
            address = ipaddress.ip_address(tokens[0].group().decode("ascii"))
        except (ValueError, UnicodeDecodeError):
            output.append(line)
            continue
        if address not in SINKS:
            output.append(line)
            continue
        removed = [i for i in range(1, len(tokens))
                   if normalize_name(tokens[i].group()) in allow]
        if not removed:
            output.append(line)
            continue
        for i in removed:
            counts[normalize_name(tokens[i].group())] += 1
        if len(removed) == len(tokens) - 1:
            # Preserve inline annotations as standalone comments.
            if sep:
                output.append(records[:tokens[0].start()] + sep + comment + ending)
            continue
        # Delete exactly the matching name and its preceding separator.
        # All untouched aliases, whitespace, order and trailing comments remain.
        for i in reversed(removed):
            start, end = tokens[i - 1].end(), tokens[i].end()
            records = records[:start] + records[end:]
        output.append(records + sep + comment + ending)
    return b"".join(output), counts


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="offline copy of the user's hosts source")
    parser.add_argument("--allowlist", type=Path, required=True, help="exact DNS names, one per line")
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--output", type=Path, help="new offline file; existing paths are refused")
    mode.add_argument("--verify", type=Path, help="check an existing candidate without writing")
    args = parser.parse_args(argv)
    try:
        if args.output and args.output.resolve() in (args.source.resolve(), args.allowlist.resolve()):
            raise ValueError("output must be a new path separate from the input files")
        source = args.source.read_bytes()
        allow = load_allowlist(args.allowlist.read_bytes())
        corrected, counts = filter_hosts(source, allow)
        if args.verify:
            if args.verify.read_bytes() != corrected:
                raise ValueError("candidate does not match the exact expected transformation")
        else:
            # Exclusive creation refuses overwriting and existing symlinks/race targets.
            with args.output.open("xb") as file:
                file.write(corrected)
                file.flush()
                os.fsync(file.fileno())
        print(f"Source SHA-256: {digest(source)}")
        print(f"Expected output SHA-256: {digest(corrected)}")
        for domain in sorted(counts):
            print(f"{domain.decode('ascii')}: {counts[domain]} blocked mapping(s) removed")
        print("Verified" if args.verify else "Prepared new offline file")
        return 0
    except (OSError, ValueError) as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())

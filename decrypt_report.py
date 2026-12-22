#!/usr/bin/env python3
"""
Decrypt a RolsTracker encrypted diagnostic report ZIP (created by [L] button).

Usage:
    python decrypt_report.py RolsTracker_Report_2026-12-20_22-55-00.zip
"""

import hashlib
import json
import os
import sys
import zipfile
from pathlib import Path


def get_report_secret(cli_key: str | None = None) -> bytes:
    key = cli_key or os.environ.get("ROLSTRACKER_REPORT_KEY", "")
    if not key:
        raise SystemExit(
            "Missing report key. Set ROLSTRACKER_REPORT_KEY env var or pass --key <secret>."
        )
    return key.encode("utf-8")


def decrypt_rtenc(blob: bytes, secret: bytes) -> str:
    if len(blob) < 22 or blob[:6] != b"RTLOG1":
        raise ValueError("Invalid report.rtenc header")
    nonce = blob[6:22]
    ciphertext = blob[22:]

    out = bytearray()
    counter = 0
    pos = 0
    while pos < len(ciphertext):
        seed = secret + nonce + counter.to_bytes(4, "big")
        ks = hashlib.sha256(seed).digest()
        chunk = ciphertext[pos : pos + 32]
        out.extend(b ^ k for b, k in zip(chunk, ks))
        pos += 32
        counter += 1
    return out.decode("utf-8", errors="replace")


def main():
    args = sys.argv[1:]
    cli_key = None
    if "--key" in args:
        idx = args.index("--key")
        if idx + 1 >= len(args):
            print("Usage: python decrypt_report.py <RolsTracker_Report_*.zip> [--key <secret>]")
            sys.exit(1)
        cli_key = args[idx + 1]
        del args[idx : idx + 2]

    if len(args) < 1:
        print("Usage: python decrypt_report.py <RolsTracker_Report_*.zip> [--key <secret>]")
        sys.exit(1)

    secret = get_report_secret(cli_key)
    zip_path = Path(args[0])
    with zipfile.ZipFile(zip_path, "r") as zf:
        manifest = json.loads(zf.read("manifest.json").decode("utf-8"))
        enc = zf.read("report.rtenc")

    print("=== MANIFEST ===")
    print(json.dumps(manifest, ensure_ascii=False, indent=2))

    plain = decrypt_rtenc(enc, secret)
    out_file = zip_path.with_suffix(".decrypted.json")
    out_file.write_text(plain, encoding="utf-8")
    print(f"\nDecrypted saved to: {out_file}")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""
Decrypt a RolsTracker encrypted diagnostic report ZIP (created by [L] button).

Usage:
    python decrypt_report.py RolsTracker_Report_2026-12-20_22-55-00.zip
"""

import hashlib
import json
import sys
import zipfile
from pathlib import Path

REPORT_SECRET = b"RolsTrackerReportKey_v360_2026_Secure"


def decrypt_rtenc(blob: bytes) -> str:
    if len(blob) < 22 or blob[:6] != b"RTLOG1":
        raise ValueError("Invalid report.rtenc header")
    nonce = blob[6:22]
    ciphertext = blob[22:]

    out = bytearray()
    counter = 0
    pos = 0
    while pos < len(ciphertext):
        seed = REPORT_SECRET + nonce + counter.to_bytes(4, "big")
        ks = hashlib.sha256(seed).digest()
        chunk = ciphertext[pos : pos + 32]
        out.extend(b ^ k for b, k in zip(chunk, ks))
        pos += 32
        counter += 1
    return out.decode("utf-8", errors="replace")


def main():
    if len(sys.argv) < 2:
        print("Usage: python decrypt_report.py <RolsTracker_Report_*.zip>")
        sys.exit(1)

    zip_path = Path(sys.argv[1])
    with zipfile.ZipFile(zip_path, "r") as zf:
        manifest = json.loads(zf.read("manifest.json").decode("utf-8"))
        enc = zf.read("report.rtenc")

    print("=== MANIFEST ===")
    print(json.dumps(manifest, ensure_ascii=False, indent=2))

    plain = decrypt_rtenc(enc)
    out_file = zip_path.with_suffix(".decrypted.json")
    out_file.write_text(plain, encoding="utf-8")
    print(f"\nDecrypted saved to: {out_file}")


if __name__ == "__main__":
    main()

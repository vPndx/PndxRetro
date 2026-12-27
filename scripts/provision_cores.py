#!/usr/bin/env python3
"""
Provision official open-source Libretro cores for PNDX RETRO across all 19 systems.
Downloads binaries from https://buildbot.libretro.com/nightly/ without committing binaries to Git.
"""

import argparse
import json
import os
import sys
import urllib.error
import urllib.request
import zipfile
from pathlib import Path

CORES = [
    ("fceumm", "FCEUmm (NES)", ["nes"]),
    ("snes9x", "Snes9x (SNES)", ["snes"]),
    ("gambatte", "Gambatte (GB / GBC)", ["gb", "gbc"]),
    ("mgba", "mGBA (GBA)", ["gba"]),
    ("genesis_plus_gx", "Genesis Plus GX (SMS / Mega Drive)", ["sms", "megadrive"]),
    ("mupen64plus_next", "Mupen64Plus-Next (N64)", ["n64"]),
    ("pcsx_rearmed", "PCSX-ReARMed (PlayStation 1)", ["ps1"]),
    ("pcsx2", "PCSX2 (PlayStation 2)", ["ps2"]),
    ("flycast", "Flycast (Dreamcast)", ["dreamcast"]),
    ("dolphin", "Dolphin (GameCube / Wii)", ["gamecube", "wii"]),
    ("mame2003_plus", "MAME 2003-Plus (Arcade)", ["mame"]),
    ("fbneo", "FinalBurn Neo (Arcade)", ["fbneo"]),
    ("dosbox_pure", "DOSBox Pure (MS-DOS)", ["dos"]),
    ("scummvm", "ScummVM", ["scummvm"]),
    ("vice_x64", "VICE x64 (Commodore 64)", ["c64"]),
    ("puae", "PUAE (Commodore Amiga)", ["amiga"]),
]

TARGETS = {
    "macos-arm64": ("https://buildbot.libretro.com/nightly/apple/osx/arm64/latest", ".dylib"),
    "macos-x86_64": ("https://buildbot.libretro.com/nightly/apple/osx/x86_64/latest", ".dylib"),
    "linux-x86_64": ("https://buildbot.libretro.com/nightly/linux/x86_64/latest", ".so"),
    "windows-x86_64": ("https://buildbot.libretro.com/nightly/windows/x86_64", ".dll"),
}


def download_core(core_id: str, base_url: str, ext: str, out_dir: Path, force: bool) -> dict:
    filename = f"{core_id}_libretro{ext}"
    target_path = out_dir / filename
    if target_path.exists() and target_path.stat().st_size > 0 and not force:
        return {"coreId": core_id, "file": filename, "status": "already_present", "sizeBytes": target_path.stat().st_size}

    url = f"{base_url}/{filename}.zip"
    zip_path = out_dir / f"{filename}.zip"
    req = urllib.request.Request(url, headers={"User-Agent": "PndxRetro-Provisioner/0.2"})

    try:
        with urllib.request.urlopen(req, timeout=120) as resp, open(zip_path, "wb") as f:
            while True:
                chunk = resp.read(65536)
                if not chunk:
                    break
                f.write(chunk)

        with zipfile.ZipFile(zip_path, "r") as zf:
            zf.extractall(out_dir)

        if not target_path.exists() or target_path.stat().st_size == 0:
            return {"coreId": core_id, "file": filename, "status": "missing_after_extract", "url": url}

        return {"coreId": core_id, "file": filename, "status": "installed", "sizeBytes": target_path.stat().st_size}
    except (urllib.error.URLError, zipfile.BadZipFile, OSError) as exc:
        return {"coreId": core_id, "file": filename, "status": "failed", "error": str(exc), "url": url}
    finally:
        if zip_path.exists():
            zip_path.unlink()


def main() -> int:
    parser = argparse.ArgumentParser(description="Provision 16 official Libretro cores for PNDX RETRO.")
    parser.add_argument("--target", required=True, choices=sorted(TARGETS.keys()))
    parser.add_argument("--output", required=True, help="Destination cores directory")
    parser.add_argument("--force", action="store_true", help="Re-download existing cores")
    args = parser.parse_args()

    base_url, ext = TARGETS[args.target]
    out_dir = Path(args.output).expanduser().resolve()
    out_dir.mkdir(parents=True, exist_ok=True)

    results = []
    ok_count = 0
    for core_id, label, systems in CORES:
        print(f"-> {label} ({core_id})...", flush=True)
        res = download_core(core_id, base_url, ext, out_dir, args.force)
        res["systems"] = systems
        results.append(res)
        if res["status"] in ("installed", "already_present"):
            ok_count += 1
            print(f"   OK [{res['status']}] {res['file']} ({res['sizeBytes'] // 1024} Ko)")
        else:
            print(f"   ECHEC [{res['status']}]: {res.get('error', '')}", file=sys.stderr)

    manifest = {
        "target": args.target,
        "totalRequested": len(CORES),
        "totalReady": ok_count,
        "cores": results,
    }
    (out_dir / "cores-manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"\nResume: {ok_count}/{len(CORES)} cores prets dans {out_dir}")
    return 0 if ok_count > 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())

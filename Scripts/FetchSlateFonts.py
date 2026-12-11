#!/usr/bin/env python3
"""Fetch pinned OFL font files for the host acceptance suite and Android assets."""
from pathlib import Path
from urllib.request import urlopen
from urllib.parse import quote
import hashlib
import json

ROOT = Path(__file__).resolve().parents[1]
REVISION = "97b86ff6f36da243cc5de16185f9e82eebec2970"
FONTS = {
    "Inter": ("inter", "Inter[opsz,wght].ttf"),
    "NotoSansSC": ("notosanssc", "NotoSansSC[wght].ttf"),
    "NotoSansArabic": ("notosansarabic", "NotoSansArabic[wdth,wght].ttf"),
    "NotoSansDevanagari": ("notosansdevanagari", "NotoSansDevanagari[wdth,wght].ttf"),
}


def main():
    dest = ROOT / "Engine/Content/Slate/Fonts"
    dest.mkdir(parents=True, exist_ok=True)
    manifest = {"revision": REVISION, "files": {}}
    for name, (folder, filename) in FONTS.items():
        for source, target in ((filename, name + ".ttf"), ("OFL.txt", name + "-OFL.txt")):
            url = f"https://raw.githubusercontent.com/google/fonts/{REVISION}/ofl/{folder}/{quote(source)}"
            data = urlopen(url, timeout=90).read()
            if not data or len(data) > 32 * 1024 * 1024:
                raise RuntimeError("Invalid font download: " + name)
            (dest / target).write_bytes(data)
            manifest["files"][target] = hashlib.sha256(data).hexdigest()
            print(target, len(data), manifest["files"][target])
    (dest / "Manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Converts compiled SPIR-V binaries into a C++20 header with uint32 word arrays."""

import argparse
import os
import struct
import sys

SPIRV_MAGIC = 0x07230203


def read_spirv_words(path: str) -> list[int]:
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < 20 or len(data) % 4 != 0:
        raise ValueError(f"Invalid SPIR-V size ({len(data)} bytes) in {path}")
    words = list(struct.unpack(f"<{len(data) // 4}I", data))
    if words[0] != SPIRV_MAGIC:
        raise ValueError(f"Invalid SPIR-V magic 0x{words[0]:08x} in {path}")
    return words


def format_array(name: str, words: list[int]) -> str:
    lines = [f"inline constexpr uint32 {name}[] = {{"]
    for i in range(0, len(words), 8):
        chunk = ", ".join(f"0x{w:08x}u" for w in words[i : i + 8])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description="Embed SPIR-V files as C++ arrays.")
    parser.add_argument("--out", required=True, help="Output header path")
    parser.add_argument("inputs", nargs="+", help="Pairs of SymbolName=PathToSpv")
    args = parser.parse_args()

    sections = [
        "// Auto-generated at build time from GLSL shaders compiled to SPIR-V.",
        "#pragma once",
        "",
        '#include "CoreTypes.h"',
        "",
    ]

    for item in args.inputs:
        if "=" not in item:
            raise ValueError(f"Expected SymbolName=Path, got {item}")
        symbol, spv_path = item.split("=", 1)
        words = read_spirv_words(spv_path)
        sections.append(format_array(symbol, words))
        sections.append("")

    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "w", encoding="utf-8") as f:
        f.write("\n".join(sections))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:
        print(f"EmbedSpirv error: {exc}", file=sys.stderr)
        sys.exit(1)

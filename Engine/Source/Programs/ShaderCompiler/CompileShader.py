#!/usr/bin/env python3
"""Build a Vulkan/GLES shader pair from one GLSL source; no runtime compilation."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys


INCLUDE = re.compile(r'^\s*#\s*include\s+"([^"\n]+)"\s*(?://.*)?$')
DEFINE = re.compile(r"^[A-Za-z_][A-Za-z_0-9]*(?:=[A-Za-z_0-9.+-]+)?$")


def preprocess(source, root, defines=()):
    root = Path(root).resolve()
    dependencies = set()
    expanded_bytes = 0

    def expand(path, stack):
        nonlocal expanded_bytes
        path = path.resolve()
        if not path.is_relative_to(root):
            raise ValueError(f"Include escapes shader root: {path}")
        if path in stack or len(stack) >= 32:
            raise ValueError(f"Cyclic or too deeply nested shader include: {path}")
        text = path.read_text(encoding="utf-8")
        expanded_bytes += len(text.encode("utf-8"))
        if expanded_bytes > 4 * 1024 * 1024:
            raise ValueError("Expanded shader exceeds 4 MiB")
        dependencies.add(path.relative_to(root).as_posix())
        lines = []
        for line in text.splitlines():
            match = INCLUDE.fullmatch(line)
            if match:
                lines.append(expand(path.parent / match[1], (*stack, path)))
            elif re.match(r"^\s*#\s*include\b", line):
                raise ValueError(f'Only quoted local includes are supported: {path}: {line}')
            elif stack and re.match(r"^\s*#\s*version\b", line):
                raise ValueError(f"Included shader must not declare #version: {path}")
            else:
                lines.append(line)
        return "\n".join(lines) + "\n"

    values = {}
    for define in defines:
        if not DEFINE.fullmatch(define):
            raise ValueError(f"Invalid shader permutation: {define}")
        name, _, value = define.partition("=")
        if name in values:
            raise ValueError(f"Duplicate shader permutation: {name}")
        values[name] = value or "1"
    text = expand(Path(source), ())
    lines = text.splitlines()
    if not lines or not re.fullmatch(r"\s*#version\s+450\s*", lines[0]):
        raise ValueError("Shader must begin with #version 450")
    declarations = [f"#define {name} {values[name]}" for name in sorted(values)]
    text = "\n".join([lines[0], *declarations, *lines[1:]]) + "\n"
    return text, sorted(dependencies)


def run(args):
    source = Path(args.source)
    text, dependencies = preprocess(source, args.root, args.define)
    output = Path(args.out)
    output.parent.mkdir(parents=True, exist_ok=True)
    # Keep extensions explicit because the preprocessed filename is not a stage suffix.
    preprocessed = Path(str(output) + ".glsl")
    preprocessed.write_text(text, encoding="utf-8")
    if "glslc" in Path(args.compiler).name:
        command = [args.compiler, "--target-env=vulkan1.1", f"-fshader-stage={args.stage}"]
    else:
        command = [args.compiler, "-V", "--target-env", "vulkan1.1", "-S", args.stage]
    subprocess.run([*command, str(preprocessed), "-o", str(output)], check=True)
    es = Path(str(output) + ".gles")
    # Push constants become a named uniform block; the future GLES RHI must bind
    # this separately from descriptor-backed UBOs. Do not silently flatten it.
    subprocess.run([args.cross, str(output), "--es", "--version", "320",
                    "--fixup-clipspace", "--glsl-emit-push-constant-as-ubo",
                    "--output", str(es)], check=True)
    reflection = subprocess.check_output([args.cross, str(output), "--reflect"], text=True)
    manifest = {
        "schema": 1,
        "stage": args.stage,
        "source": source.resolve().relative_to(Path(args.root).resolve()).as_posix(),
        "dependencies": dependencies,
        "source_sha256": hashlib.sha256(text.encode("utf-8")).hexdigest(),
        "spirv_sha256": hashlib.sha256(output.read_bytes()).hexdigest(),
        "gles_sha256": hashlib.sha256(es.read_bytes()).hexdigest(),
        "reflection": json.loads(reflection),
    }
    Path(str(output) + ".json").write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n",
                                            encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", required=True)
    parser.add_argument("--root", required=True)
    parser.add_argument("--stage", choices=("vert", "frag", "comp"), required=True)
    parser.add_argument("--define", action="append", default=[])
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--cross", required=True)
    parser.add_argument("--out", required=True)
    args = parser.parse_args()
    try:
        run(args)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"Shader compilation failed: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

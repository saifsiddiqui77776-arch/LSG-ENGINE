#!/usr/bin/env python3
"""Embed generated ES source and reflected binding names, without a runtime JSON parser."""

import argparse
import json
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", required=True)
    parser.add_argument("inputs", nargs="+")
    args = parser.parse_args()
    lines = ['#pragma once', '#include "RHIResources.h"', '']
    for item in args.inputs:
        name, path = item.split("=", 1)
        reflection = json.loads(Path(path + ".json").read_text())["reflection"]
        # JSON strings are also valid C++ string literals for generated ASCII GLSL/names.
        source = Path(path + ".gles").read_text()
        if not source.isascii():
            raise ValueError("Generated GLSL must be ASCII")
        lines.append(f'inline constexpr char {name}Source[] = {json.dumps(source)};')
        bindings = []
        for category, kind in (("ubos", "UniformBuffer"), ("textures", "CombinedImageSampler"),
                               ("ssbos", "StorageBuffer")):
            for resource in reflection.get(category, []):
                if resource.get("array"):
                    raise ValueError("Descriptor arrays are not supported by the initial GLES backend")
                bindings.append(f'    {{{json.dumps(resource["name"])}, {resource.get("set", 0)}, '
                                f'{resource["binding"]}, EDescriptorType::{kind}}},')
        if bindings:
            lines.extend([f'inline constexpr FRHIShaderResourceBinding {name}Bindings[] = {{', *bindings, '};'])
        else:
            lines.append(f'inline constexpr const FRHIShaderResourceBinding* {name}Bindings = nullptr;')
        lines.append(f'inline constexpr uint32 {name}BindingCount = {len(bindings)};')
        pushes = reflection.get("push_constants", [])
        if len(pushes) > 1:
            raise ValueError("Only one push constant block per shader is supported")
        push = json.dumps(reflection["types"][pushes[0]["type"]]["name"]) if pushes else "nullptr"
        lines.append(f'inline constexpr const char* {name}PushBlock = {push};')
    output = Path(args.out)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()

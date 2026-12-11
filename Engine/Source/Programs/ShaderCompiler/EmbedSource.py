"""Embed expanded source snapshots for the runtime compiler and diagnostic editor."""
import pathlib
import sys

out = pathlib.Path(sys.argv[1])
parts = ['#pragma once\n']
for spec in sys.argv[2:]:
    name, filename = spec.split('=', 1)
    text = pathlib.Path(filename).read_text(encoding='utf-8')
    if ')LSG_SOURCE"' in text:
        raise ValueError('source contains reserved embedding delimiter')
    parts.append(f'inline constexpr char {name}[] = R"LSG_SOURCE({text})LSG_SOURCE";\n')
out.write_text(''.join(parts), encoding='utf-8')

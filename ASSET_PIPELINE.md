# Asset Pipeline

## Status

No importer, asset database, or project format exists yet. This is the planned direction, not a supported-format claim.

## Planned content

- Content Browser with folders, thumbnails, and references.
- Import glTF, OBJ, FBX through ufbx, PNG, JPG, WAV, and OGG (roadmap Step 26).
- Renderer assets include meshes, materials, textures, and ASTC texture handling.
- Later content tools add skeletal animation, particles, landscape, and starter content.
- Starter content must be LSG-original or CC0, with source/license recorded.

## Pipeline requirements

- Validate file type, size, dimensions, and structure before processing.
- Preserve source files and report import errors rather than silently corrupting data.
- Use stable asset identifiers and versioned metadata once serialization is implemented.
- Keep import work off latency-sensitive UI/render threads where practical.
- Record every third-party library and its license/version in `THIRD_PARTY.md`.
- Never state an asset format is supported until import, save/reload, and relevant rendering paths are verified.

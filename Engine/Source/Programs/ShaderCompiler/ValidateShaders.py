#!/usr/bin/env python3
"""Validate real generated artifacts and a non-default permutation in CI."""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile


def validate(path, stage):
    subprocess.run(["spirv-val", "--target-env", "vulkan1.1", str(path)], check=True)
    subprocess.run(["glslangValidator", "-S", stage, str(path) + ".gles"], check=True)
    manifest = json.loads(Path(str(path) + ".json").read_text())
    assert manifest["stage"] == stage
    assert manifest["spirv_sha256"] == hashlib.sha256(path.read_bytes()).hexdigest()
    es = Path(str(path) + ".gles").read_bytes()
    assert manifest["gles_sha256"] == hashlib.sha256(es).hexdigest()
    assert b"#version 320 es" in es
    assert "Common/SceneUniforms.glsl" in manifest["dependencies"]
    reflection = manifest["reflection"]
    scene = next(item for item in reflection["ubos"] if item["name"] == "FSceneUniforms")
    assert scene["set"] == 0 and scene["binding"] == 0 and scene["block_size"] == 224
    if stage == "frag":
        sampler = next(item for item in reflection["textures"] if item["name"] == "AlbedoSampler")
        assert sampler["set"] == 0 and sampler["binding"] == 1
    else:
        assert len(reflection["push_constants"]) == 1
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--spv-dir", required=True)
    args = parser.parse_args()
    for stage in ("vert", "frag"):
        validate(Path(args.spv_dir) / f"LitCube.{stage}.spv", stage)
    root = Path(__file__).resolve().parents[3] / "Shaders"
    with tempfile.TemporaryDirectory() as directory:
        output = Path(directory) / "Permutation.spv"
        subprocess.run([sys.executable, str(Path(__file__).with_name("CompileShader.py")),
                        "--root", str(root), "--source", str(root / "LitCube.frag"),
                        "--stage", "frag", "--compiler", "glslangValidator",
                        "--cross", "spirv-cross", "--define", "LSG_SHADER_TEST=1",
                        "--out", str(output)], check=True)
        permutation = validate(output, "frag")
        default = json.loads((Path(args.spv_dir) / "LitCube.frag.spv.json").read_text())
        assert permutation["source_sha256"] != default["source_sha256"]
        # Exercise a real compiler diagnostic, including nonzero tool exit.
        broken_root = Path(directory) / "Broken"
        broken_root.mkdir()
        (broken_root / "Broken.frag").write_text("#version 450\n#error deliberate compile failure\n")
        result = subprocess.run([sys.executable, str(Path(__file__).with_name("CompileShader.py")),
                                 "--root", str(broken_root), "--source", str(broken_root / "Broken.frag"),
                                 "--stage", "frag", "--compiler", "glslangValidator", "--cross", "spirv-cross",
                                 "--out", str(broken_root / "Broken.spv")], capture_output=True, text=True)
        assert result.returncode != 0 and "Shader compilation failed" in result.stderr
        assert not (broken_root / "Broken.spv.json").exists()
    print("Shared shader pipeline: SPIR-V, GLES, reflection, permutation and failure checks passed")


if __name__ == "__main__":
    main()

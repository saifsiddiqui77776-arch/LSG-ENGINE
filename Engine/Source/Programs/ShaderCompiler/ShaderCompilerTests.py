#!/usr/bin/env python3
"""Preprocessor regressions; real toolchain validation runs in GitHub Actions."""

from pathlib import Path
import tempfile
import unittest

from CompileShader import preprocess


class ShaderCompilerTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.source = self.root / "Main.vert"
        self.source.write_text('#version 450\n#include "Common.glsl"\nvoid main() {}\n')
        (self.root / "Common.glsl").write_text("const float Value = 1.0;\n")

    def test_nested_include_and_permutation_order(self):
        (self.root / "Common.glsl").write_text('#include "Leaf.glsl"\n')
        (self.root / "Leaf.glsl").write_text("const float Value = 2.0;\n")
        text, dependencies = preprocess(self.source, self.root, ["Z=2", "A"])
        self.assertTrue(text.startswith("#version 450\n#define A 1\n#define Z 2\n"))
        self.assertIn("Value = 2.0", text)
        self.assertEqual(dependencies, ["Common.glsl", "Leaf.glsl", "Main.vert"])
        self.assertEqual((text, dependencies), preprocess(self.source, self.root, ["A", "Z=2"]))

    def test_include_cycle(self):
        (self.root / "Common.glsl").write_text('#include "Main.vert"\n')
        with self.assertRaisesRegex(ValueError, "Cyclic"):
            preprocess(self.source, self.root)

    def test_parent_escape_and_symlink_escape(self):
        self.source.write_text('#version 450\n#include "../Outside.glsl"\n')
        with self.assertRaisesRegex(ValueError, "escapes"):
            preprocess(self.source, self.root)
        (self.root / "Outside.glsl").symlink_to(self.root.parent / "Outside.glsl")
        self.source.write_text('#version 450\n#include "Outside.glsl"\n')
        with self.assertRaisesRegex(ValueError, "escapes"):
            preprocess(self.source, self.root)

    def test_bad_permutations(self):
        for defines in (["X", "X=2"], ["X=1\n#error injected"], ["1X"], ["X="]):
            with self.subTest(defines=defines), self.assertRaises(ValueError):
                preprocess(self.source, self.root, defines)

    def test_include_version_and_missing_include(self):
        (self.root / "Common.glsl").write_text("#version 450\n")
        with self.assertRaisesRegex(ValueError, "must not declare"):
            preprocess(self.source, self.root)
        (self.root / "Common.glsl").unlink()
        with self.assertRaises(OSError):
            preprocess(self.source, self.root)

    def test_expansion_budget(self):
        (self.root / "Common.glsl").write_text(" " * (4 * 1024 * 1024))
        with self.assertRaisesRegex(ValueError, "4 MiB"):
            preprocess(self.source, self.root)


if __name__ == "__main__":
    unittest.main()

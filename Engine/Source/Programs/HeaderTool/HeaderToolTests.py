"""Scanner diagnostics and safe metadata generation; no C++ build required."""
import tempfile
import unittest
from pathlib import Path

from HeaderTool import Scanner, generate


class MetadataTests(unittest.TestCase):
    def scan(self, arguments):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'Input.h'
            path.write_text('LSTRUCT() struct FInput { LPROPERTY(' + arguments + ') int32 Value; };')
            return list(Scanner(path).types())

    def test_metadata_and_flags(self):
        body = self.scan('EditAnywhere, Category="Gameplay", Tooltip="Say \\"hi\\"", ClampMin="-2.5"')[0][-1]
        self.assertIn('LSG::Reflection::SetMeta(Property, "Category", "Gameplay");', body)
        self.assertIn('auto* Property = LSG_ADD_PROPERTY(Value, EPropertyFlags::EditAnywhere);', body)

    def test_rejects_ambiguous_or_unsafe_arguments(self):
        for arguments in ['Unknown', 'Category=123', 'Category="x", Category="y"',
                          'EditAnywhere, EditAnywhere', 'Tooltip="\\x22"', 'Category="x",',
                          'Category="x" "y"', 'ClampMin=-1', 'meta=(Category="x")']:
            with self.subTest(arguments=arguments), self.assertRaises(ValueError):
                self.scan(arguments)

    def test_generation_is_repeatable_and_preserves_unicode(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            path = root / 'Input.h'
            path.write_text('LSTRUCT() struct FInput { LPROPERTY(DisplayName="गति") float Speed; };', encoding='utf-8')
            generate('Fixture', [path], root / 'out')
            first = (root / 'out/Fixture.generated.cpp').read_bytes()
            generate('Fixture', [path], root / 'out')
            self.assertEqual(first, (root / 'out/Fixture.generated.cpp').read_bytes())
            self.assertIn('गति', first.decode('utf-8'))


if __name__ == '__main__':
    unittest.main()

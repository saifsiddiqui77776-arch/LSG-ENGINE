"""Generate one reflection header and registration unit per module (see README.md)."""
import argparse
import re
from pathlib import Path


IDENT = r'[A-Za-z_]\w*'
TOKEN = re.compile(r'''//[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|\w+|::|[^\s]''')
MARKERS = {'LCLASS', 'LSTRUCT', 'LENUM', 'LPROPERTY', 'LFUNCTION'}
FLAGS = set('EditAnywhere VisibleAnywhere BlueprintReadWrite BlueprintReadOnly Transient SaveGame Config AdvancedDisplay'.split())
METADATA = {'Category', 'DisplayName', 'Tooltip', 'ClampMin', 'ClampMax'}


class Scanner:
    def __init__(self, path):
        self.path = path
        self.text = path.read_text(encoding='utf-8')
        self.tokens = [m for m in TOKEN.finditer(self.text) if not m[0].startswith(('//', '/*'))]
        self.i = 0
        for index, token in enumerate(self.tokens[:-1]):
            if token[0] == '#' and self.tokens[index + 1][0] in ('if', 'ifdef', 'ifndef'):
                self.i = index
                self.fail('conditional compilation is unsupported in reflected inputs; use #pragma once')

    def peek(self):
        return self.tokens[self.i][0] if self.i < len(self.tokens) else ''

    def fail(self, message):
        offset = self.tokens[self.i].start() if self.peek() else len(self.text)
        line = self.text.count('\n', 0, offset) + 1
        raise ValueError(f'{self.path}:{line}: {message}')

    def take(self, expected=None):
        token = self.peek()
        if not token or (expected and token != expected):
            self.fail(f'expected {expected or "token"}, found {token or "end of file"}')
        self.i += 1
        return token

    def ident(self):
        if not re.fullmatch(IDENT, self.peek()):
            self.fail('expected identifier')
        return self.take()

    def arguments(self, allowed):
        self.take('(')
        args = []
        while self.peek() != ')':
            if self.peek() not in allowed:
                self.fail('unsupported annotation argument')
            args.append(self.take())
            if self.peek() != ')':
                self.take(',')
        self.take(')')
        return args

    def group(self):
        opening = self.take()
        closing = {'(': ')', '{': '}', '[': ']'}[opening]
        while self.peek() != closing:
            if self.peek() in MARKERS:
                self.fail('annotation in unsupported nested scope')
            if self.peek() in ('(', '{', '['):
                self.group()
            else:
                self.take()
        self.take(closing)

    def property_arguments(self):
        self.take('(')
        flags, metadata, seen = [], [], set()
        while self.peek() != ')':
            key = self.take()
            if key in seen:
                self.fail('duplicate property argument')
            seen.add(key)
            if key in FLAGS:
                flags.append(key)
            elif key in METADATA:
                self.take('=')
                value = self.take()
                if not re.fullmatch(r'"(?:[^"\\\n]|\\["\\nrt])*"', value):
                    self.fail('metadata requires a quoted string with supported C++ escapes')
                metadata.append((key, value))
            else:
                self.fail('unsupported property argument')
            if self.peek() != ')':
                self.take(',')
                if self.peek() == ')':
                    self.fail('trailing property argument comma')
        self.take(')')
        return flags, metadata

    def members(self, kind):
        lines = []
        while self.peek() != '}':
            marker = self.peek()
            if marker not in MARKERS:
                if marker in ('{', '(', '['):
                    self.group()
                else:
                    self.take()
                continue
            self.take()
            if marker == 'LFUNCTION' and kind == 'class':
                self.arguments(set())
                name = self.ident()
                while self.peek() != '(':
                    if self.peek() in (';', '{', '}'):
                        self.fail('expected member function')
                    name = self.take()
                if not re.fullmatch(IDENT, name):
                    self.fail('expected a named function')
                lines.append(f'Owner.AddFunctionName(LName("{name}"));')
            elif marker == 'LPROPERTY':
                flags, metadata = self.property_arguments()
                declaration = []
                while self.peek() not in ('=', '{', ';'):
                    if not re.fullmatch(IDENT + r'|::|[<>*]', self.peek()):
                        self.fail('expected a single data member')
                    declaration.append(self.take())
                if len(declaration) < 2 or not re.fullmatch(IDENT, declaration[-1]):
                    self.fail('missing member name or type')
                name = declaration[-1]
                value = ' | '.join('EPropertyFlags::' + f for f in flags or ['None'])
                lines.append('{')
                lines.append(f'auto* Property = LSG_ADD_PROPERTY({name}, {value});')
                lines.append('check(Property != nullptr);')
                for key, text in metadata:
                    lines.append(f'LSG::Reflection::SetMeta(Property, "{key}", {text});')
                lines.append('}')
                while self.peek() != ';':
                    if self.peek() in ('{', '(', '['):
                        self.group()
                    elif self.peek() in (',', '}'):
                        self.fail('expected one member per annotation')
                    else:
                        self.take()
                self.take(';')
            else:
                self.fail(f'{marker} is not valid in this scope')
        return lines

    def types(self):
        while self.peek():
            marker = self.peek()
            if marker not in MARKERS:
                if marker == '{':
                    self.group()
                else:
                    self.take()
                continue
            self.take()
            kind = {'LCLASS': 'class', 'LSTRUCT': 'struct', 'LENUM': 'enum'}.get(marker)
            if not kind:
                self.fail('member annotation outside reflected type')
            flags = self.arguments({'Flags'} if kind == 'enum' else set())
            self.take(kind)
            if kind == 'enum':
                self.take('class')
            name = self.ident()
            base = 'int'
            if self.peek() == 'final':
                self.take()
            if kind == 'class':
                self.take(':')
                self.take('public')
                base = self.ident()
            elif kind == 'enum' and self.peek() == ':':
                self.take()
                base = self.ident()
            self.take('{')
            if kind == 'enum':
                entries = []
                while self.peek() != '}':
                    entries.append(self.ident())
                    if self.peek() == '=':
                        while self.peek() not in (',', '}'):
                            self.take()
                    if self.peek() != '}':
                        self.take(',')
                body = [f'LSG_ENUM_ENTRY({name}, {entry})' for entry in entries]
            else:
                body = self.members(kind)
            self.take('}')
            self.take(';')
            yield kind, name, base, flags, body


def generate(module, paths, output):
    if not re.fullmatch(IDENT, module):
        raise ValueError('module must be a C++ identifier')
    if len({path.name for path in paths}) != len(paths):
        raise ValueError('each input header must have a unique basename')
    header = ['#pragma once', '#include "Reflection/ReflectionMacros.h"']
    source = [f'#include "{module}.generated.h"']
    registrations = []
    seen = set()
    for path in paths:
        source.append(f'#include "{path.name}"')
    for path in paths:
        for kind, name, base, flags, body in Scanner(path).types():
            if name.lower() in seen:
                raise ValueError(f'{path}: duplicate reflected name {name}')
            seen.add(name.lower())
            if kind == 'enum':
                header.extend([f'enum class {name} : {base};', f'template <> const LEnum* StaticEnum<{name}>();'])
                call = f'StaticEnum<{name}>()'
                source.extend([f'template <> const LEnum* {call} {{',
                               f'    static const auto* Type = LSG::Reflection::RegisterNativeEnum("{name}",',
                               '        ' + ('true' if flags else 'false') + ', {' + ', '.join(body) + '});',
                               '    return Type;', '}'])
            else:
                suffix = '_STRUCT' if kind == 'struct' else ''
                args = name if suffix else f'{name}, {base}'
                header.append(f'#define {name}_GENERATED_BODY() LSG_DECLARE_{kind.upper()}({args})')
                source.append(f'LSG_BEGIN_REFLECT{suffix}({name})')
                source.extend('    ' + line for line in body)
                source.extend([f'LSG_END_REFLECT{suffix}()', f'LSG_IMPLEMENT_{kind.upper()}({name})'])
                call = f'{name}::Static{kind.title()}()'
            registrations.append(f'    (void){call};')
    function = f'void Register{module}Reflection()'
    header.append(function + ';')
    source.extend([function + ' {', *registrations, '}'])
    output.mkdir(parents=True, exist_ok=True)
    for extension, lines in [('h', header), ('cpp', source)]:
        (output / f'{module}.generated.{extension}').write_text('\n'.join(lines) + '\n', encoding='utf-8')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--module', required=True)
    parser.add_argument('--out', required=True, type=Path)
    parser.add_argument('headers', nargs='+', type=Path)
    args = parser.parse_args()
    try:
        generate(args.module, args.headers, args.out)
    except (OSError, ValueError) as error:
        parser.exit(1, f'{error}\n')

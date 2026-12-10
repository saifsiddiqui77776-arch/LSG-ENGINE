# HeaderTool

Include `HeaderTool.cmake` and call `lsg_generate_reflection(target Module Header1.h Header2.h)` with explicit inputs. In each input include `Module.generated.h` and use `TypeName_GENERATED_BODY()` inside each marked class or struct. Call `RegisterModuleReflection()` at startup (replace `Module` with the module name); the explicit reference also pulls registration out of a static archive. CMake regenerates the header and source in the build directory when any input or the Python 3 scanner changes.

See `../../Runtime/Core/Tests/HeaderToolFixture.h` for a complete input. The scanner targets unconditional, global-scope definitions: a plain struct, a class with one public base, or a scoped enum with a single-token underlying type. Input header basenames must be unique. `LENUM(Flags)` marks a flags enum. `LPROPERTY` accepts comma-separated `EPropertyFlags` names and one data member per annotation. `LFUNCTION()` records an ordinary class member function by name; overload signatures and invocation are not generated. Use `#pragma once`; conditional compilation, raw string literals, macro-generated declarations, templates, and nested reflected types are outside the scanner grammar.

Property annotations also accept `Category`, `DisplayName`, `Tooltip`, `ClampMin` and `ClampMax`
as quoted strings, mixed with flags:

```cpp
LPROPERTY(EditAnywhere, Category="Movement", DisplayName="Speed", Tooltip="Speed in cm/s", ClampMin="0", ClampMax="600")
float Speed = 100;
```

Values support UTF-8 and the C++ escapes `\"`, `\\`, `\n`, `\r`, `\t`. Concatenated literals,
other escapes, duplicate arguments, unknown keys and unquoted values produce a scanner error.
Clamp strings remain metadata; consumers validate them with the property's clamp accessors.
Run `python3 Engine/Source/Programs/HeaderTool/HeaderToolTests.py` from the repo root to check
scanner diagnostics and generation. The Host tests workflow runs these checks too.

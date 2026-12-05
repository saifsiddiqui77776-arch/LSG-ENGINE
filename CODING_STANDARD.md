# Coding Standard
- C++20, -fno-exceptions -fno-rtti, -Wall -Wextra -Werror on first-party code
- Naming: L (reflected classes), F (structs), E (enums), I (interfaces), T (templates), S (widgets), b (bool prefix)
- Files in PascalCase, `#pragma once`
- RAII, no owning raw pointers
- UI code only on the game thread
- Errors: check(), ensure(), LOG(). No exceptions.
- Clean-room: never copy Unreal Engine code, assets, icons or fonts

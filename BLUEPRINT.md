# LSG Blueprint

## Purpose and status

Blueprint is the planned in-app visual scripting system with its own runtime VM. No graph editor, asset format, compiler, or VM exists yet.

## Planned milestones

1. Shared graph editor: typed nodes/pins, wires, pan/zoom, comments, search.
2. Blueprint assets: components, variables, functions, macros, events, save/load.
3. Graph compiler to project-owned bytecode and VM execution.
4. Node library for events, flow control, math, actors, input, spawn/destroy, cast, and timers.
5. Construction Script and Level Blueprint execution.
6. Debugging with breakpoints, live execution flow, watched values, and node-linked errors.
7. Expose CI-built C++ gameplay modules through a documented API.

## Design constraints

- Do not compile arbitrary C++ gameplay code on-device.
- Treat graph and bytecode data as untrusted input: validate types, bounds, versions, and references.
- Keep compiler diagnostics actionable and preserve source/node locations for debugging.
- Do not claim execution or persistence until backed by tests.

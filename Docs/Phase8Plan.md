# Phase 8 — LSlate core

Implement the clean-room retained UI core described in the master prompt, without
Phase 9's theme, production batcher, font shaping or Phase 10's docking system.

- `LSGSlate`: shared ownership with weak parents, game-thread checks, attributes,
  declarative builders, slots, desired-size prepass, arrangement, clipping and paint caches.
- All specified panels and controls, fixed-height virtual list/tree/tile views,
  preview/bubble input, pointer capture, focus, Tab navigation, drag/drop, commands,
  menu/toolbar builders and animation curves.
- Gallery: every specified widget, interactive examples and an expanded 5,000-row
  tree. Android uses an original bitmap/shape debug presentation adapter until Phase 9.
- CI: layout, ownership, caching, input, controls, malformed tree models,
  virtualization and host frame-budget regressions, plus existing graphics/input tests.
- Acceptance: matching green Host tests and Android APK for the implementation;
  phone gallery interaction/lifecycle and measured 60 FPS scrolling need device evidence.

Use `feature/phase-8-lslate` and a PR. Build only on GitHub Actions.

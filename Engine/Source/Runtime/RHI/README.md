# LSGRHI

Platform-agnostic Rendering Hardware Interface (`IRHIDevice`, `IRHIQueue`, `IRHICommandList`, `IRHISwapchain`),
`FRenderGraph` (topological scheduling, dead-pass culling, transient memory aliasing, automatic barriers),
and the `FLitCubeRenderer` Phase 6 verification scene.

Device-owned queues use the game thread. Retain buffers, textures, descriptors,
pipelines and render graphs until their submission fence signals. Graph aliases
share one compatible physical resource across disjoint pass lifetimes; byte
statistics estimate texel payload rather than driver allocation padding.
The cube retains separate depth/UBO/query slots for its two in-flight frames.
See [validation scope](../../../../Docs/Phase6Validation.md).

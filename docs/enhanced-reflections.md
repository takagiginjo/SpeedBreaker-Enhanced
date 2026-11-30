# Native reflection resolution: implementation notes

Baseline: SpeedBreaker 0.2.7 beta.10. No runtime changes in this commit.

## Verified paths
- `runtime/gpu/cube_aa.h`: guest face 256, pitch 280, four guest samples. Supersampling uses host factor 2; MSAA uses four host samples.
- `runtime/gpu/renderer.cpp`: target creation around line 3241, direct cube storage around 5082, texture metadata around 5129, resolve around 7720–7890. The scaled memory path explicitly excludes cube targets. Direct cube storage writes 1x guest words into per-layer R32_UINT views.
- `runtime/gpu/bloom.h`: existing bloom modes include scale, scalefull, fillscale and all; use these as baseline rather than replacing the chain.

## Proposed implementation
Keep guest face size, pitch, EDRAM addressing and writewatch semantics unchanged. Add an opt-in host-only high-resolution cube with six layers, preserving guest resolves for fallback. Identify the environment cube by actual resolve destination and texture metadata, not just dimensions. Track valid faces and invalidate on guest writes or cache eviction. Preserve format conversion, face order, image barriers and resource lifetime. Only bind the enhanced view when all required faces are valid. Do not change unrelated cubes or guest readback.

Start at 512, with 256 as unchanged default. Consider 1024 only after correctness and performance tests. Keep existing AA semantics independent of resolution. The rear-view mirror also samples this cube and must be checked.

## Acceptance
Baseline and enhanced captures of the same race and garage; all six faces, mirror, lighting and orientation correct; no validation errors; test AA off/ss/msaa; compare GPU frame time and CPU frame time; verify fallback on unsupported devices and cache invalidation. Full Windows build and game testing pending.

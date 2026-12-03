# Empires Next — isolated engine feasibility experiment

This branch is separate from the existing Godot prototype (`dev/first-skirmish`). It does not replace the game or contain a playable APK.

Upstream: https://github.com/Zaydme/openaok at commit `95cb8a059d960549a61e1e6eb0a0e0c96ebb9f6a`. The probe compiles the upstream C++ rules loader directly with our original JSON fixture. No original Age of Empires assets or extracted tables are used. No upstream code is redistributed in this branch; its MIT notice and third-party notices remain applicable to future integrations.

## Gate 1 — original rules
Run `bash experiment/run-probe.sh` on a Linux machine with git, a C++20 compiler and network access. The CI workflow runs the same test. It verifies original IDs, costs, gathering tasks, combat, population definitions, terrain restrictions and repeat-load fixed point values. This does not prove simulation or gameplay compatibility.

## Source audit
- [Rules.cpp](https://github.com/Zaydme/openaok/blob/95cb8a059d960549a61e1e6eb0a0e0c96ebb9f6a/src/core/Rules.cpp): JSON units, techs, effects, terrain and civ tables.
- [Simulation.cpp](https://github.com/Zaydme/openaok/blob/95cb8a059d960549a61e1e6eb0a0e0c96ebb9f6a/src/ecs/Simulation.cpp): procedural fallback exists, but starting villagers use legacy names VMBAS/VFBAS; replace with configurable roles.
- [GameSetup.h](https://github.com/Zaydme/openaok/blob/95cb8a059d960549a61e1e6eb0a0e0c96ebb9f6a/src/core/GameSetup.h): map sizes, 4-age assumptions, town/scout names, victory and starting economy need content abstractions.
- [main.cpp](https://github.com/Zaydme/openaok/blob/95cb8a059d960549a61e1e6eb0a0e0c96ebb9f6a/src/main.cpp): mandatory units/graphics/rules JSON; legacy DRS archives, fonts, interface and audio startup.
- [Brain.cpp](https://github.com/Zaydme/openaok/blob/95cb8a059d960549a61e1e6eb0a0e0c96ebb9f6a/src/ai/Brain.cpp): original script loading from archives; replace with original AI policy or original script provider.
- [Types.h](https://github.com/Zaydme/openaok/blob/95cb8a059d960549a61e1e6eb0a0e0c96ebb9f6a/src/core/Types.h): four stockpiles; defer new resources until core simulation succeeds. Dat resource order differs from engine enum; use conversion functions.
- [CopyActivity.java](https://github.com/Zaydme/openaok/blob/95cb8a059d960549a61e1e6eb0a0e0c96ebb9f6a/android/app/src/main/java/org/openaok/game/CopyActivity.java): replace CD folder import with validated bundled original content.
- [THIRD_PARTY_NOTICES.md](https://github.com/Zaydme/openaok/blob/95cb8a059d960549a61e1e6eb0a0e0c96ebb9f6a/THIRD_PARTY_NOTICES.md): keep required notices; remove unused legacy media/extraction code or comply with its licences.

## Subsequent gates
2. Add a strict original content schema, semantic role registry, deterministic loader, and headless two-player scenario. Use original fixture IDs, procedural map or explicit small test terrain, no DRS. Verify spawn, move, gather, build, train, fight, save/replay; reject missing IDs. Upstream test scenarios themselves rely on legacy identifiers; do not assume they pass with our pack.
3. Original strategic AI with deterministic tactical commands; test 100 seeds initially and later 1000, record failures and match statistics. Require valid economic progress and no idle/deadlocked AI.
4. Original 2D placeholder renderer and HUD, touch controls, ARM64 packaging with unique app ID. No external files, no CD prompt, offline.
5. Benchmark Android CPU, GPU, memory, heat and frame times. Only then consider additional epochs, resources and a separate 3D renderer.

Keep existing prototype unchanged. No APK until standalone simulation tests succeed.

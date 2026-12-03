# Stage 2B/C — economy and combat verification

Stage 2A passed at 0a5a11161be608157f0ab4e43a1c7951f4766fb3. Extend the same original-data, native in-memory scenario with independently reported gates. One C++ compile, no Android builds. Each gate repeats the world with seed 42 and compares digests.

- Gate 1 preserves the passing spawn, move and citizen training checks.
- Gate 2 exercises two workers concurrently, resource depletion and partial deposit, wood conservation, economic ownership, invalid and unaffordable build rejection, real foundations, shared construction and population capacity.
- Gate 3 adds lodge construction, military production costs, invalid attack rejection, actual melee combat, building destruction and conquest victory.
- The berry node is deliberately reduced to 12 units for a bounded depletion test. Original fixture balancing is provisional. The generated fixture explicitly sets citizen building roles, armour defaults and rotation; no original game assets are used. Both seats are manually commanded by the test, not AI.

These gates are pending CI verification. AI must wait for confirmed economic and combat results; next implement a deterministic policy using the same command queue, with separate economic and military decisions, then a seeded match runner. Do not confuse deterministic repeat runs with cross-device verification.

# Empires — Android RTS, v0.0.1

Original offline PC-style RTS for landscape phones. Godot 4.4.1, GDScript, GL Compatibility renderer. The 64x64 River Valley map is deterministic and has two crossings. One human civilization versus an AI using the same economy and commands.

## Current slice
Five citizens and a town per side; food, wood, stone and gold; individual/group orders; gathering and return to town; houses, barracks, farms and towers; training citizens, warriors and archers; Stone-to-Bronze advancement; attack orders; tower defence; victory by destroying the enemy town; pause, 2x speed and local save/load. Basic original vector graphics, top-down with stylized depth. Not yet production art or full 3D.

## Controls
Tap a friendly unit; tap an empty tile to move, a resource to gather, or enemy to attack. Drag to pan; pinch or buttons to zoom. Group toggles multi-selection, Workers/Army select all matching units. Select a citizen then choose a building and tap an empty tile. Tap an unfinished friendly building to resume construction. A barracks trains warriors/archers. Bronze requires 250 food and 100 gold; archers and towers require Bronze. Save/Load are local. New resets immediately.

## Development gates
Run Godot headless import, simulation smoke tests and a scene startup smoke check before exporting a test APK. Check Actions artifacts for the debug APK only after a green run. Test touch, safe areas, performance and actual skirmish play on a Galaxy S23 Ultra before promoting. Never claim an APK is verified until the workflow and device test pass.

## Known limitations
No fog of war, minimap, formations, dynamic unit collision/avoidance, attack-move, idle military auto-defence, full AI defensive strategy, research tree or polished art/audio. Building footprints are one tile; units can overlap; fixed map only; AI targets town with waves and does not strategically respond to threats. No online play. Save data is versioned but migration/corruption handling is preliminary. UI and balance need device playtesting. Debug builds may require uninstalling the prior APK if signing keys differ; do not use debug builds for store distribution.

## Next
Resolve CI and device blockers first. Add spatial occupancy/formation movement and attack-move, fog/minimap, improved AI, asset pipeline, data-driven unit/age definitions and additional automated tests. Keep simulation separate from rendering. Expand map and age count only after stable 50-unit-per-team tests. Original assets only; no proprietary Empire Earth assets.

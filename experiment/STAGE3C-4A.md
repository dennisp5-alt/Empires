# Stage 3C / 4A

Verified Stage 3B (run 47244507478): 66 wins, 34 timeouts, zero progression failures; baseline 0 wins/100 timeouts. Both profiles demonstrated damage in every match and deterministic repeats. The prior comparison changed match time and resource deposits as well as policy, so it is not a controlled policy comparison.

Stage 3C adds 50 seeds with paired seat swaps (100 games) on identical extended maps and budgets, same personality per pair, coordinated versus baseline policy. Records victories by policy and timeouts; no forced win ratio. Another 100 games use coordinated policies on central water barriers with three crossings. These are structured obstacle scenarios, not arbitrary generated maps. Minimum 95% economic progress and 80% sampled damage, plus 20% decisive outcomes on obstacle maps. Repeated seed must match. Existing 200-match regressions remain.

Stage 4A adds original SDL software drawing and screen-to-world input controller, using no proprietary images or fonts. Shows a 48x48 map, fog, simple team-coloured shapes, resources, health and stock/population bars. Tests actual tap-to-select, hidden-enemy rejection, world-coordinate movement, gathering command routing, renderer isolation from world digest and BMP export. The screenshot is generated from a live native simulation. It is intentionally a debug presentation, not final art or a full UI. The input controller accepts pixel coordinates; touch-event integration, camera panning/zoom, multi-select, build/train controls, readable HUD labels, interactive loop, APK packaging and real device validation remain later gates.

All work confined to experiment/openaok-standalone. No original game assets, no Android build. All new checks awaiting CI.

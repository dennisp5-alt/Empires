# Stage 3B — coordinated AI and decisive-match quality gate

Verified baseline, run 47236936963 (100 matches): 100 economically progressing, 0 stalls, 2,605 attack orders, 1,369 scout orders, same-seed repeat passed, **0 wins / 100 time-limit matches** at 240 simulated seconds. No claim of deadlock; timeout is distinct from stalled economy.

The prior AI remains selectable (stage 4). Stage 5 experiments with a common army objective, formation movement, target concentration, earlier offensive deployment for the military-first policy, larger citizen and army goals, and empty-handed worker reassignment for construction. Both seats use the same starting stockpiles. Extended maps add finite original resource nodes for a 720-second match limit. These are scenario/balance changes, not proof of an isolated AI improvement. Target selection is based on current visibility, with native ongoing pursuit; no hidden enemy coordinates are used by the policy.

Both profiles run 100 seeds and repeat seed 101. Each reports native wins, no-winner cases, progression, unit/building losses, sampled damage and determinism. Loss and damage counts are sampled at decision intervals: they are not exact combat event totals and may miss brief events or healing. Quality gate for the extended profile: at least 90% matches show sampled damage, at least 30% yield a native decisive result, no economic progression stalls. This is a provisional engineering threshold, not a claim of balanced difficulty. If it fails, use logs to diagnose the next revision; no artificial victory or forced resignation.

All earlier native gates still run. No Android APK build, no source changes on main or dev/first-skirmish. Stage 3B pending verification.

# The client resolves entity effect rules once per object kind, not per object per frame

Branch `fix/client-fx-rule-memo`, base `main` at 4f8862a36c. Code commit 6685a54baa.

## Problem

`ClientFx::presentEntityEffects` builds the selector strings of every presented object in every frame, joins them into
one key and searches the rule table with it. Before 85d22bab34 the resolved rule was kept in a map with a `uint64_t`
key. The ECS check forbids that key type in client code, because it usually means per-entity state, and the map was
removed. In a CPU profile on a Lenovo Tab M10 `presentEntityEffects` went from 0.41 to 0.92 ms per frame between
08364f260a and bfe8cac051; not all of that is the rule lookup.

## Change

`ClientFx::entityRule` keeps the resolved rule per `RuleSource`: type, owner and, for projectiles, firer type and
weapon. These are all the inputs of the selectors. The strings are built only for a new combination.
`rebuildEntityEffects` clears the memo together with the rule table. Changed match rules also pass through it, because
they restart the match.

## Evidence

| Lenovo Tab M10 (PowerVR GE8320), Android, GLES | Before | After | Change | |---|---|---|---| | Frame time, ms |
17.37 | 16.98 | -2.2% | | CPU time of the frame, ms | 16.99 | 16.64 | -2.1% |

Skirmish template, map 0, spectator, release APK, shader cache already filled, 5 s windows from 10 to 65 s. Three
interleaved runs of each build, median in the table. All runs, frame ms: before 18.44, 17.37, 17.34; after 16.98,
16.98, 18.29. One run of each build was about 1 ms slower from its start. An older build without this regression
showed the same slow mode once in three runs, so it does not come from this change.

## Not run

macOS, iOS, web. There is no automated test for the memo: `ClientFx` has no unit test target.

## Next step

Review; squash into main.

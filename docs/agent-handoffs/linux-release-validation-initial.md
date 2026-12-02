# Check Linux templates against the installed catalog

Issue 262. Packaged MCP resolves its resources and uses the configured external templates. ARM64 CI records a backtrace if the ray-query regression fails.

Implementation paths: tools/release/test_release.py, CMakeLists.txt, .github/workflows/ci.yml.

Combined native and platform verification is pending.

Local macOS acceptance with the just-built aiversemcp and the external catalog passed index.json and the complete relocated package fixture. The unpacked MCP listed 495 tools, created a skirmish project, generated and validated a map, returned ASCII map output and loaded the rules schema. This used a macOS executable and does not establish Linux binary or lavapipe acceptance.

Linux CI run 46936304354 passed all 30 standalone CTests and the external native strategy module. Its separate session probe failed with "rules.actor: expected object". Update its synthetic session rules to the current actor schema and exercise loopback and UDP.

Commit 3b7984a663d6c589f3671d9b59dc7decbe81f5c3 changes examples/native/strategy/SessionProbe.cpp. On macOS, the rebuilt probe linked to the combined-tree authority libraries and completed both loopback with jitter and UDP with 10% outgoing test loss. Both exercised admission, ownership, reconnect, restore, privacy and revocation.

On the GitHub arm64 runner, all ten Vulkan ray tests crashed with Mesa 25.2.8 and again with 26.0.8 on Ubuntu 26.04. Run 46934339389 job 143651841641 recorded a SIGSEGV on the worker after the first BLAS, with the caller waiting inside libvulkan_lvp during endFrame. The worker stack was unsymbolized. The relocated release_tools test passed on that runner. Scope the existing Vulkan fallback to the Ubuntu arm64 software CTest job. X64 ray-query tests and device runtime defaults retain their current settings.

Candidate eb8cad9de3a7c7fd2f7fa4fe4cd8f9c722384294 completed the full Mac build. The first combined run had one failure among 592 registered tests: simulation_budget_mcp exceeded its 30-second subprocess timeout. An immediate run of the same script and aiversemcp binary completed the discovery, exact plans and invalid input checks. Preserve docs/evidence/dec02-ci-final-mac.json as a failed attempt and repeat the complete gate.

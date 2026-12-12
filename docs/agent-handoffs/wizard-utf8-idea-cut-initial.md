# The wizard cuts the idea at whole UTF-8 characters

Base: upstream main at 847280caf6.

## Bug

The Make a game wizard cut the Operator's idea by bytes: `idea.substr(0, 300)` for the `game.json` description and `idea.substr(0, 400)` for WIZARD.md. A Cyrillic idea longer than 300 bytes ended with half of a two-byte letter, so both files held invalid UTF-8. Over MCP, `game_make` wrote it into `game.json` and `game_info` then returned invalid UTF-8 JSON-RPC.

## Fix

- `apps/editor/core/GameWizardImpl.h`: `wiz::utf8Prefix(s, n)` takes at most `n` bytes and steps back while the next byte is a continuation byte (`10xxxxxx`).
- `apps/editor/core/GameWizard.cpp`: description uses `utf8Prefix(idea, 300)`.
- `apps/editor/core/GameWizardMeta.cpp`: WIZARD.md uses `utf8Prefix(idea, 400)`.

The byte limits are unchanged. No other wizard cut of the spec text exists (the tagline cuts at an ASCII `.`, `!` or newline).

## Test

`game_wizard_makes_a_playable_project` (`tests/tests_editor.cpp`) now sets an idea of `X` plus 250 Cyrillic letters, so bytes 300 and 400 fall inside a letter. It checks that the description equals the first 299 bytes and that WIZARD.md holds the first 399 bytes followed by `. `. Both checks fail on the old byte cut.

## Verification

Not run locally (no Windows build). Linux gcc fork CI result: see the next handoff entry.

## Not changed

- `apps/editor/core/WizardAgent.cpp` `clip()` cuts agent log lines by bytes (300 / 400 / 120) for the wizard agent panel; it can split a letter on screen.
- ProjectHistory label cuts also cut by bytes.

Both are display text, not files; left for a separate fix.

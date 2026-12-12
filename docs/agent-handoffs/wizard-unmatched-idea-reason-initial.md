# Wizard reason for an idea with no template word

`game_make_plan` (planGame) told the Operator "идея не задана: мастер выбрал сам" even when an idea was given but none of
its words matched a template keyword. The template choice stays the same (a well-rounded template picked by the seed);
only the reason differs now: a non-blank idea gets "в идее нет слов ни одного шаблона: мастер выбрал сам", an empty or
blank idea keeps the old text.

Implementation paths: apps/editor/core/GameWizard.cpp, tests/tests_editor.cpp.

Tests: `game_wizard_plan_picks_a_template_by_the_idea` now checks that an idea with no template word still yields a safe
template with the new reason, and that a blank idea keeps the old reason. Run on Linux GCC through CI; the result is
recorded in the PR. Windows, macOS, web and Android were not run (platform-neutral string logic).

Risks: the idea checked is the combined text planGame builds from the idea and the art folder notes, so notes in the art
folder alone also count as a given idea. No other code, doc, skill or Studio text quotes the old reason string.

# gcc and MinGW build the sun shadow code with -Werror again

PR pending.

## Problem

Since the virtual sun shadow port (fcbd5f32c5, cd58eb8a69) Linux x64 gcc and Windows MinGW stop with `-Werror`:

- `engine/render/SunShadowBakedSource.h:79` unused variable `p` (included by most view and render files, about 30 errors per build);
- `engine/roads/RoadView.cpp:2828` `-Wparentheses` (`&&` within `||`);
- `engine/render/StrataPortableRender.cpp:260`, `engine/render/TerraWeaveHorizonScene.h:828,839`, `engine/view/game/GameView.cpp:1430` `-Wmissing-field-initializers`.

## Change

- The unused variable is removed.
- Parentheses around `replaceGhost&&ghostModel_`, the precedence C++ already applied.
- The three positional aggregate initializers name their members (C++20 designated initializers). Members not named keep their default member initializers or are value-initialized, exactly as with the shorter positional list before.

## Verification

See the PR body.

## Next

Nothing.

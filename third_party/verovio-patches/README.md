# Verovio files CopyCoach builds in place of the submodule's

`cmake/Verovio.cmake` compiles the files in this folder instead of the files of the same name under
`third_party/verovio/src`. Each one is the upstream file of the pinned Verovio version with a small change. Verovio
is LGPL-3.0; these are modified copies of its source and stay under that licence (`third_party/verovio/COPYING.LESSER`).

| File | Upstream | Change |
|---|---|---|
| `setscoredeffunctor.cpp` | `src/setscoredeffunctor.cpp`, Verovio 6.3.0 | In `ScoreDefSetCurrentFunctor::VisitMeasure`: a score whose `<scoreDef>` has `type="cc-first-system-signatures"` gets the clef and the key signature on its first system only. Upstream redraws both at the start of every system and has no option for it. A change of clef or key further on is still drawn where it happens. Without the type nothing differs from upstream. The changed lines carry a `CopyCoach patch` comment. |

When the submodule moves to another Verovio version: copy the new upstream file here, put the marked lines back,
and run `cc_tests "mei*"` (`mei: clef and key signature stand on the first system only when asked`).

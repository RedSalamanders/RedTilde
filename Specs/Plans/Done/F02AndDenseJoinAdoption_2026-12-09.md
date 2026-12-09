# F02 and dense-join adoption

**DONE · 9 December 2026**

Adopted DxUi API-6 SDK 0.1.2532 at `5f594695eaf1d91c4612e323db039bb3663136dd`.
The x64 and ARM64 native Release regressions and package smoke passed, and both archive checksums
and manifests match the merged source. [DxUi #400](https://github.com/RedSalamanders/DxUi/pull/400)
· [Release qualification](https://github.com/RedSalamanders/DxUi/actions/runs/48381980320)

## Verification

Hidden x64 Release run `20261209T211140256Z-65088-584b676eee4d4bccb7e35ecf4339c6b2` passed all
174 Editor cases, 54 viewport captures, 39 native Mermaid examples and 65 native math examples.
The six Mermaid and eight math refusal fixtures reported their expected diagnostics. The Editor suite
includes the [completed math and authoring checks](MathLimitsAndGraphicalEditing_2026-12-09.md).

The exact F01–F04 and dense-join fixture bodies passed in Compose at 96 DPI and Split at 144 DPI.
F01, F03 and F04 reproduce the accepted #265 gallery images byte for byte. F02 and the dense joins
show the new routes in both views. The native geometry tests independently count sixteen to ten
proper crossings in F02, a shorter retry and clearance at every branch label. Both outer links in the
dense joins are straight, and the two inner links have a single marked crossing.

The matched capture hashes and the wider-host F02 captures are in
`.build/f02-routing-comparison/managed-5f594695eaf1/verified-flowcharts.json`. The ongoing gallery
contract is [Testing and validation](../../Testing/Testing_Validation.md). Wider diagram routing and
layout work remain in the [active coverage plan](../WIP/MermaidAndMathCoverage_2026-12-05.md).

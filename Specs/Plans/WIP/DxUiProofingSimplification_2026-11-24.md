# RedTilde proofing simplification after DxUi upstream adoption

## Metadata

- **HOLD** for `DX-SPELL-1` through `DX-SPELL-7` pending the [DxUi proofing plan](https://github.com/RedSalamanders/DxUi/blob/main/Specs/Plans/WIP/RichTextProofingSupport_2026-11-24.md).
- **Created** 2026-11-24 · **Reviewed** 2026-12-13
- **Owner**: RedTilde maintainers
- **Current baseline** includes S1, S2, F7 and the connected spelling wave on the [API 6 pin](../../../Dependencies/DxUi.lock.json).
  [Dictionary and spell checking](DictionaryAndSpellChecking_2026-11-21.md) tracks S3 qualification.
- **Owning contracts**: [Core architecture](../../Core/Core_Architecture.md), [Editor & Markdown contract](../../Editor/Editor_Markdown.md), [UI design system](../../UI/UI_DesignSystem.md), [Build toolchain](../../Build/Build_Toolchain.md), and [Testing & validation](../../Testing/Testing_Validation.md).

---

## 1. Objective

RedTilde still handles prose extraction, front-matter language hints, projection of up to 256 decorations
per pane, typing suppression, context-menu hit testing, corrections across inline formatting and deferred
dispatch. The current public SDK lacks the seven replacement interfaces below.

When the seven interfaces ship in a qualified SDK, update the consumer pin and remove the superseded
adapters together. RedTilde retains ownership of the following components.

- `ISpellProvider` / `WinSpellProvider` / `FakeSpellProvider`
- `CustomDictionary` (`custom-dictionary.txt` / Microsoft Word `CUSTOM.DIC`)
- `SpellService` STA worker, 128-entry suggestion cache, and multi-language filtering
- RedTilde policy filters (`IsScriptAwareAllUppercase`, `ContainsAsciiOrUnicodeDigit`, `LooksLikeInternetOrFilePath`, `ShouldSkipSpellError`)
- App UI chrome (context menu items, status bar chip, Settings Proofing drawer, `F7` Proofing pane).

---

## 2. Exact simplification and deletion map

| Upstream DxUi Feature | Code Removed / Simplified in RedTilde | Replacement Using New DxUi API |
| --- | --- | --- |
| **`DX-SPELL-1`** (`TryVisitSemanticProseSegments` + `TryVisitSyntaxProseRanges`) | In [Common/ProseExtractor.h](../../../Common/ProseExtractor.h) & [Common/ProseExtractor.cpp](../../../Common/ProseExtractor.cpp): remove `ExtractSemanticProse` element/run/span exclusion walkers, `ExtractSourceProse` syntax walkers, `MaskInlineSyntaxNode`, `MaskRange`, `UnmaskRange`, and `MaskSentinel` staging buffers. | Call `DxUi::RichText::TryVisitSemanticProseSegments` (Compose/Split) and `TryVisitSyntaxProseRanges` (Source), applying only RedTilde's `Chunk` <= 4,096 packing and `LooksLikeInternetOrFilePath` masking. |
| **`DX-SPELL-2`** (`RichTextDecorationLayer` + `4,096` lazy viewport decorations) | In [RedTilde/Application.Spelling.cpp](../../../RedTilde/Application.Spelling.cpp) & [RedTilde/Application.Chrome.cpp](../../../RedTilde/Application.Chrome.cpp): delete `ViewportOverscanUnits`, `MaximumVisibleSquiggles`, `ProjectVisibleSpellDecorations()` window slicing, `{256, 128, 64}` `E_BOUNDS` retry loop, `OnSpellScrollChanged()`, and the scroll-callback hook in `Application.Chrome.cpp`. | Push the document's full `SpellIssue` array (up to `4,096`) once per completed check to `RichTextDecorationLayer::Spelling`, allowing DxUi to manage viewport geometry and Find/`Consumer` layer isolation cleanly. |
| **`DX-SPELL-3`** (`SetOnRichContextMenu`) | In [RedTilde/Application.Spelling.cpp](../../../RedTilde/Application.Spelling.cpp): remove `ScreenToClient`, DIP scaling (`96.f / _host.GetDpi()`), and redundant `TryHitTestTextInputPoint` lookup inside `PopulateSpellContextMenu`. | Consume `request.hitSourceOffset`, `request.source`, and `request.selection` delivered directly by `SetOnRichContextMenu`. |
| **`DX-SPELL-4`** (`SetDecorationSuppressionRange`) | In [RedTilde/Application.Spelling.cpp](../../../RedTilde/Application.Spelling.cpp): eliminate full decoration-vector rebuilds and `TrySetDecorations` re-submissions from `OnSpellEditorChanged()`, `OnSpellSelectionChanged()`, and `OnSpellDebounceTimer()`. | Call `_editor->SetDecorationSuppressionRange(RichTextDecorationLayer::Spelling, _spell.suppressedTypingWord)` on caret entry/exit and clear with `std::nullopt` after `300 ms` quiet debounce. |
| **`DX-SPELL-5`** (`TryPlanDisplayRangeReplacement`) | In [Common/ProseExtractor.cpp](../../../Common/ProseExtractor.cpp): delete custom `TryBuildSpellReplacementEdits` multi-fragment splicing helper. | Call `DxUi::RichText::TryPlanDisplayRangeReplacement` in `HandleSpellMenuSelection`. |
| **`DX-SPELL-6`** (`MarkdownSyntax::TryGetFrontMatterScalar`) | In [Common/ProseExtractor.cpp](../../../Common/ProseExtractor.cpp): delete custom YAML/TOML line scanner `ExtractFrontMatterLanguage`. | Query `syntax->TryGetFrontMatterScalar(L"lang")` with fallback to `L"language"`. |
| **`DX-SPELL-7`** (`SetOnSemanticPublished` / `SetOnSyntaxPrepared`) | In [RedTilde/Application.h](../../../RedTilde/Application.h), [RedTilde/Application.cpp](../../../RedTilde/Application.cpp), and [RedTilde/Application.Spelling.cpp](../../../RedTilde/Application.Spelling.cpp): remove `_spell.immediatePending`, `WM_PAINT` `placementPending` spell flag, `ReconcilePostPreparePlacement()` spell dispatch branch, and `_spell.immediatePending` wait condition in `Prepare()`. | Subscribe to `SetOnSemanticPublished` / `SetOnSyntaxPrepared` and dispatch any deferred initial spell check cleanly when DxUi publishes immutable semantics/syntax. |
| **`DX-SPELL-8`** (connected spelling wave) | Adopted through the existing decoration API. No RedTilde adapter removal was needed. | Refresh the [spelling screenshots](../../../docs/screenshots/README.md) with the adopted renderer and review the theme and DPI grid. |

---

## 3. Adoption preconditions and execution sequence

- [x] [DxUi #404](https://github.com/RedSalamanders/DxUi/pull/404) supplied the continuous wave.
  [RedTilde #272](https://github.com/RedSalamanders/RedTilde/pull/272) adopted it and kept formatted
  words together. [RedTilde #273](https://github.com/RedSalamanders/RedTilde/pull/273) added block
  boundaries and independent Split underlines. Preserve these behaviors during adapter removal.
- [ ] Rebuild and review the spelling screenshot set with the new wave. Keep the existing light, dark,
  high-contrast and F7 captures distinct from the pending full DPI review.

The remaining adapter work follows the producer release.

1. [ ] Qualify the seven remaining interfaces in DxUi and record the published SDK, revision and exact commit.
2. [ ] **Update the pin and its consumers together.**
   - Bump [Dependencies/DxUi.lock.json](../../../Dependencies/DxUi.lock.json) to the qualified DxUi commit.
   - Apply the cleanups in Section 2 in the **same PR** (keeping `ProseExtractor` tests verifying identical extraction/exclusion/contraction/mid-word replacement behavior).
   - Preserve F7, the Windows spelling annotation and the right-click and keyboard correction paths.
     Verify that Find highlights can change without retiring unrelated spelling annotations in either Split pane.
3. [ ] **Qualify the replacement before closing this plan.**
   - Run `format.ps1 -Check`, `validate.ps1`, and `Tools/Test-Changelog.ps1 -Base origin/main`.
   - Zero `/Wall` warnings across all six `(x64, ARM64) × (Debug, Release, ASan Debug)` build profiles.
   - Full `x64` `Debug`, `Release`, and `ASan Debug` runtime runs (including all `Editor.Spelling*`, `Settings.Spelling*`, `Sanitizer`, and `Captures` suites — `spelling-light`, `spelling-dark`, `spelling-high-contrast`).
   - Paired Release performance comparison confirming reduced typing/scroll work vs the S1/S2 baseline.
   - Update normative descriptions in [Editor_Markdown.md](../../Editor/Editor_Markdown.md) and [Core_Architecture.md](../../Core/Core_Architecture.md), archive a `Changes/` fragment, and move this plan to `Specs/Plans/Done/`.

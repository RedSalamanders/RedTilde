# Active work

Files in this directory are non-normative execution or decision records; current requirements stay in the owning
domain spec under `Specs/<Domain>/`. This index is routing only. Every direct plan in this directory is listed
exactly once, as a bullet that opens with its bold status and a colon (`- **ACTIVE**:`), links its title to its
file, and ends with an em dash and its purpose. `ACTIVE` is executable work, `HOLD` paused work, `DECISION`
unresolved product intent, and `RETIRED` a bounded tombstone that names its retirement date, reason, current
owner, and a `git show` recovery command.

- **ACTIVE**: [Dictionary and spell checking](DictionaryAndSpellChecking_2026-11-21.md) — S1–S3 include Windows proofing, custom words and F7. Paired spelling measurements, spoken Narrator and native ARM64 Debug and ASan remain. S4 is optional.

- **HOLD**: [RedTilde proofing simplification after DxUi upstream adoption](DxUiProofingSimplification_2026-11-24.md) — DX-SPELL-1–7 await the coordinated API. The connected spelling wave in DX-SPELL-8 shipped separately.

- **ACTIVE**: [DxUi API 6 adoption](DxUiApi6Adoption_2026-11-25.md) — the quiet-host paired performance replay remains after packaging and interactive validation.

- **ACTIVE**: [Mermaid and math coverage](MermaidAndMathCoverage_2026-12-05.md) — the original diagram failures and viewer are covered. Qualify Timeline, grouped and ER routes and mixed math recovery on the next SDK.

- **ACTIVE**: [Graphical Compose editing and polish](GraphicalComposeEditing_2026-12-05.md) — verify heading and link reading position and contextual table selection, then complete keyboard and accessibility coverage.

- **DECISION**: [Scientific paper authoring and export](ScientificPaperAuthoring_2026-12-16.md) — qualify larger manuscripts and WYSIWYG Compose pages with native x64 and ARM64 PDF and Word export.

- **ACTIVE**: [Five-day red-team audit remediation](CodeReview_RedTeamRemediation_2026-12-21.md) — fix recovered-document Print bibliography bypass, Save As/Rename reconcile, BibTeX/BibAuthors defects, deferred recovery U+0000 mismatch, image SVG accounting, stale paper appearance, and add PaperProfile unit coverage from the 2026-12-21 audit (`cbc2623c..198aef5e`).

- **HOLD**: [Module decomposition and build policy](ModuleDecompositionAndBuildPolicy_2026-12-24.md) — split `Application` and other large modules and settle incremental-build, static-analysis and exploit-mitigation policy (`AQ-BUILD-02c` and `AQ-BUILD-03` closed with the [2026-12-23 audit](../Done/ArchitectureAndQualityAudit_2026-12-23.md)).

- **DECISION**: [Recent regression fixes](RecentRegressionFixes_2026-12-25.md) — review tested drafts for cross-drive moves, the custom dictionary, Split caret alignment, image-folder renames and bibliography printing.

Completed `v1.0.0` release plans — [Version 1.0 release readiness](../Done/V1ReleaseReadiness_2026-11-21.md) and [Remaining work and qualification](../Done/RemainingWork_2026-11-04.md) — moved to [Specs/Plans/Done/](../Done/README.md).

The owner's 7 November delivery scope requires x64 runtime tests and ARM64 compilation in Debug, Release and
ASan Debug. ARM64 runtime is explicitly set aside; the normal production release gate is unchanged.

[Completed and superseded records](../Done/README.md) retain decisions, evidence, failures and detailed appendices.
[The consolidation ledger](../Done/WipConsolidation_2026-11-04.md) accounts for every original unchecked direct-plan item.
Add new in-scope work to the current plan instead of creating another overlapping queue.

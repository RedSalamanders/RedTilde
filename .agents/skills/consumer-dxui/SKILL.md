---
name: consumer-dxui
description: Adopt or update the exact DxUi rich-text pin and its public native APIs in RedTilde. Use when changing Dependencies/DxUi.lock.json, adopting a new DxUi API or capability, or making a product claim that depends on what the pinned rich-text library supports.
---

Read [the build contract](../../../Specs/Build/Build_Toolchain.md), `Dependencies/DxUi.lock.json` and the pinned
source's `docs/rich-text.md`, `docs/upgrade.md` and `capabilities.json`. API-6 (`912cb21f4ba8a0ad9cae3a5cf8f66d3c210ac58e`,
`apiRevision: 6`) is the active pin in `Dependencies/DxUi.lock.json`; hosted native ARM64 qualification and the
API-5 vs API-6 paired performance study remain open gates in `Specs/Plans/WIP/DxUiApi6Adoption_2026-11-25.md`. API-4
and API-5 measurements keep their original identity and cannot qualify the API-6 host/adapters.
Use public headers and the imported single-library targets. Never enumerate/copy control sources or include
private headers. Verify the actual pin's source capacity, image callbacks, local-source support and extension
limits before making product claims. A pin update needs fresh consumer editing, storage, capture and resource
evidence; upstream tests cannot substitute. Keep rejected/unsupported content editable as exact source.

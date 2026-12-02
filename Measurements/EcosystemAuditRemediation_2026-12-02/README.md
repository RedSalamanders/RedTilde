# RedTilde ecosystem audit remediation evidence

## Qualified source

- Product main `4d5d6d35ec731c21309777c54d884450d70b52f5` has the same tree as local corrective candidate `5c7913069d309496efef682416f5bc4b60927bd8`. The original audit implementation used candidate `f1b9590966ab097b383964c66e4e0c31307cc8ec`. [Product PR](https://github.com/RedSalamanders/RedTilde/pull/249) · [Print build correction](https://github.com/RedSalamanders/RedTilde/pull/250)
- DxUi API 5 is pinned to `0c371a6197eb8c6b876b4b2843d75078bc21035c`. CI uses `deca88d3d3d23e564ae468fabcc10af5fca98ae7`. The admitted native-input digest was `71fc552bf5d484073c28b24fbab07b14ff8400089271b7709020a5ab6e4fd7f9`. [CI receiving PR](https://github.com/RedSalamanders/RedTilde/pull/247)
- Native Release `1.0.735`, run `46976268943` attempt `1`, executed the canonical Full product test scopes and the Release assertion probe on each architecture. The two regression receipts cleared the common gate before production. Clean extraction then ran the production package checks on each native architecture. The job receipts were checked against the admitted source and attempt. Each ZIP was hashed against its receipt. [Hosted qualification](https://github.com/RedSalamanders/RedTilde/actions/runs/46976268943)

| Platform | Native regression | Expected skips | Production ZIP SHA-256 |
| --- | ---: | ---: | --- |
| x64 | 250 cases | 0 | `1510079f9bc578db450465c0b83841d99493ee81196082adae4afd0fa7a0ad9f` |
| ARM64 | 250 cases | 0 | `98b17490cbc2faeda78e5f451d1cdf06f5b8de7b5f9411795266043288f5fa57` |

## Original production failure

The first audit merge at `ca8d38ae36c8b58f1fc494d6c4a9d09866764823` ran all 250 native Release cases and the assertion probe on each architecture. Both production roles stopped on MSVC warning C4189 in print submission. The `job` reference served the test-only branch. The corrective commit scoped it to that branch and kept the production submit call intact. The saved build log SHA-256 values were `00e85a9bb0b21699b7e5cbcadc0144eca59c175c354c35d2d6a4254aa71da0e0` on x64 and `f02947e67f561ffee2201370c29d67a7955aecd3cf496880d24390c6ac2eb96b` on ARM64. [First qualification](https://github.com/RedSalamanders/RedTilde/actions/runs/46965568542)

## Local matrix and focused checks

The correction passed both production-only Release builds with zero warnings and errors. The local x64 production ZIP passed clean-extraction smoke. Its SHA-256 was `264c5ecffdc6ad39087d43509e2756548f1ffc08e16a6f3565b82a7ef8bd72ba`. The exact correction also returned `FULL_PASSED` with six zero-diagnostic builds. The native x64 rechecks were Debug `20261202T211218964Z-68648-99aefc9144974e0ab85669c386c81f12`, Release `20261202T211655102Z-43140-7b598b4c51764aa0a0638573d2b1a064` and ASan Debug `20261202T212215524Z-61324-a958374ba7ed4872a0a77ca3fafd573f`.

On `f1b95909`, PrePush returned `FULL_PASSED` for six zero-warning, zero-error builds. Native x64 Debug, Release and ASan Debug passed their selected scopes, with a working ASan failure probe, crash and restart tests, performance checks, captures and tooling. The local ARM64 rows compiled Debug, Release and ASan Debug. Their native coverage is in the hosted run above. The exact x64 runs were:

| Profile | Run ID |
| --- | --- |
| Debug | `20261202T200203277Z-77176-95ff8af711634e96adb82d78cdb35526` |
| Release | `20261202T200537404Z-69972-1cd060c957ef4c459e52b04ca10f97c6` |
| ASan Debug | `20261202T201136980Z-69236-2155c094fff549cfada5943ec8305198` |
| Release with Microsoft Print to PDF | `20261202T194547966Z-72972-01958b984d96496c8f1d827c6966bed3` |

The exact printer-enabled run recorded 250 passing native cases across Storage, Settings, Recovery and Editor, plus Preferences, shutdown and crash probes. A held synthetic driver reached its owned stage while app work drained, then completed after the cancellation gate closed without publishing to the final file. The successful production print route used Microsoft Print to PDF on `PORTPROMPT:` and produced one readable A4 page. An independent reader verified its page count and size. The synthetic and native driver cases used owned paths and hidden windows. The Release build receipt SHA-256 was `B03CB55D3BDA2DD92F458AC31FFC69B188CACCBC305BD8D742C7EE192D81B664` and the produced PDF SHA-256 was `FD81764AF5DC41D267EFDDB5CCFBA95C54C12345B7C04F59663B2F2833DE443D`.

| Findings | Verified behavior |
| --- | --- |
| RT-01, RT-02 | One print owner covered creation, page recording and spooler teardown. Held and cancelled stages could drain application work without granting it permission to publish over the user destination. |
| RT-03, RT-05 | Clean Split Source with retained Redo preserved the authoritative slot during deferred recovery. Obsolete raw completions were rejected across newer workspace intent and GitHub session changes. |
| RT-06, RT-07 | Reload/save interleaving preserved valid external settings, including untouched root, presentation and unknown fields. Queued and staged saves kept the accepted version check. Unsupported file identity returned an explicit Save As outcome. UNC tests covered server and share case rules. |
| RT-08, RT-11 | Child tests retained the prior marker following forced flush and publication refusals. The long-path artifact contained a complete MDMP beyond 260 UTF-16 code units. Recovery retained both colliding quarantine records. Isolated installer fixture runs covered fresh install, upgrade and rollback with the deduplicated copy. |
| RT-09, RT-10 | The merge test retained destination-only files and interrupted-child bytes. Drop validation and path discovery ran off the UI timing path. Modal-deferred print selection, pin-on-narrow rail, duplicate collapse and held spell worker cases exercised current intent and shutdown. Spell request deduplication skipped 12 equivalent submissions before source extraction. |

## Split Source measurement

The x64 Release WARP fixture used 62,396 UTF-16 code units and 12 alternating boundary edits. The pre-change `ce769db` baseline measured 12 synchronous mirror resets and 12 overall on each of three repetitions. Submission times were 6,570, 5,794 and 6,217 µs. Its view transfer reduced the source offset from 1,200 to 0. The integrated candidate measured zero synchronous resets and one overall, with 4,128 and 2,521 µs of submission work on two exact Release runs. The source scroll retained 1,200 across the tested view changes. Text, selection, Undo and Redo matched on Debug, ASan and Release.

The bounded prepared-pump windows were 2,693,559, 2,694,042 and 2,678,943 µs on the baseline, and 2,720,828 and 2,694,727 µs on the candidate. These measurements cover the exercised edit submission, mirror resets and bounded drain. GPU completion and physical print inspection remain with their dedicated procedures. [Printing qualification](../PrintDriverQualification_2026-11-22/README.md)

## Release and receiving records

The audit reviewed `v1.0.0` at `62800c8793a13e93d94a641e0d9e15cdf56986a5` separately. The tag contained the crash marker and print-worker paths. Split, the newer workspace and spelling behavior, and the folder-operation changes are post-tag. No hotfix or tag was requested. Physical print checks, interactive keyboard and focus, and the spelling and API 6 receiving work retain the conditions in their owning plans. [Spelling](../../Specs/Plans/WIP/DictionaryAndSpellChecking_2026-11-21.md) · [API 6](../../Specs/Plans/WIP/DxUiApi6Adoption_2026-11-25.md)

#pragma once
#include "Common/Recovery.h"
#include "Common/Storage.h"
#include <cstring>
#include <format>
#include <functional>
#include <stdexcept>
#include <wil/resource.h>

namespace RedTilde::Testing
{
inline void RequireStorage(bool condition, const char* message)
{
    if (! condition)
        throw std::runtime_error(message);
}
// The startup scanner deliberately omits leased snapshots. These storage tests
// inspect complete envelopes directly to prove durability before mutation.
inline std::vector<RecoverySnapshot> ProtectedSaveSnapshots(const std::filesystem::path& dataDirectory)
{
    std::vector<RecoverySnapshot> values;
    const auto directory = dataDirectory / L"Recovery";
    if (! std::filesystem::exists(directory))
        return values;
    for (const auto& entry : std::filesystem::directory_iterator(directory))
        if (entry.path().extension() == L".rtd")
        {
            std::string bytes;
            RecoverySnapshot value;
            RequireStorage(SUCCEEDED(ReadBytes(entry.path(), bytes)) && SUCCEEDED(ParseRecovery(bytes, value)), "complete save protection envelope");
            values.push_back(std::move(value));
        }
    return values;
}
struct LinkedSaveCheckpoint
{
    std::filesystem::path dataDirectory, newAlias;
    std::string observedBytes;
    std::vector<RecoverySnapshot> snapshots;
    HRESULT result = E_UNEXPECTED;
    unsigned protectedCalls{}, stagedCalls{};
    static void Observe(AtomicWriteCheckpoint phase, const std::filesystem::path& path, void* context) noexcept
    {
        // Test-hook ABI: report inspection failure without escaping into storage.
        try
        {
            auto& self = *static_cast<LinkedSaveCheckpoint*>(context);
            if (phase == AtomicWriteCheckpoint::Staged && ! self.newAlias.empty())
            {
                ++self.stagedCalls;
                self.result = CreateHardLinkW(self.newAlias.c_str(), path.c_str(), nullptr) ? S_OK : HRESULT_FROM_WIN32(GetLastError());
                self.newAlias.clear();
            }
            if (phase == AtomicWriteCheckpoint::InPlaceProtected)
            {
                ++self.protectedCalls;
                self.result    = ReadBytes(path, self.observedBytes);
                self.snapshots = ProtectedSaveSnapshots(self.dataDirectory);
            }
        }
        catch (const std::bad_alloc&)
        {
            std::terminate();
        }
        catch (const std::exception&)
        {
            static_cast<LinkedSaveCheckpoint*>(context)->result = E_FAIL;
        }
    }
};
struct StorageCheckpoint
{
    StorageCheckpoint()                                    = default;
    StorageCheckpoint(const StorageCheckpoint&)            = delete;
    StorageCheckpoint& operator=(const StorageCheckpoint&) = delete;
    AtomicWriteCheckpoint phase{};
    unsigned calls{};
    HRESULT result = E_UNEXPECTED;
    wil::unique_handle lock;
    static void Observe(AtomicWriteCheckpoint phase, const std::filesystem::path& path, void* context) noexcept
    {
        auto& self = *static_cast<StorageCheckpoint*>(context);
        if (phase != self.phase)
            return;
        ++self.calls;
        SetAtomicWriteHookForTest(nullptr, nullptr);
        if (phase == AtomicWriteCheckpoint::Staged)
            self.result = WriteBytesAtomic(path, "external during staging");
        else
        {
            // An unrelated writer may deny content reads immediately after publication.
            self.lock.reset(
                CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
            self.result = self.lock ? S_OK : HRESULT_FROM_WIN32(GetLastError());
        }
    }
};
// Provider fallback exercises the same protected writer with one link rather
// than alias preservation. The extra hook changes only an owned test's fault
// after durable recovery admission, or replaces its target before admission.
struct ProviderSaveCheckpoint
{
    LinkedSaveCheckpoint observed;
    AtomicWriteFailure afterProtection = AtomicWriteFailure::None;
    bool replaceExternally{};
    FileStamp external;
    static void Observe(AtomicWriteCheckpoint phase, const std::filesystem::path& path, void* context) noexcept
    {
        auto& self = *static_cast<ProviderSaveCheckpoint*>(context);
        LinkedSaveCheckpoint::Observe(phase, path, &self.observed);
        if (phase == AtomicWriteCheckpoint::InPlaceProtected && self.afterProtection != AtomicWriteFailure::None)
            SetAtomicWriteFailureForTest(self.afterProtection);
        if (phase == AtomicWriteCheckpoint::ReplacementUnsupported && self.replaceExternally)
        {
            self.replaceExternally = false;
            SetAtomicWriteFailureForTest(AtomicWriteFailure::None);
            self.observed.result = WriteBytesAtomic(path, "external revision", nullptr, &self.external);
        }
    }
};
inline void RegisterProviderFallbackTests(const std::filesystem::path& root, const std::function<void(std::string_view, const std::function<void()>&)>& test)
{
    test("Storage.ProviderFallbackProtectsBeforeMutation",
         [&]
    {
        const auto directory = root / L"provider-success";
        std::filesystem::create_directories(directory);
        const auto path = directory / L"notes.md";
        FileStamp original;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"original\r\n", true, nullptr, original)), "seed provider document");
        std::string previous;
        RequireStorage(SUCCEEDED(ReadBytes(path, previous)), "read original provider bytes");
        const std::wstring replacement = L"updated \u03a9\r\n";
        const SaveRecoveryContext recovery{directory / L"state", {7, 2}, 42};
        LinkedSaveCheckpoint checkpoint{recovery.dataDirectory};
        SetAtomicWriteFailureForTest(AtomicWriteFailure::ReplaceUnsupported);
        SetAtomicWriteHookForTest(LinkedSaveCheckpoint::Observe, &checkpoint);
        const auto clear = wil::scope_exit([]
        {
            SetAtomicWriteHookForTest(nullptr, nullptr);
            SetAtomicWriteFailureForTest(AtomicWriteFailure::None);
        });
        FileStamp saved;
        RequireStorage(SUCCEEDED(SaveDocument(path, replacement, true, &original, saved, false, nullptr, &recovery)),
                       "unsupported replacement uses recovery-protected in-place publication");
        RequireStorage(checkpoint.protectedCalls == 1 && SUCCEEDED(checkpoint.result) && checkpoint.observedBytes == previous &&
                           checkpoint.snapshots.size() == 1 && checkpoint.snapshots[0].text == replacement && checkpoint.snapshots[0].originalPath == path &&
                           checkpoint.snapshots[0].bom && checkpoint.snapshots[0].selection == recovery.selection &&
                           checkpoint.snapshots[0].generation == recovery.generation,
                       "exact source and recovery are durable before the first target mutation");
        StoredDocument loaded;
        RequireStorage(SUCCEEDED(LoadDocument(path, loaded)), "load provider fallback result");
        RequireStorage(loaded.text == replacement && loaded.bom && loaded.stamp == saved && saved.volume == original.volume &&
                           saved.fileIndex == original.fileIndex && saved.fileIndexHigh == original.fileIndexHigh,
                       std::format("provider fallback preserves source, BOM, terminators and complete file identity "
                                   "(bom={}, size={}/{}, mod={}/{}, hash={}/{}, vol={}/{}/{}, idx={}/{}/{})",
                                   loaded.bom,
                                   loaded.stamp.size,
                                   saved.size,
                                   loaded.stamp.modified,
                                   saved.modified,
                                   loaded.stamp.hash,
                                   saved.hash,
                                   loaded.stamp.volume,
                                   saved.volume,
                                   original.volume,
                                   loaded.stamp.fileIndex,
                                   saved.fileIndex,
                                   original.fileIndex)
                           .c_str());
        RequireStorage(ProtectedSaveSnapshots(recovery.dataDirectory).empty(), "successful fallback retires only its own protection");
        for (const auto& entry : std::filesystem::directory_iterator(directory))
            RequireStorage(entry.path().extension() != L".tmp", "unsupported atomic replacement leaves no staging temporary");
    });
    test("Storage.ProviderFallbackRequiresAdmissionAndReplacementProvenance",
         [&]
    {
        const auto directory = root / L"provider-admission";
        std::filesystem::create_directories(directory);
        const auto path = directory / L"notes.md";
        FileStamp original;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"retained", false, nullptr, original)), "seed provider admission target");
        FileStamp saved = original;
        const SaveRecoveryContext recovery{directory / L"state", {0, 0}, 2};
        LinkedSaveCheckpoint checkpoint{recovery.dataDirectory};
        SetAtomicWriteHookForTest(LinkedSaveCheckpoint::Observe, &checkpoint);
        const auto clear = wil::scope_exit([]
        {
            SetAtomicWriteHookForTest(nullptr, nullptr);
            SetAtomicWriteFailureForTest(AtomicWriteFailure::None);
        });
        SetAtomicWriteFailureForTest(AtomicWriteFailure::ReplaceUnsupported);
        RequireStorage(SaveDocument(path, L"new source", false, &original, saved) == HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED),
                       "missing recovery declines unsupported replacement");
        for (const auto failure : {AtomicWriteFailure::Write, AtomicWriteFailure::Flush, AtomicWriteFailure::FlushUnsupported})
        {
            SetAtomicWriteFailureForTest(failure);
            bool unsupported  = true;
            const auto result = WriteBytesAtomic(path, "new source", &original, &saved, false, nullptr, false, &unsupported);
            RequireStorage(FAILED(result) && ! unsupported, "only the native replacement operation can authorize fallback");
            RequireStorage(FAILED(SaveDocument(path, L"new source", false, &original, saved, false, nullptr, &recovery)),
                           "staging failures never enter protected mutation, even with an unsupported status");
        }
        StoredDocument loaded;
        RequireStorage(SUCCEEDED(LoadDocument(path, loaded)) && loaded.text == L"retained" && loaded.stamp == original && saved == original &&
                           checkpoint.protectedCalls == 0 && ProtectedSaveSnapshots(recovery.dataDirectory).empty(),
                       "unadmitted or unrelated failures preserve target, stamp and recovery state");
    });
    test("Storage.ProviderFallbackFailureRetainsRecoverableSource",
         [&]
    {
        for (const auto failure : {AtomicWriteFailure::InPlaceWrite, AtomicWriteFailure::InPlacePartialWrite, AtomicWriteFailure::InPlaceFlush})
        {
            const auto directory = root / (L"provider-failure-" + std::to_wstring(static_cast<unsigned>(failure)));
            std::filesystem::create_directories(directory);
            const auto path = directory / L"notes.md";
            FileStamp original;
            RequireStorage(SUCCEEDED(SaveDocument(path, L"original longer contents", false, nullptr, original)), "seed provider failure target");
            const std::wstring replacement = L"new source\r\n";
            const SaveRecoveryContext recovery{directory / L"state", {9, 2}, 19};
            ProviderSaveCheckpoint checkpoint{{recovery.dataDirectory}, failure};
            SetAtomicWriteFailureForTest(AtomicWriteFailure::ReplaceUnsupported);
            SetAtomicWriteHookForTest(ProviderSaveCheckpoint::Observe, &checkpoint);
            const auto clear = wil::scope_exit([]
            {
                SetAtomicWriteHookForTest(nullptr, nullptr);
                SetAtomicWriteFailureForTest(AtomicWriteFailure::None);
            });
            FileStamp saved  = original;
            RequireStorage(SaveDocument(path, replacement, false, &original, saved, false, nullptr, &recovery) == HRESULT_FROM_WIN32(ERROR_WRITE_FAULT) &&
                               saved == original && checkpoint.observed.protectedCalls == 1,
                           "failed non-atomic fallback never advances the saved baseline");
            RecoveryService restart;
            RequireStorage(SUCCEEDED(restart.Initialize(recovery.dataDirectory)) && SUCCEEDED(restart.WaitForSettlement(5000)),
                           "scan fallback recovery after interrupted mutation");
            const auto candidates = restart.TakeCandidates();
            RequireStorage(candidates.size() == 1 && candidates[0].snapshot.text == replacement && candidates[0].snapshot.originalPath == path &&
                               candidates[0].snapshot.selection == recovery.selection && candidates[0].snapshot.generation == recovery.generation,
                           "a failed fallback retains the exact recoverable source independently of partial target bytes");
        }
    });
    test("Storage.ProviderFallbackRechecksConflict",
         [&]
    {
        const auto directory = root / L"provider-conflict";
        std::filesystem::create_directories(directory);
        const auto path = directory / L"notes.md";
        FileStamp original;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"original", false, nullptr, original)), "seed provider conflict target");
        const SaveRecoveryContext recovery{directory / L"state", {0, 0}, 5};
        ProviderSaveCheckpoint checkpoint{{recovery.dataDirectory}, AtomicWriteFailure::None, true};
        SetAtomicWriteFailureForTest(AtomicWriteFailure::ReplaceUnsupported);
        SetAtomicWriteHookForTest(ProviderSaveCheckpoint::Observe, &checkpoint);
        const auto clear = wil::scope_exit([]
        {
            SetAtomicWriteHookForTest(nullptr, nullptr);
            SetAtomicWriteFailureForTest(AtomicWriteFailure::None);
        });
        FileStamp saved  = original;
        RequireStorage(SaveDocument(path, L"mine", false, &original, saved, false, nullptr, &recovery) == HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH) &&
                           SUCCEEDED(checkpoint.observed.result) && saved == original,
                       "fallback rejects a replacement introduced after atomic refusal");
        StoredDocument loaded;
        RequireStorage(SUCCEEDED(LoadDocument(path, loaded)) && loaded.text == L"external revision" && loaded.stamp == checkpoint.external &&
                           checkpoint.observed.protectedCalls == 0 && ProtectedSaveSnapshots(recovery.dataDirectory).empty(),
                       "the external revision is retained without creating a protection for a refused save");
    });
}
inline void RegisterStorageSafetyTests(const std::filesystem::path& root, const std::function<void(std::string_view, const std::function<void()>&)>& test)
{
    RegisterProviderFallbackTests(root, test);
    test("Storage.HardlinkSavePreservesAliasesAndProtectsBeforeMutation",
         [&]
    {
        const auto directory = root / L"hardlink-success";
        std::filesystem::create_directories(directory);
        const auto path = directory / L"notes.md", alias = directory / L"same-notes.md";
        FileStamp original;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"original\r\n", true, nullptr, original)), "seed linked document");
        RequireStorage(CreateHardLinkW(alias.c_str(), path.c_str(), nullptr), "create owned same-volume hardlink");
        const SaveRecoveryContext recovery{directory / L"state", {9, 2}, 42};
        LinkedSaveCheckpoint checkpoint{recovery.dataDirectory};
        SetAtomicWriteHookForTest(LinkedSaveCheckpoint::Observe, &checkpoint);
        const auto clear = wil::scope_exit([] { SetAtomicWriteHookForTest(nullptr, nullptr); });
        FileStamp saved;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"Revised 世界 😀\r\n", true, &original, saved, false, nullptr, &recovery)),
                       "save protected hardlinked document");
        RequireStorage(checkpoint.protectedCalls == 1 && SUCCEEDED(checkpoint.result) &&
                           checkpoint.observedBytes == "\xEF\xBB\xBF"
                                                       "original\r\n" &&
                           checkpoint.snapshots.size() == 1 && checkpoint.snapshots[0].text == L"Revised 世界 😀\r\n" &&
                           checkpoint.snapshots[0].originalPath == path && checkpoint.snapshots[0].bom &&
                           checkpoint.snapshots[0].selection == recovery.selection && checkpoint.snapshots[0].generation == recovery.generation,
                       "complete immutable recovery is durable while every original byte still exists");
        StoredDocument actual, shared;
        RequireStorage(SUCCEEDED(LoadDocument(path, actual)) && SUCCEEDED(LoadDocument(alias, shared)) && actual.text == L"Revised 世界 😀\r\n" && actual.bom &&
                           actual.stamp == shared.stamp && actual.stamp == saved && actual.stamp.volume == original.volume &&
                           actual.stamp.fileIndex == original.fileIndex && actual.stamp.fileIndexHigh == original.fileIndexHigh,
                       "all aliases retain the same full native identity, BOM, EOLs and admitted source");
        RequireStorage(ProtectedSaveSnapshots(recovery.dataDirectory).empty(), "successful flushed save retires only its independent checkpoint");
    });
    test("Storage.HardlinkFailuresRetainCompleteRecoveryAndBaseline",
         [&]
    {
        for (const auto fault : {AtomicWriteFailure::InPlaceWrite, AtomicWriteFailure::InPlacePartialWrite, AtomicWriteFailure::InPlaceFlush})
        {
            const auto directory = root / (L"hardlink-fault-" + std::to_wstring(static_cast<unsigned>(fault)));
            std::filesystem::create_directories(directory);
            const auto path = directory / L"notes.md", alias = directory / L"same-notes.md";
            FileStamp original;
            RequireStorage(SUCCEEDED(SaveDocument(path, L"original", false, nullptr, original)) && CreateHardLinkW(alias.c_str(), path.c_str(), nullptr),
                           "seed linked write-fault fixture");
            const SaveRecoveryContext recovery{directory / L"state", {3, 1}, 73};
            SetAtomicWriteFailureForTest(fault);
            const auto clear  = wil::scope_exit([] { SetAtomicWriteFailureForTest(AtomicWriteFailure::None); });
            FileStamp saved   = original;
            const auto result = SaveDocument(path, L"complete admitted replacement\r\n世界", true, &original, saved, false, nullptr, &recovery);
            RequireStorage(FAILED(result) && saved == original, "failed in-place write never publishes the caller's saved baseline");
            SetAtomicWriteFailureForTest(AtomicWriteFailure::None);
            const auto snapshots = ProtectedSaveSnapshots(recovery.dataDirectory);
            RequireStorage(snapshots.size() == 1 && snapshots[0].text == L"complete admitted replacement\r\n世界" && snapshots[0].bom &&
                               snapshots[0].originalPath == path && snapshots[0].selection == recovery.selection && snapshots[0].generation == 73,
                           "each failure retains all admitted source and recovery metadata, even after a partial target write");
            std::string primary, secondary;
            FileStamp a, b;
            RequireStorage(SUCCEEDED(ReadBytes(path, primary, &a)) && SUCCEEDED(ReadBytes(alias, secondary, &b)) && primary == secondary &&
                               a.fileIndex == original.fileIndex && a.fileIndexHigh == original.fileIndexHigh && a.volume == original.volume && a == b,
                           "failure preserves the shared object across every alias");
            if (fault == AtomicWriteFailure::InPlaceWrite)
                RequireStorage(primary == "original", "pre-write failure leaves original bytes intact");
            RecoveryService restart;
            RequireStorage(SUCCEEDED(restart.Initialize(recovery.dataDirectory)) && SUCCEEDED(restart.WaitForSettlement(5000)) && restart.Ready(),
                           "restart completes recovery scan");
            const auto candidates = restart.TakeCandidates();
            RequireStorage(candidates.size() == 1 && candidates[0].snapshot.text == snapshots[0].text && candidates[0].snapshot.generation == 73,
                           "ordinary restart offers the exact independent admitted version");
        }
    });
    test("Recovery.SaveProtectionSurvivesOrdinaryCoalescingAndRetirement",
         [&]
    {
        const auto directory = root / L"independent-save-protection";
        const RecoverySnapshot admitted{L"admitted source", root / L"notes.md", true, {8, 2}, 80};
        {
            SaveRecoveryProtection protection;
            RequireStorage(SUCCEEDED(protection.Admit(directory, admitted)), "admit independently leased save checkpoint");
            RecoveryService writer;
            RequireStorage(SUCCEEDED(writer.Initialize(directory)) && SUCCEEDED(writer.WaitForSettlement(5000)) && writer.Ready(), "start ordinary recovery");
            RequireStorage(writer.TakeCandidates().empty(), "active save lease is never offered as an abandoned session");
            RequireStorage(SUCCEEDED(writer.Submit(RecoverySnapshot{L"newer edits", {}, false, {0, 2}, 81}, true)) &&
                               SUCCEEDED(writer.WaitForSettlement(5000)) && SUCCEEDED(writer.Submit(std::nullopt, true)) &&
                               SUCCEEDED(writer.WaitForSettlement(5000)),
                           "ordinary newer checkpoint and clean retirement complete");
            writer.Close();
            const auto snapshots = ProtectedSaveSnapshots(directory);
            RequireStorage(snapshots.size() == 1 && snapshots[0].text == admitted.text && snapshots[0].generation == 80,
                           "coalescing and retiring the ordinary session never overwrites or deletes admitted save protection");
        }
        RecoveryService restart;
        RequireStorage(SUCCEEDED(restart.Initialize(directory)) && SUCCEEDED(restart.WaitForSettlement(5000)), "scan released protection after interruption");
        const auto candidates = restart.TakeCandidates();
        RequireStorage(candidates.size() == 1 && candidates[0].snapshot.text == admitted.text && candidates[0].snapshot.selection == admitted.selection,
                       "guard destruction retains a complete, discoverable recovery copy");
    });
    test("Storage.HardlinkAdmissionFailureNeverMutatesTarget",
         [&]
    {
        const auto directory = root / L"hardlink-admission";
        std::filesystem::create_directories(directory);
        const auto path = directory / L"notes.md", alias = directory / L"same.md";
        FileStamp original;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"retained", false, nullptr, original)) && CreateHardLinkW(alias.c_str(), path.c_str(), nullptr),
                       "seed admission target");
        FileStamp saved = original;
        RequireStorage(FAILED(SaveDocument(path, L"new source", false, &original, saved)), "hardlink save without recovery context is declined");
        const auto blocked = directory / L"blocked-state";
        RequireStorage(SUCCEEDED(WriteBytesAtomic(blocked, "a file blocks the recovery directory")), "seed unavailable recovery location");
        const SaveRecoveryContext unavailable{blocked, {0, 0}, 1}, invalid{directory / L"state", {1000, 0}, 2};
        RequireStorage(FAILED(SaveDocument(path, L"new source", false, &original, saved, false, nullptr, &unavailable)) &&
                           FAILED(SaveDocument(path, L"new source", false, &original, saved, false, nullptr, &invalid)),
                       "unavailable or invalid recovery fails admission");
        const auto fullDirectory = directory / L"full-state";
        std::filesystem::create_directories(fullDirectory / L"Recovery");
        for (unsigned index = 0; index < 512; ++index)
        {
            const auto leaf = fullDirectory / L"Recovery" / (L"unrelated-" + std::to_wstring(index));
            wil::unique_handle file(CreateFileW(leaf.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
            RequireStorage(static_cast<bool>(file), "seed the bounded recovery-directory admission fixture");
        }
        const SaveRecoveryContext full{fullDirectory, {0, 0}, 3};
        RequireStorage(SaveDocument(path, L"new source", false, &original, saved, false, nullptr, &full) == HRESULT_FROM_WIN32(ERROR_TOO_MANY_OPEN_FILES),
                       "full recovery-directory budget declines before target mutation");
        StoredDocument actual, shared;
        RequireStorage(saved == original && SUCCEEDED(LoadDocument(path, actual)) && SUCCEEDED(LoadDocument(alias, shared)) && actual.text == L"retained" &&
                           actual.stamp == original && shared.stamp == original,
                       "every admission failure preserves original bytes, all identities and caller baseline");
    });
    test("Storage.HardlinkSaveSuccessSurvivesBlockedRecoveryRetirement",
         [&]
    {
        const auto directory = root / L"hardlink-retirement";
        std::filesystem::create_directories(directory);
        const auto path = directory / L"notes.md", alias = directory / L"same.md";
        FileStamp original;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"original", false, nullptr, original)) && CreateHardLinkW(alias.c_str(), path.c_str(), nullptr),
                       "seed retirement fixture");
        const SaveRecoveryContext recovery{directory / L"state", {0, 4}, 101};
        struct Inspection
        {
            explicit Inspection(std::filesystem::path input) : directory(std::move(input))
            {
            }
            Inspection(const Inspection&)            = delete;
            Inspection& operator=(const Inspection&) = delete;
            std::filesystem::path directory;
            wil::unique_handle record;
            HRESULT result = E_UNEXPECTED;
        } inspection{recovery.dataDirectory};
        SetAtomicWriteHookForTest(
            [](AtomicWriteCheckpoint phase, const std::filesystem::path&, void* context) noexcept
        {
            if (phase != AtomicWriteCheckpoint::InPlaceProtected)
                return;
            auto& current = *static_cast<Inspection*>(context);
            // A test-only reader keeps the complete protection file but
            // denies its deletion. The production scanner omits live leases.
            try
            {
                for (const auto& entry : std::filesystem::directory_iterator(current.directory / L"Recovery"))
                    if (entry.path().extension() == L".rtd")
                        current.record.reset(
                            CreateFileW(entry.path().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
                current.result = current.record ? S_OK : E_FAIL;
            }
            catch (const std::bad_alloc&)
            {
                std::terminate();
            }
            catch (const std::exception&)
            {
                current.result = E_FAIL; // Test-hook ABI reports inspection failure.
            }
        },
            &inspection);
        const auto clear = wil::scope_exit([] { SetAtomicWriteHookForTest(nullptr, nullptr); });
        FileStamp saved;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"fully saved", false, &original, saved, false, nullptr, &recovery)) && SUCCEEDED(inspection.result),
                       "recovery retirement failure cannot turn completed storage into a failed save");
        inspection.record.reset();
        StoredDocument actual, shared;
        RequireStorage(SUCCEEDED(LoadDocument(path, actual)) && SUCCEEDED(LoadDocument(alias, shared)) && actual.text == L"fully saved" &&
                           actual.stamp == shared.stamp && actual.stamp == saved,
                       "successful known-byte stamp remains the new baseline");
        const auto snapshots = ProtectedSaveSnapshots(recovery.dataDirectory);
        RequireStorage(snapshots.size() == 1 && snapshots[0].text == actual.text && snapshots[0].generation == 101,
                       "blocked retirement retains an extra valid recovery copy");
    });
    test("Storage.NewHardlinkDuringStagingSelectsProtectedInPlaceSave",
         [&]
    {
        const auto directory = root / L"late-hardlink";
        std::filesystem::create_directories(directory);
        const auto path = directory / L"notes.md", alias = directory / L"late-alias.md";
        FileStamp original;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"original", false, nullptr, original)), "seed late-link target");
        const SaveRecoveryContext recovery{directory / L"state", {0, 3}, 94};
        LinkedSaveCheckpoint checkpoint{recovery.dataDirectory, alias};
        SetAtomicWriteHookForTest(LinkedSaveCheckpoint::Observe, &checkpoint);
        const auto clear = wil::scope_exit([] { SetAtomicWriteHookForTest(nullptr, nullptr); });
        FileStamp saved;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"new admitted source", false, &original, saved, false, nullptr, &recovery)) &&
                           checkpoint.stagedCalls == 1 && checkpoint.protectedCalls == 1 && SUCCEEDED(checkpoint.result),
                       "final staging check detects a new alias and reselects protected in-place writing");
        StoredDocument actual, shared;
        RequireStorage(SUCCEEDED(LoadDocument(path, actual)) && SUCCEEDED(LoadDocument(alias, shared)) && actual.text == L"new admitted source" &&
                           actual.stamp == shared.stamp && saved == actual.stamp && actual.stamp.fileIndex == original.fileIndex &&
                           actual.stamp.fileIndexHigh == original.fileIndexHigh,
                       "late-created alias receives the same admitted bytes without splitting the object");
    });
    test("Storage.SymbolicSavePreservesEntryAndResolvesFinalTarget",
         [&]
    {
        const auto directory = root / L"symbolic-save";
        std::filesystem::create_directories(directory);
        const auto target = directory / L"世界.md", link = directory / L"linked-notes.md";
        FileStamp original;
        RequireStorage(SUCCEEDED(SaveDocument(target, L"original", false, nullptr, original)), "seed symlink target");
        const auto created   = CreateSymbolicLinkW(link.c_str(), target.filename().c_str(), SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE);
        const auto linkError = GetLastError();
        RequireStorage(created, std::format("create owned relative symlink (Win32 {})", linkError).c_str());
        const auto removeLink = wil::scope_exit([&] { (void)DeleteFileW(link.c_str()); });
        struct SymlinkLeaseCheck
        {
            const std::filesystem::path* linkPath{};
            unsigned calls{};
            DWORD writeError{};
            static void Observe(AtomicWriteCheckpoint phase, const std::filesystem::path&, void* context) noexcept
            {
                if (phase != AtomicWriteCheckpoint::Staged)
                    return;
                auto& self = *static_cast<SymlinkLeaseCheck*>(context);
                ++self.calls;
                wil::unique_handle writer(
                    CreateFileW(self.linkPath->c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
                self.writeError = writer ? ERROR_SUCCESS : GetLastError();
            }
        } leaseCheck{&link};
        SetAtomicWriteHookForTest(SymlinkLeaseCheck::Observe, &leaseCheck);
        const auto clearHook = wil::scope_exit([] { SetAtomicWriteHookForTest(nullptr, nullptr); });
        FileStamp saved;
        RequireStorage(SUCCEEDED(SaveDocument(link, L"revised target\r\n", true, &original, saved)), "save final symlink target atomically");
        SetAtomicWriteHookForTest(nullptr, nullptr);
        RequireStorage(leaseCheck.calls == 1u && leaseCheck.writeError == ERROR_SHARING_VIOLATION,
                       "symlink target save holds a GENERIC_READ lease denying concurrent link writers");
        const auto attributes = GetFileAttributesW(link.c_str());
        StoredDocument actual, followed;
        RequireStorage(attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT) && SUCCEEDED(LoadDocument(target, actual)) &&
                           SUCCEEDED(LoadDocument(link, followed)) && actual.text == L"revised target\r\n" && actual.bom && actual.stamp == followed.stamp &&
                           actual.stamp == saved && (actual.stamp.fileIndex != original.fileIndex || actual.stamp.fileIndexHigh != original.fileIndexHigh),
                       "relative Unicode symlink remains intact while its target receives atomic replacement");
        const auto alias = directory / L"hardlinked-target.md";
        RequireStorage(CreateHardLinkW(alias.c_str(), target.c_str(), nullptr), "add hardlink to symlink target");
        const SaveRecoveryContext recovery{directory / L"state", {0, 4}, 111};
        const auto prior = saved;
        RequireStorage(SUCCEEDED(SaveDocument(link, L"shared target", false, &prior, saved, false, nullptr, &recovery)),
                       "symlink to hardlinked target selects protected save");
        RequireStorage(SUCCEEDED(LoadDocument(alias, actual)) && actual.text == L"shared target" && actual.stamp == saved &&
                           actual.stamp.fileIndex == prior.fileIndex && actual.stamp.fileIndexHigh == prior.fileIndexHigh &&
                           (GetFileAttributesW(link.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT),
                       "symbolic entry and hardlink target identity both survive");
    });
    test("Storage.StampMatchesFullNativeFileIdentity",
         [&]
    {
        const auto path = root / L"native-file-identity.md";
        FileStamp saved;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"Invented native identity fixture", false, nullptr, saved)), "seed native identity fixture");
        wil::unique_handle file(
            CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
        RequireStorage(bool(file), "open the native identity fixture");
        FILE_ID_INFO info{};
        if (GetFileInformationByHandleEx(file.get(), FileIdInfo, &info, sizeof(info)))
        {
            std::uint64_t low{}, high{};
            std::memcpy(&low, info.FileId.Identifier, sizeof(low));
            std::memcpy(&high, info.FileId.Identifier + sizeof(low), sizeof(high));
            if (info.VolumeSerialNumber != 0u)
            {
                RequireStorage(saved.volume == info.VolumeSerialNumber && saved.fileIndex == low && saved.fileIndexHigh == high,
                               "saved stamp retains the full 64-bit volume serial and 128-bit filesystem identifier");
            }
            else
            {
                RequireStorage(saved.volume != 0u && saved.fileIndex == low && saved.fileIndexHigh == high,
                               "saved stamp retains a derived non-zero volume fingerprint and 128-bit filesystem identifier when VolumeSerialNumber is zero");
            }
        }
        else
        {
            const auto fileIdError = GetLastError();
            RequireStorage(fileIdError == ERROR_INVALID_PARAMETER || fileIdError == ERROR_NOT_SUPPORTED || fileIdError == ERROR_INVALID_FUNCTION,
                           std::format("query the actual filesystem's full file ID (Win32 {})", fileIdError).c_str());
            BY_HANDLE_FILE_INFORMATION legacy{};
            RequireStorage(GetFileInformationByHandle(file.get(), &legacy) != FALSE, "fall back to BY_HANDLE_FILE_INFORMATION identity");
            const auto legacyIndex = (static_cast<std::uint64_t>(legacy.nFileIndexHigh) << 32u) | legacy.nFileIndexLow;
            if (legacy.dwVolumeSerialNumber != 0u)
            {
                RequireStorage(saved.volume == static_cast<std::uint64_t>(legacy.dwVolumeSerialNumber) && saved.fileIndex == legacyIndex &&
                                   saved.fileIndexHigh == 0u && saved.volume != 0u && saved.fileIndex != 0u,
                               "saved stamp retains the legacy 64-bit volume/file index when FileIdInfo is unsupported");
            }
            else
            {
                RequireStorage(saved.volume != 0u && saved.fileIndex == legacyIndex && saved.fileIndexHigh == 0u && saved.fileIndex != 0u,
                               "saved stamp retains a derived non-zero volume fingerprint and legacy file index when dwVolumeSerialNumber is zero");
                std::string reread;
                FileStamp reloaded;
                RequireStorage(SUCCEEDED(ReadBytes(path, reread, &reloaded)) && reloaded.volume == saved.volume && reloaded.fileIndex == saved.fileIndex &&
                                   reloaded.fileIndexHigh == 0u,
                               "repeated reads produce the same derived volume fingerprint and file index");
            }
        }
    });
    test("Storage.UnsupportedFilesReportKnownUnitCount",
         [&]
    {
        const auto path        = root / L"unsupported-units.md";
        constexpr auto scalars = DxUi::RichText::Document::MaximumUnits / 2u + 1u;
        std::string bytes;
        bytes.reserve(4u * scalars);
        for (std::size_t index = 0; index < scalars; ++index)
            bytes += "\xF0\x9F\x98\x80";
        RequireStorage(SUCCEEDED(WriteBytesAtomic(path, bytes)), "seed bounded UTF-8 whose decoded size exceeds capacity");
        StoredDocument document{L"Retained source", true, {}};
        std::size_t units{};
        RequireStorage(LoadDocument(path, document, &units) == HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE) && units == 2u * scalars &&
                           document.text == L"Retained source" && document.bom,
                       "capacity error reports exact UTF-16 units without changing the current document");
        RequireStorage(SUCCEEDED(WriteBytesAtomic(path, "\xFF\xFEtext")), "seed UTF-16 bytes in an unsupported file");
        RequireStorage(LoadDocument(path, document, &units) == HRESULT_FROM_WIN32(ERROR_NO_UNICODE_TRANSLATION) && units == 0 &&
                           document.text == L"Retained source" && document.bom,
                       "unsupported encoding remains a specific failure with no invented character count");
    });
    test("Storage.TimestampOnlyTouchDoesNotConflict",
         [&]
    {
        const auto path = root / L"timestamp-touch.md";
        FileStamp original;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"same source", false, nullptr, original)), "seed timestamp-only target");
        {
            wil::unique_handle file(CreateFileW(path.c_str(),
                                                FILE_WRITE_ATTRIBUTES,
                                                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                                nullptr,
                                                OPEN_EXISTING,
                                                FILE_ATTRIBUTE_NORMAL,
                                                nullptr));
            const auto later = original.modified + 100000000u;
            const FILETIME modified{static_cast<DWORD>(later), static_cast<DWORD>(later >> 32u)};
            RequireStorage(file && SetFileTime(file.get(), nullptr, nullptr, &modified), "touch the same file without changing bytes");
        }
        FileStamp touched;
        std::string bytes;
        RequireStorage(SUCCEEDED(ReadBytes(path, bytes, &touched)) && touched.modified != original.modified && touched.hash == original.hash,
                       "the touch really changed only metadata on the same object");
        FileStamp saved;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"new source", false, &original, saved)), "timestamp-only touch does not ask to overwrite");
    });
    test("Storage.SharedWriterReadAndSaveAsBaseline",
         [&]
    {
        const auto path  = root / L"shared-writer.md";
        const auto alias = root / L"shared-alias.md";
        const auto copy  = root / L"explicit-other-target.md";
        FileStamp original;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"original", false, nullptr, original)), "seed shared-reader target");
        {
            wil::unique_handle writer(CreateFileW(
                path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
            StoredDocument actual;
            RequireStorage(writer && SUCCEEDED(LoadDocument(path, actual)) && actual.text == L"original" && actual.stamp == original,
                           "a cooperative writer does not prevent a stable content read");
        }
        RequireStorage(SUCCEEDED(WriteBytesAtomic(path, "external")), "replace current target before Save As");
        RequireStorage(CreateHardLinkW(alias.c_str(), path.c_str(), nullptr), "create an owned alias of the current external object");
        FileStamp saved = original;
        RequireStorage(SaveDocument(alias, L"mine", false, &original, saved, true, &path) == HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH) && saved == original,
                       "Save As through an alias of a replaced current target still compares the original saved baseline");
        RequireStorage(SUCCEEDED(WriteBytesAtomic(copy, "other document")), "seed the explicitly chosen different destination");
        RequireStorage(SUCCEEDED(SaveDocument(copy, L"mine", false, &original, saved, true, &path)),
                       "Save As to an explicitly approved different object does not inherit the original target's conflict");
        StoredDocument source, destination;
        RequireStorage(SUCCEEDED(LoadDocument(path, source)) && source.text == L"external" && SUCCEEDED(LoadDocument(copy, destination)) &&
                           destination.text == L"mine" && destination.stamp == saved,
                       "the original external bytes remain while the separate copy publishes its own stamp");
    });
    test("Storage.RechecksIdentityAfterStaging",
         [&]
    {
        const auto path = root / L"stage-race.md";
        FileStamp original;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"original", false, nullptr, original)), "seed staging-race target");
        StorageCheckpoint checkpoint;
        checkpoint.phase = AtomicWriteCheckpoint::Staged;
        SetAtomicWriteHookForTest(StorageCheckpoint::Observe, &checkpoint);
        const auto clear  = wil::scope_exit([] { SetAtomicWriteHookForTest(nullptr, nullptr); });
        FileStamp saved   = original;
        const auto result = SaveDocument(path, L"mine", false, &original, saved);
        RequireStorage(checkpoint.calls == 1 && SUCCEEDED(checkpoint.result), "external edit occurs after staging");
        StoredDocument actual;
        RequireStorage(SUCCEEDED(LoadDocument(path, actual)), "read target after staging race");
        RequireStorage(result == HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH) && actual.text == L"external during staging" && saved == original,
                       "late external edit is preserved and unsuccessful save does not publish its stamp");
        for (const auto& entry : std::filesystem::directory_iterator(root))
            RequireStorage(entry.path().extension() != L".tmp", "late conflict removes only its owned staging file");
    });
    test("Storage.GuardsAcceptedObjectBeforePublishing",
         [&]
    {
        const auto path        = root / L"guarded-name.md";
        const auto earlierPath = root / L"guarded-name-earlier.md";
        FileStamp original;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"original", false, nullptr, original)), "seed guarded target");
        struct GuardControl
        {
            const std::filesystem::path* earlierPath;
            DWORD writerError{};
            HRESULT replacementStatus{E_UNEXPECTED};
            static void Observe(AtomicWriteCheckpoint phase, const std::filesystem::path& target, void* context) noexcept
            {
                if (phase != AtomicWriteCheckpoint::BeforeGuardedNameCheck)
                    return;
                auto& self = *static_cast<GuardControl*>(context);
                SetAtomicWriteHookForTest(nullptr, nullptr);
                wil::unique_handle writer(CreateFileW(target.c_str(),
                                                      GENERIC_WRITE,
                                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                                      nullptr,
                                                      OPEN_EXISTING,
                                                      FILE_ATTRIBUTE_NORMAL,
                                                      nullptr));
                self.writerError = writer ? ERROR_SUCCESS : GetLastError();
                if (! MoveFileExW(target.c_str(), self.earlierPath->c_str(), MOVEFILE_WRITE_THROUGH))
                {
                    self.replacementStatus = HRESULT_FROM_WIN32(GetLastError());
                    return;
                }
                self.replacementStatus = WriteBytesAtomic(target, "replacement");
            }
        } control{&earlierPath};
        SetAtomicWriteHookForTest(GuardControl::Observe, &control);
        const auto clear  = wil::scope_exit([] { SetAtomicWriteHookForTest(nullptr, nullptr); });
        auto saved        = original;
        const auto status = SaveDocument(path, L"pending", false, &original, saved);
        std::string earlier, current;
        RequireStorage(control.writerError == ERROR_SHARING_VIOLATION && SUCCEEDED(control.replacementStatus),
                       "guard denies in-place writes and the fixture can change the pathname");
        RequireStorage(status == HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH) && saved == original && SUCCEEDED(ReadBytes(path, current)) &&
                           current == "replacement" && SUCCEEDED(ReadBytes(earlierPath, earlier)) && earlier == "original",
                       "final name check preserves both the replacement and the guarded original");
    });
    test("Storage.NewSaveRefusesCompetingCreation",
         [&]
    {
        const auto path = root / L"new-save-race.md";
        StorageCheckpoint checkpoint;
        checkpoint.phase = AtomicWriteCheckpoint::Staged;
        SetAtomicWriteHookForTest(StorageCheckpoint::Observe, &checkpoint);
        const auto clear = wil::scope_exit([] { SetAtomicWriteHookForTest(nullptr, nullptr); });
        FileStamp saved;
        const auto status = SaveDocument(path, L"pending", false, nullptr, saved);
        std::string current;
        RequireStorage(checkpoint.calls == 1 && SUCCEEDED(checkpoint.result) && status == HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH) && ! saved.exists &&
                           SUCCEEDED(ReadBytes(path, current)) && current == "external during staging",
                       "a competing creation keeps its bytes and the new save retains its pending state");
    });
    test("Storage.PublishedSaveDoesNotDependOnContentReadback",
         [&]
    {
        const auto path = root / L"published-save.md";
        FileStamp original;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"original", false, nullptr, original)), "seed publication target");
        StorageCheckpoint checkpoint;
        checkpoint.phase = AtomicWriteCheckpoint::Published;
        SetAtomicWriteHookForTest(StorageCheckpoint::Observe, &checkpoint);
        const auto clear = wil::scope_exit([] { SetAtomicWriteHookForTest(nullptr, nullptr); });
        FileStamp saved;
        const auto result = SaveDocument(path, L"published", false, &original, saved);
        RequireStorage(checkpoint.calls == 1 && SUCCEEDED(checkpoint.result), "external handle denies content read after publication");
        checkpoint.lock.reset();
        StoredDocument actual;
        RequireStorage(SUCCEEDED(LoadDocument(path, actual)) && actual.text == L"published", "the admitted write really was published");
        RequireStorage(SUCCEEDED(result) && saved == actual.stamp, "published save returns its exact owned-write stamp without reopening content");
        FileStamp next;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"next", false, &saved, next)), "next save accepts the successful preceding baseline");
    });
    test("Storage.ReplacementIdentityDetectsEqualBytesAndTimestamp",
         [&]
    {
        const auto path        = root / L"replaced-identity.md";
        const auto replacement = root / L"other-identity.md";
        FileStamp original;
        RequireStorage(SUCCEEDED(SaveDocument(path, L"same", false, nullptr, original)), "seed identity target");
        RequireStorage(SUCCEEDED(WriteBytesAtomic(replacement, "same")), "seed a different file object with equal bytes");
        {
            wil::unique_handle file(CreateFileW(replacement.c_str(),
                                                FILE_WRITE_ATTRIBUTES,
                                                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                                nullptr,
                                                OPEN_EXISTING,
                                                FILE_ATTRIBUTE_NORMAL,
                                                nullptr));
            const FILETIME modified{static_cast<DWORD>(original.modified), static_cast<DWORD>(original.modified >> 32u)};
            RequireStorage(file && SetFileTime(file.get(), nullptr, nullptr, &modified), "give the replacement the exact saved timestamp");
        }
        RequireStorage(MoveFileExW(replacement.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH), "replace the target object");
        FileStamp saved = original;
        RequireStorage(SaveDocument(path, L"mine", false, &original, saved) == HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH) && saved == original,
                       "a different target object requires a conflict decision even with matching bytes, size and timestamp");
        StoredDocument actual;
        RequireStorage(SUCCEEDED(LoadDocument(path, actual)) && actual.text == L"same", "replacement bytes remain unchanged");
    });
    test("Storage.PublishedTimestampRefreshPreservesIdentityAndGuardsReplacement",
         [&]
    {
        // Leave room for the session lease name under the local SDK evidence root.
        const auto directory = root / L"mtime";
        std::filesystem::create_directories(directory);

        // 1. Same-object post-publication SetFileTime shift (simulating SMB server mtime update)
        //    refreshes WriteBytesAtomic's returned stamp without reading content.
        struct ShiftHook
        {
            std::filesystem::path expectedPath;
            unsigned calls{};
            std::uint64_t shiftedModified{};
            bool ok{};
            static void Observe(AtomicWriteCheckpoint phase, const std::filesystem::path& hookPath, void* context) noexcept
            {
                auto& self = *static_cast<ShiftHook*>(context);
                if (phase != AtomicWriteCheckpoint::BeforeTimestampRefresh || hookPath != self.expectedPath)
                    return;
                ++self.calls;
                wil::unique_handle target(CreateFileW(hookPath.c_str(),
                                                      FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES,
                                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                                      nullptr,
                                                      OPEN_EXISTING,
                                                      FILE_ATTRIBUTE_NORMAL,
                                                      nullptr));
                if (! target)
                    return;
                BY_HANDLE_FILE_INFORMATION info{};
                if (! GetFileInformationByHandle(target.get(), &info))
                    return;
                const auto currentTime = (static_cast<std::uint64_t>(info.ftLastWriteTime.dwHighDateTime) << 32u) | info.ftLastWriteTime.dwLowDateTime;
                const auto shiftedTime = currentTime + 20000000ull;
                const FILETIME shiftedFt{static_cast<DWORD>(shiftedTime), static_cast<DWORD>(shiftedTime >> 32u)};
                if (! SetFileTime(target.get(), nullptr, nullptr, &shiftedFt))
                    return;
                BY_HANDLE_FILE_INFORMATION readback{};
                if (! GetFileInformationByHandle(target.get(), &readback))
                    return;
                self.shiftedModified = (static_cast<std::uint64_t>(readback.ftLastWriteTime.dwHighDateTime) << 32u) | readback.ftLastWriteTime.dwLowDateTime;
                self.ok              = self.shiftedModified != currentTime;
            }
        };

        const auto clearHooks = wil::scope_exit([]
        {
            SetAtomicWriteHookForTest(nullptr, nullptr);
            SetAtomicWriteFailureForTest(AtomicWriteFailure::None);
        });

        {
            const auto atomicPath = directory / L"atomic-shift.md";
            ShiftHook hook{atomicPath};
            SetAtomicWriteHookForTest(ShiftHook::Observe, &hook);
            FileStamp atomicSaved;
            RequireStorage(SUCCEEDED(SaveDocument(atomicPath, L"atomic shift content", true, nullptr, atomicSaved)) && hook.calls == 1 && hook.ok,
                           "atomic publication runs post-rename timestamp shift hook");
            SetAtomicWriteHookForTest(nullptr, nullptr);
            StoredDocument loadedAtomic;
            RequireStorage(SUCCEEDED(LoadDocument(atomicPath, loadedAtomic)) && atomicSaved.modified == hook.shiftedModified &&
                               loadedAtomic.stamp == atomicSaved,
                           "WriteBytesAtomic refreshes post-rename modified timestamp on the same object");
            FileStamp atomicNext;
            RequireStorage(SUCCEEDED(SaveDocument(atomicPath, L"atomic follow-up", true, &atomicSaved, atomicNext)),
                           "subsequent save accepts refreshed stamp without false conflict");
        }

        // 2. Same-object post-flush SetFileTime shift inside SaveProtectedDocument
        //    (provider fallback) refreshes the returned stamp after closing the handle.
        {
            const auto protectedPath = directory / L"protected-shift.md";
            FileStamp protectedOriginal;
            RequireStorage(SUCCEEDED(SaveDocument(protectedPath, L"initial protected", false, nullptr, protectedOriginal)),
                           "seed protected timestamp refresh target");
            const SaveRecoveryContext recovery{directory / L"protected-state", {0, 0}, 77};
            ShiftHook hook{protectedPath};
            SetAtomicWriteFailureForTest(AtomicWriteFailure::ReplaceUnsupported);
            SetAtomicWriteHookForTest(ShiftHook::Observe, &hook);
            FileStamp protectedSaved;
            RequireStorage(SUCCEEDED(SaveDocument(protectedPath, L"revised protected", false, &protectedOriginal, protectedSaved, false, nullptr, &recovery)) &&
                               hook.calls == 1 && hook.ok,
                           "protected fallback runs post-flush timestamp shift hook");
            SetAtomicWriteHookForTest(nullptr, nullptr);
            SetAtomicWriteFailureForTest(AtomicWriteFailure::None);
            StoredDocument loadedProtected;
            RequireStorage(SUCCEEDED(LoadDocument(protectedPath, loadedProtected)) && protectedSaved.modified == hook.shiftedModified &&
                               loadedProtected.stamp == protectedSaved && protectedSaved.volume == protectedOriginal.volume &&
                               protectedSaved.fileIndex == protectedOriginal.fileIndex && protectedSaved.fileIndexHigh == protectedOriginal.fileIndexHigh,
                           "SaveProtectedDocument refreshes post-close modified timestamp while keeping file identity");
            FileStamp protectedNext;
            RequireStorage(SUCCEEDED(SaveDocument(protectedPath, L"protected follow-up", false, &protectedSaved, protectedNext)),
                           "subsequent save after protected fallback accepts refreshed stamp");
        }

        // 3. Replacing target with a different file object of equal size during
        //    BeforeTimestampRefresh must NOT adopt the foreign timestamp or identity.
        {
            struct ForeignReplaceHook
            {
                std::filesystem::path replacement;
                unsigned calls{};
                bool moved{};
                static void Observe(AtomicWriteCheckpoint phase, const std::filesystem::path& hookPath, void* context) noexcept
                {
                    if (phase != AtomicWriteCheckpoint::BeforeTimestampRefresh)
                        return;
                    auto& self = *static_cast<ForeignReplaceHook*>(context);
                    ++self.calls;
                    SetAtomicWriteHookForTest(nullptr, nullptr);
                    self.moved = MoveFileExW(self.replacement.c_str(), hookPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
                }
            };
            const auto targetPath  = directory / L"foreign-replace-target.md";
            const auto foreignPath = directory / L"foreign-replace-other.md";
            FileStamp foreignSeed;
            RequireStorage(SUCCEEDED(WriteBytesAtomic(foreignPath, "equal-size!", nullptr, &foreignSeed)), "seed equal-size foreign replacement");
            {
                wil::unique_handle f(CreateFileW(foreignPath.c_str(),
                                                 FILE_WRITE_ATTRIBUTES,
                                                 FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                                 nullptr,
                                                 OPEN_EXISTING,
                                                 FILE_ATTRIBUTE_NORMAL,
                                                 nullptr));
                const auto laterTime = foreignSeed.modified + 200000000ull;
                const FILETIME laterFt{static_cast<DWORD>(laterTime), static_cast<DWORD>(laterTime >> 32u)};
                RequireStorage(f && SetFileTime(f.get(), nullptr, nullptr, &laterFt), "give foreign replacement a distinct timestamp");
            }
            ForeignReplaceHook hook{foreignPath};
            SetAtomicWriteHookForTest(ForeignReplaceHook::Observe, &hook);
            FileStamp savedTarget;
            RequireStorage(SUCCEEDED(SaveDocument(targetPath, L"equal-bytes", false, nullptr, savedTarget)) && hook.calls == 1 && hook.moved,
                           "atomic save completes before concurrent foreign replacement race");
            SetAtomicWriteHookForTest(nullptr, nullptr);
            StoredDocument observedForeign;
            RequireStorage(SUCCEEDED(LoadDocument(targetPath, observedForeign)) && observedForeign.stamp != savedTarget,
                           "published stamp refuses to adopt foreign object's identity or timestamp");
            FileStamp rejected = savedTarget;
            RequireStorage(SaveDocument(targetPath, L"next edit", false, &savedTarget, rejected) == HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH) &&
                               rejected == savedTarget,
                           "subsequent save detects foreign replacement conflict rather than silent overwrite");
        }

        // 4. Mutating target bytes to a different size during BeforeTimestampRefresh
        //    must NOT adopt the external mutation's timestamp or size.
        {
            struct SizeMutateHook
            {
                unsigned calls{};
                std::uint64_t mutatedModified{};
                bool ok{};
                static void Observe(AtomicWriteCheckpoint phase, const std::filesystem::path& hookPath, void* context) noexcept
                {
                    if (phase != AtomicWriteCheckpoint::BeforeTimestampRefresh)
                        return;
                    auto& self = *static_cast<SizeMutateHook*>(context);
                    ++self.calls;
                    SetAtomicWriteHookForTest(nullptr, nullptr);
                    wil::unique_handle target(CreateFileW(hookPath.c_str(),
                                                          FILE_READ_ATTRIBUTES | FILE_WRITE_DATA | FILE_WRITE_ATTRIBUTES,
                                                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                                          nullptr,
                                                          OPEN_EXISTING,
                                                          FILE_ATTRIBUTE_NORMAL,
                                                          nullptr));
                    if (! target)
                        return;
                    BY_HANDLE_FILE_INFORMATION before{};
                    if (! GetFileInformationByHandle(target.get(), &before))
                        return;
                    const auto laterTime =
                        ((static_cast<std::uint64_t>(before.ftLastWriteTime.dwHighDateTime) << 32u) | before.ftLastWriteTime.dwLowDateTime) + 100000000ull;
                    const char extra[] = "external-extra-bytes";
                    DWORD written{};
                    LARGE_INTEGER endPos{};
                    if (! SetFilePointerEx(target.get(), LARGE_INTEGER{}, &endPos, FILE_END) ||
                        ! WriteFile(target.get(), extra, static_cast<DWORD>(sizeof(extra) - 1u), &written, nullptr) || ! FlushFileBuffers(target.get()))
                        return;
                    const FILETIME laterFt{static_cast<DWORD>(laterTime), static_cast<DWORD>(laterTime >> 32u)};
                    if (! SetFileTime(target.get(), nullptr, nullptr, &laterFt))
                        return;
                    BY_HANDLE_FILE_INFORMATION after{};
                    if (! GetFileInformationByHandle(target.get(), &after))
                        return;
                    self.mutatedModified = (static_cast<std::uint64_t>(after.ftLastWriteTime.dwHighDateTime) << 32u) | after.ftLastWriteTime.dwLowDateTime;
                    self.ok              = self.mutatedModified != 0u;
                }
            };
            const auto mutatePath = directory / L"size-mutate.md";
            SizeMutateHook hook;
            SetAtomicWriteHookForTest(SizeMutateHook::Observe, &hook);
            FileStamp savedShort;
            RequireStorage(SUCCEEDED(SaveDocument(mutatePath, L"short", false, nullptr, savedShort)) && hook.calls == 1 && hook.ok,
                           "atomic save runs external size-mutation hook");
            SetAtomicWriteHookForTest(nullptr, nullptr);
            StoredDocument observedMutated;
            RequireStorage(SUCCEEDED(LoadDocument(mutatePath, observedMutated)) && savedShort.size == 5u && observedMutated.stamp.size > 5u &&
                               savedShort.modified != hook.mutatedModified,
                           "published stamp rejects refresh when target byte size changed");
            FileStamp rejected = savedShort;
            RequireStorage(SaveDocument(mutatePath, L"next edit", false, &savedShort, rejected) == HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH) &&
                               rejected == savedShort,
                           "subsequent save detects external size change rather than masking conflict");
        }
    });
    test("Storage.ImageFileReadAndWatchOnCurrentRoot",
         [&]
    {
        const auto directory = std::filesystem::absolute(root / L"image-root-read").lexically_normal();
        std::filesystem::create_directories(directory);
        const auto imageFile             = directory / L"sample.bin";
        constexpr std::string_view bytes = "BMP-FIXTURE-1234";
        RequireStorage(SUCCEEDED(WriteBytesAtomic(imageFile, bytes)), "seed owned image fixture under current root");
        std::string actual;
        RequireStorage(SUCCEEDED(ReadImageFileBytes(imageFile.native(), actual)) && actual == bytes,
                       "ReadImageFileBytes succeeds with exact bytes under current root");
        wil::unique_handle watchedDirectory;
        RequireStorage(SUCCEEDED(OpenImageDirectoryForNotifications(directory.native(), watchedDirectory)) && static_cast<bool>(watchedDirectory),
                       "OpenImageDirectoryForNotifications opens handle under current root");
        const auto renamed = std::filesystem::absolute(root / L"image-root-renamed").lexically_normal();
        std::filesystem::remove_all(renamed);
        RequireStorage(MoveFileExW(directory.c_str(), renamed.c_str(), 0u) != FALSE, "a watched image folder can be renamed");
        RequireStorage(MoveFileExW(renamed.c_str(), directory.c_str(), 0u) != FALSE, "restore the watched image folder name");
    });
}
} // namespace RedTilde::Testing

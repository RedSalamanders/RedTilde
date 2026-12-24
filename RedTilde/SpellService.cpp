#include "SpellService.h"
#include "Common/TextUtilities.h"
#include "Common/WinSpellProvider.h"
#include <DxUi/Failure.h>
#include <algorithm>
#include <chrono>
#include <new>
#include <utility>

namespace RedTilde
{
namespace
{
[[nodiscard]] std::wstring BuildSuggestCacheKey(const std::vector<std::wstring>& languages, std::wstring_view word, std::uint64_t dictionaryGeneration)
{
    std::wstring normalizedWord;
    if (! TryNormalizeUnicodeNfc(word, normalizedWord))
        normalizedWord.assign(word);
    std::wstring key;
    for (const auto& tag : languages)
    {
        key.append(tag);
        key.push_back(L',');
    }
    key.push_back(L'|');
    key.append(std::to_wstring(dictionaryGeneration));
    key.push_back(L'|');
    key.append(normalizedWord);
    return key;
}
} // namespace

SpellService::~SpellService() noexcept
{
    Detach();
    Stop();
}

void SpellService::Initialize(HWND window, UINT readyMessage) noexcept
{
    std::lock_guard lock(_state->mutex);
    _state->window       = window;
    _state->readyMessage = readyMessage;
    _state->closing      = false;
    if (! _state->threadLaunched)
        _state->phase = WorkerPhase::Idle;
}

#if defined(ENABLE_TESTS)
void SpellService::SetProviderForTest(std::shared_ptr<ISpellProvider> provider) noexcept
{
    std::lock_guard lock(_state->mutex);
    _state->providerOverride = std::move(provider);
    _state->suggestCache.Clear();
    _state->cachedInstalledLanguages.clear();
    _state->installedLanguagesEnumerated = false;
}
#endif

HRESULT SpellService::EnsureWorkerStartedLocked() noexcept
{
    if (_state->closing)
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    if (_state->threadLaunched)
        return S_OK;

    if (! _state->stopEvent)
    {
        _state->stopEvent.reset(CreateEventW(nullptr, TRUE, FALSE, nullptr));
        if (! _state->stopEvent)
            return HRESULT_FROM_WIN32(GetLastError());
    }
    if (! _state->workEvent)
    {
        _state->workEvent.reset(CreateEventW(nullptr, FALSE, FALSE, nullptr));
        if (! _state->workEvent)
            return HRESULT_FROM_WIN32(GetLastError());
    }

    ProcessWorkLease lease;
    const HRESULT admission = ProcessWork::Acquire(lease);
    if (FAILED(admission))
        return admission;

    auto ctx = std::unique_ptr<WorkerStartContext>(new (std::nothrow) WorkerStartContext(_state, std::move(lease)));
    if (! ctx)
        DxUi::Failure::FailAllocation();

    _state->phase = WorkerPhase::Initializing;
    wil::unique_handle handle(CreateThread(nullptr, 0u, &SpellService::WorkerProc, ctx.get(), 0u, nullptr));
    if (! handle)
    {
        const DWORD err = GetLastError();
        _state->phase   = WorkerPhase::Stopped;
        return HRESULT_FROM_WIN32(err ? err : ERROR_NOT_ENOUGH_MEMORY);
    }
    (void)ctx.release();
    _state->threadLaunched = true;
    return S_OK;
}

HRESULT SpellService::SubmitCheck(SpellCheckRequest request) noexcept
try
{
    std::lock_guard lock(_state->mutex);
    if (_state->closing)
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);

    const HRESULT startHr = EnsureWorkerStartedLocked();
    if (FAILED(startHr))
        return startHr;

    if (_state->acceptedCheck && _state->acceptedCheck->Matches(request.key))
        return S_FALSE;
    ++_state->nextCheckSeq;
    _state->acceptedCheck = request.key;
    _state->completedCheck.reset();
    _state->pendingCheck = std::move(request);
    (void)SetEvent(_state->workEvent.get());
    return S_OK;
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}

bool SpellService::HasMatchingCheck(const SpellRequestKey& key) const noexcept
{
    std::lock_guard lock(_state->mutex);
    return _state->acceptedCheck && _state->acceptedCheck->Matches(key);
}

HRESULT SpellService::SuggestSyncBounded(const std::vector<std::wstring>& languages,
                                         std::wstring_view word,
                                         std::uint64_t dictionaryGeneration,
                                         std::size_t maxSuggestions,
                                         std::vector<std::wstring>& outSuggestions,
                                         DWORD timeoutMs) noexcept
try
{
    outSuggestions.clear();
    if (word.empty() || maxSuggestions == 0u || languages.empty())
        return S_OK;

    const std::wstring cacheKey = BuildSuggestCacheKey(languages, word, dictionaryGeneration);

    std::shared_ptr<PendingSuggest> req;
    {
        std::lock_guard lock(_state->mutex);
        if (_state->closing)
            return HRESULT_FROM_WIN32(ERROR_CANCELLED);
        if (_state->suggestCache.TryGet(cacheKey, outSuggestions))
        {
            if (outSuggestions.size() > maxSuggestions)
                outSuggestions.resize(maxSuggestions);
            return S_OK;
        }
        const HRESULT startHr = EnsureWorkerStartedLocked();
        if (FAILED(startHr))
            return startHr;

        req                    = std::make_shared<PendingSuggest>();
        req->id                = ++_state->nextSuggestId;
        req->languages         = languages;
        req->word              = std::wstring(word);
        req->cacheKey          = cacheKey;
        req->maxSuggestions    = std::max(maxSuggestions, MaximumReviewSuggestions);
        _state->pendingSuggest = req;
        (void)SetEvent(_state->workEvent.get());
    }

    std::unique_lock waitLock(_state->mutex);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    (void)_state->suggestCv.wait_until(waitLock, deadline, [&] { return req->done || _state->closing; });
    if (! req->done)
        return HRESULT_FROM_WIN32(ERROR_TIMEOUT);

    outSuggestions = req->suggestions;
    if (outSuggestions.size() > maxSuggestions)
        outSuggestions.resize(maxSuggestions);
    return S_OK;
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}

std::uint64_t SpellService::RequestReviewSuggestions(const std::vector<std::wstring>& languages,
                                                     std::wstring_view word,
                                                     std::uint64_t dictionaryGeneration) noexcept
try
{
    if (word.empty() || languages.empty())
        return 0u;

    auto key = BuildSuggestCacheKey(languages, word, dictionaryGeneration);
    std::lock_guard lock(_state->mutex);
    if (_state->closing)
        return 0u;

    std::vector<std::wstring> cached;
    if (_state->suggestCache.TryGet(key, cached))
    {
        _state->pendingReviewSuggest.reset();
        _state->reviewSuggestId        = ++_state->nextSuggestId;
        _state->completedReviewSuggest = SpellReviewSuggestions{_state->reviewSuggestId, std::move(cached)};
        NotifyLocked(*_state);
        return _state->reviewSuggestId;
    }

    if (FAILED(EnsureWorkerStartedLocked()))
        return 0u;

    auto request       = std::make_shared<PendingSuggest>();
    request->id        = ++_state->nextSuggestId;
    request->languages = languages;
    request->word.assign(word);
    request->cacheKey       = std::move(key);
    request->maxSuggestions = MaximumReviewSuggestions;
    request->review         = true;
    _state->reviewSuggestId = request->id;
    _state->completedReviewSuggest.reset();
    _state->pendingReviewSuggest = std::move(request);
    (void)SetEvent(_state->workEvent.get());
    return _state->reviewSuggestId;
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}

std::optional<SpellReviewSuggestions> SpellService::TakeReviewSuggestions() noexcept
{
    std::lock_guard lock(_state->mutex);
    if (_state->completedReviewSuggest)
        _state->reviewSuggestId = 0u;
    return std::exchange(_state->completedReviewSuggest, std::nullopt);
}

void SpellService::CancelReviewSuggestions() noexcept
{
    std::lock_guard lock(_state->mutex);
    _state->pendingReviewSuggest.reset();
    _state->completedReviewSuggest.reset();
    _state->reviewSuggestId = 0u;
}

HRESULT SpellService::RequestInstalledLanguages() noexcept
{
    std::lock_guard lock(_state->mutex);
    if (_state->closing)
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    if (_state->installedLanguagesEnumerated || _state->pendingEnumerateLanguages || _state->enumeratingLanguages)
        return S_FALSE;
    const HRESULT start = EnsureWorkerStartedLocked();
    if (FAILED(start))
        return start;
    _state->pendingEnumerateLanguages = true;
    (void)SetEvent(_state->workEvent.get());
    return S_OK;
}

std::optional<std::vector<std::wstring>> SpellService::TakeInstalledLanguages() noexcept
try
{
    std::lock_guard lock(_state->mutex);
    if (! std::exchange(_state->languageUpdatePending, false))
        return std::nullopt;
    return _state->cachedInstalledLanguages;
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}

std::optional<SpellCheckResult> SpellService::TakeResult() noexcept
{
    std::lock_guard lock(_state->mutex);
    if (_state->completedCheck)
        _state->acceptedCheck.reset();
    return std::exchange(_state->completedCheck, std::nullopt);
}

void SpellService::Stop() noexcept
{
    std::lock_guard lock(_state->mutex);
    _state->closing = true;
    _state->pendingCheck.reset();
    _state->completedCheck.reset();
    _state->acceptedCheck.reset();
    _state->pendingSuggest.reset();
    _state->pendingReviewSuggest.reset();
    _state->completedReviewSuggest.reset();
    _state->reviewSuggestId           = 0u;
    _state->languageUpdatePending     = false;
    _state->pendingEnumerateLanguages = false;
    if (_state->threadLaunched)
    {
        if (_state->phase != WorkerPhase::Stopped)
            _state->phase = WorkerPhase::Closing;
        if (_state->stopEvent)
            (void)SetEvent(_state->stopEvent.get());
        if (_state->workEvent)
            (void)SetEvent(_state->workEvent.get());
    }
    else
    {
        _state->phase = WorkerPhase::Stopped;
    }
    _state->suggestCv.notify_all();
}

void SpellService::Detach() noexcept
{
    std::lock_guard lock(_state->mutex);
    _state->window       = nullptr;
    _state->readyMessage = 0u;
}

void SpellService::NotifyLocked(const SharedState& state) noexcept
{
    if (state.window && state.readyMessage)
        (void)PostMessageW(state.window, state.readyMessage, 0u, 0);
}

bool SpellService::Busy() const noexcept
{
    std::lock_guard lock(_state->mutex);
    return _state->pendingCheck.has_value() || _state->pendingSuggest != nullptr || _state->reviewSuggestId != 0u || _state->phase == WorkerPhase::Checking ||
           _state->pendingEnumerateLanguages || _state->enumeratingLanguages || _state->completedCheck.has_value();
}

bool SpellService::Finished() const noexcept
{
    std::lock_guard lock(_state->mutex);
    return ! _state->threadLaunched || _state->phase == WorkerPhase::Stopped;
}

SpellService::WorkerPhase SpellService::Phase() const noexcept
{
    std::lock_guard lock(_state->mutex);
    return _state->phase;
}

DWORD WINAPI SpellService::WorkerProc(void* context) noexcept
{
    // Declare lease BEFORE COM apartment & WinSpellProvider so COM uninitializes before ProcessWorkLease releases.
    ProcessWorkLease lease = std::move(static_cast<WorkerStartContext*>(context)->lease);
    const std::unique_ptr<WorkerStartContext> startCtx(static_cast<WorkerStartContext*>(context));
    const std::shared_ptr<SharedState> state = startCtx->state;
    (void)lease;

    {
        const HRESULT comHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        const auto comScope = wil::scope_exit([comHr]() noexcept
        {
            if (SUCCEEDED(comHr))
                CoUninitialize();
        });
        const DxUi::Failure::Scope failureScope;
        RunWorkerLoop(*state);
    }

    std::lock_guard lock(state->mutex);
    state->phase = WorkerPhase::Stopped;
    state->suggestCv.notify_all();
    NotifyLocked(*state);
    return 0u;
}

void SpellService::RunWorkerLoop(SharedState& state) noexcept
try
{
    WinSpellProvider defaultWinProvider;
    const auto resetProvider = wil::scope_exit([&]() noexcept { defaultWinProvider.ResetComObjects(); });

    for (;;)
    {
        std::optional<SpellCheckRequest> checkReq;
        std::uint64_t checkSeq{};
        std::shared_ptr<PendingSuggest> suggestReq;
        bool enumerateReq{};
        std::shared_ptr<ISpellProvider> overrideProvider;

        {
            std::lock_guard lock(state.mutex);
            if (state.closing)
                break;
            overrideProvider = state.providerOverride;
            if (state.pendingSuggest || state.pendingReviewSuggest)
            {
                suggestReq = TakePendingSuggestionLocked(state);
            }
            else if (state.pendingEnumerateLanguages)
            {
                state.pendingEnumerateLanguages = false;
                state.enumeratingLanguages      = true;
                enumerateReq                    = true;
            }
            else if (state.pendingCheck)
            {
                checkReq    = std::exchange(state.pendingCheck, std::nullopt);
                checkSeq    = state.nextCheckSeq;
                state.phase = WorkerPhase::Checking;
            }
            else
            {
                state.phase = WorkerPhase::Idle;
            }
        }

        ISpellProvider& activeProvider = overrideProvider ? *overrideProvider : static_cast<ISpellProvider&>(defaultWinProvider);
        if (suggestReq)
        {
            ProcessSuggest(state, activeProvider, suggestReq);
            continue;
        }
        if (enumerateReq)
        {
            EnumerateLanguages(state, activeProvider, true);
            continue;
        }
        if (checkReq)
        {
            ProcessCheck(state, activeProvider, *checkReq, checkSeq);
            continue;
        }

        HANDLE waits[2]{state.stopEvent.get(), state.workEvent.get()};
        const DWORD waitRes = MsgWaitForMultipleObjectsEx(2u, waits, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (waitRes == WAIT_OBJECT_0 + 2u)
        {
            MSG message{};
            while (PeekMessageW(&message, nullptr, 0u, 0u, PM_REMOVE))
            {
                (void)TranslateMessage(&message);
                (void)DispatchMessageW(&message);
            }
            continue;
        }
        if (waitRes != WAIT_OBJECT_0 + 1u)
            break;
    }
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}
catch (const std::exception&)
{
    DxUi::Failure::FailUnexpected();
}

std::shared_ptr<SpellService::PendingSuggest> SpellService::TakePendingSuggestionLocked(SharedState& state) noexcept
{
    if (state.pendingSuggest)
        return std::exchange(state.pendingSuggest, nullptr);
    return std::exchange(state.pendingReviewSuggest, nullptr);
}

void SpellService::ProcessSuggest(SharedState& state, ISpellProvider& provider, const std::shared_ptr<PendingSuggest>& req) noexcept
try
{
    std::vector<std::wstring> merged;
    std::vector<std::wstring> perLang;
    for (const auto& tag : req->languages)
    {
        if (provider.CheckAvailability(tag) != ProviderAvailability::Ready)
            continue;
        perLang.clear();
        if (SUCCEEDED(provider.SuggestWord(tag, req->word, req->maxSuggestions, perLang)))
        {
            for (auto& candidate : perLang)
            {
                if (std::ranges::find(merged, candidate) == merged.end())
                {
                    merged.push_back(std::move(candidate));
                    if (merged.size() >= req->maxSuggestions)
                        break;
                }
            }
        }
        if (merged.size() >= req->maxSuggestions)
            break;
    }

    std::lock_guard lock(state.mutex);
    if (req->review)
    {
        if (! state.closing && req->id == state.reviewSuggestId)
        {
            state.completedReviewSuggest = SpellReviewSuggestions{req->id, merged};
            NotifyLocked(state);
        }
    }
    else
    {
        req->suggestions = merged;
        req->done        = true;
        state.suggestCv.notify_all();
    }
    if (! state.closing)
        state.suggestCache.Put(req->cacheKey, std::move(merged));
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}

void SpellService::EnumerateLanguages(SharedState& state, ISpellProvider& provider, bool explicitRequest) noexcept
{
    std::vector<std::wstring> installed;
    const HRESULT result = provider.EnumerateInstalledLanguages(installed);
    std::lock_guard lock(state.mutex);
    state.enumeratingLanguages = false;
    if (state.closing || (FAILED(result) && ! explicitRequest))
        return;
    if (FAILED(result))
        installed.clear();
    state.cachedInstalledLanguages     = std::move(installed);
    state.installedLanguagesEnumerated = true;
    state.languageUpdatePending        = true;
    NotifyLocked(state);
}

void SpellService::ProcessCheck(SharedState& state, ISpellProvider& provider, const SpellCheckRequest& req, std::uint64_t seq) noexcept
try
{
    auto serviceUrgentOrAbort = [&]() -> bool
    {
        for (;;)
        {
            std::shared_ptr<PendingSuggest> urgentSuggest;
            bool urgentEnumerate{};
            {
                std::lock_guard lock(state.mutex);
                if (state.closing || state.nextCheckSeq != seq)
                    return false;
                if (state.pendingSuggest || state.pendingReviewSuggest)
                    urgentSuggest = TakePendingSuggestionLocked(state);
                else if (state.pendingEnumerateLanguages)
                {
                    state.pendingEnumerateLanguages = false;
                    state.enumeratingLanguages      = true;
                    urgentEnumerate                 = true;
                }
                else
                    return true;
            }
            if (urgentSuggest)
            {
                ProcessSuggest(state, provider, urgentSuggest);
            }
            else if (urgentEnumerate)
                EnumerateLanguages(state, provider, true);
        }
    };

    SpellCheckResult result;
    result.key               = req.key;
    result.resolvedLanguages = req.languages;
    result.availabilities.reserve(req.languages.size());
    result.diagnostics.reserve(req.languages.size());

    bool needEnumerate{};
    bool explicitRequest{};
    {
        std::lock_guard lock(state.mutex);
        if (state.closing || state.nextCheckSeq != seq)
            return;
        needEnumerate = ! state.installedLanguagesEnumerated;
        if (needEnumerate)
        {
            explicitRequest            = std::exchange(state.pendingEnumerateLanguages, false);
            state.enumeratingLanguages = true;
        }
    }
    if (needEnumerate)
        EnumerateLanguages(state, provider, explicitRequest);

    std::vector<std::size_t> readyIndices;
    for (std::size_t i = 0u; i < req.languages.size(); ++i)
    {
        if (! serviceUrgentOrAbort())
            return;
        ProviderDiagnostic diag;
        const ProviderAvailability avail = provider.CheckAvailability(req.languages[i], &diag);
        result.availabilities.push_back(avail);
        result.diagnostics.push_back(std::move(diag));
        if (avail == ProviderAvailability::Ready)
            readyIndices.push_back(i);
    }

    if (readyIndices.empty())
    {
        HWND notifyWindow{};
        UINT notifyMessage{};
        {
            std::lock_guard lock(state.mutex);
            if (state.closing || state.nextCheckSeq != seq)
                return;
            state.completedCheck = std::move(result);
            notifyWindow         = state.window;
            notifyMessage        = state.readyMessage;
        }
        if (notifyWindow && notifyMessage)
            (void)PostMessageW(notifyWindow, notifyMessage, 0u, 0);
        return;
    }

    const std::size_t primaryIndex     = readyIndices.front();
    const std::wstring_view primaryTag = req.languages[primaryIndex];
    std::vector<SpellErrorSpan> chunkSpans;
    std::unordered_map<std::wstring, bool> secondaryWordCache;
    std::vector<SpellErrorSpan> secondarySpans;

    for (const auto& chunk : req.prose.chunks)
    {
        if (! serviceUrgentOrAbort())
            return;

        chunkSpans.clear();
        const HRESULT chunkHr = provider.CheckSegment(primaryTag, chunk.text, req.options, chunkSpans);
        if (FAILED(chunkHr))
        {
            result.status = chunkHr;
            break;
        }

        for (const auto& span : chunkSpans)
        {
            if (span.start >= chunk.text.size() || span.length == 0u || span.length > chunk.text.size() - span.start)
                continue;
            const std::wstring_view word(chunk.text.data() + span.start, span.length);

            std::wstring normalized;
            const bool hasNormalized = TryNormalizeDictionaryKey(word, normalized);
            if (span.kind != SpellIssueKind::RepeatedWord)
            {
                if (hasNormalized && req.dictionarySnapshot.ContainsNormalized(normalized))
                    continue;

                bool acceptedBySecondary = false;
                for (std::size_t r = 1u; r < readyIndices.size(); ++r)
                {
                    if (! serviceUrgentOrAbort())
                        return;
                    const std::wstring_view secondaryTag = req.languages[readyIndices[r]];
                    if (EqualOrdinalIgnoreCase(secondaryTag, primaryTag))
                        continue;
                    std::wstring cacheKey;
                    cacheKey.reserve(secondaryTag.size() + 1u + (hasNormalized ? normalized.size() : word.size()));
                    cacheKey.append(secondaryTag);
                    cacheKey.push_back(L'\0');
                    cacheKey.append(hasNormalized ? std::wstring_view(normalized) : word);
                    if (const auto cached = secondaryWordCache.find(cacheKey); cached != secondaryWordCache.end())
                    {
                        if (cached->second)
                        {
                            acceptedBySecondary = true;
                            break;
                        }
                        continue;
                    }
                    secondarySpans.clear();
                    const bool accepted = SUCCEEDED(provider.CheckSegment(secondaryTag, word, req.options, secondarySpans)) && secondarySpans.empty();
                    if (secondaryWordCache.size() < 4096u)
                        secondaryWordCache.emplace(cacheKey, accepted);
                    if (accepted)
                    {
                        acceptedBySecondary = true;
                        break;
                    }
                }
                if (acceptedBySecondary)
                    continue;
            }
            if (! serviceUrgentOrAbort())
                return;

            SpellRawIssue raw;
            raw.offset = chunk.baseOffset + span.start;
            raw.length = span.length;
            if (! req.semanticMode && ! chunk.sourceBreaks.empty())
            {
                auto next = std::ranges::upper_bound(chunk.sourceBreaks, span.start, {}, &ProseSourceBreak::textOffset);
                if (next != chunk.sourceBreaks.begin())
                {
                    const auto& prior = *(next - 1);
                    raw.offset        = prior.sourceOffset + (span.start - prior.textOffset);
                }
                std::size_t first = raw.offset, cursor = span.start;
                const auto end = span.start + span.length;
                for (; next != chunk.sourceBreaks.end() && next->textOffset < end; ++next)
                {
                    raw.sourceFragments.push_back({first, first + (next->textOffset - cursor)});
                    first  = next->sourceOffset;
                    cursor = next->textOffset;
                }
                if (! raw.sourceFragments.empty())
                {
                    const auto last = first + (end - cursor);
                    raw.sourceFragments.push_back({first, last});
                    raw.length = last - raw.offset;
                }
            }
            raw.word          = std::wstring(word);
            raw.normalizedKey = hasNormalized && ! normalized.empty() ? std::move(normalized) : std::wstring(word);
            raw.kind          = span.kind;
            result.issues.push_back(std::move(raw));
            if (result.issues.size() >= MaximumRawIssues)
                break;
        }
        if (result.issues.size() >= MaximumRawIssues)
            break;
    }

    std::lock_guard lock(state.mutex);
    if (state.closing || state.nextCheckSeq != seq)
        return;
    state.completedCheck = std::move(result);
    NotifyLocked(state);
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}
} // namespace RedTilde

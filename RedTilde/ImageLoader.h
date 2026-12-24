#pragma once
#include "Common/ProcessWork.h"
#include "Common/RemoteImage.h"
#include "Common/Storage.h"
#include "Common/TextUtilities.h"
#include <DxUi/Failure.h>
#include <DxUi/RichImage.h>
#include <algorithm>
#include <array>
#include <mutex>
#include <wil/com.h>
#include <wil/resource.h>
#include <wincodec.h>

namespace RedTilde
{
#if defined(ENABLE_TESTS)
class DesignRefreshProbe;
class PaperProfileProbe;
#endif
} // namespace RedTilde

// Sample application service for one editor. The library/control owns no worker.
// One threadpool callback decodes at a time; fixed queues and a 64-MiB completion
// budget stop further work until the owner drains it. No timer or busy polling.
class RichImageLoader final
{
public:
    static constexpr std::size_t MaximumResults = 32u;
    struct Result
    {
        DxUi::RichText::RichImageRequest request;
        std::shared_ptr<const DxUi::RichText::RichImage> image;
        HRESULT status = S_OK;
    };
    RichImageLoader() noexcept = default;
    ~RichImageLoader()
    {
        Shutdown();
    }
    RichImageLoader(const RichImageLoader&)            = delete;
    RichImageLoader& operator=(const RichImageLoader&) = delete;
    HRESULT Initialize(HWND window, UINT message, WPARAM cookie) noexcept
    try
    {
        if (! window || message < WM_APP)
            return E_INVALIDARG;
        auto state     = std::make_shared<State>();
        state->window  = window;
        state->message = message;
        state->cookie  = cookie;
        state->networkAbort.reset(CreateEventW(nullptr, TRUE, FALSE, nullptr));
        if (! state->networkAbort)
            return HRESULT_FROM_WIN32(GetLastError());
        state->work.reset(CreateThreadpoolWork(&State::Worker, state.get(), nullptr));
        if (! state->work)
            return HRESULT_FROM_WIN32(GetLastError());
        Shutdown();
        _state = std::move(state);
        return S_OK;
    }
    catch (const std::bad_alloc&)
    {
        DxUi::Failure::FailAllocation();
    }
    void Shutdown() noexcept
    {
        if (! _state)
            return;
        {
            std::lock_guard lock(_state->mutex);
            _state->phase = State::WorkerPhase::Closing;
            (void)SetEvent(_state->networkAbort.get());
            _state->window   = nullptr;
            _state->jobCount = 0u;
            for (auto& job : _state->jobs)
                job = {};
            for (auto& result : _state->results)
                result = {};
            _state->resultCount = _state->resultBytes = 0u;
            _state->hasResults.store(false, std::memory_order_release);
            _state->hasActiveOrResults.store(false, std::memory_order_release);
        }
        // An active callback retains only State and its owned job. It checks
        // cancellation and cannot call the view/editor or post after closure.
        // Closing the UI never joins a decoder or waits for a filesystem call.
        _state.reset();
    }
    HRESULT Submit(std::span<const DxUi::RichText::RichImageRequest> requests, std::size_t* outAccepted = nullptr) noexcept
    {
        if (outAccepted)
            *outAccepted = 0u;
        if (! _state)
            return E_UNEXPECTED;
        std::lock_guard lock(_state->mutex);
        if (_state->phase == State::WorkerPhase::Closing || _state->phase == State::WorkerPhase::Stopped)
            return HRESULT_FROM_WIN32(ERROR_CANCELLED);
        std::array<DxUi::RichText::RichImageRequest, State::MaximumJobs> staged{};
        std::size_t count{};
        for (std::size_t index = 0u; index < _state->jobCount; ++index)
            if (! _state->jobs[index].Cancelled())
                staged[count++] = _state->jobs[index];
        std::size_t processed{};
        for (const auto& request : requests)
        {
            if (request == _state->current || std::any_of(_state->results.begin(),
                                                          _state->results.begin() + static_cast<std::ptrdiff_t>(_state->resultCount),
                                                          [&](const auto& result) { return result.request == request; }))
            {
                ++processed;
                continue;
            }
            if (request.Cancelled() ||
                std::find(staged.begin(), staged.begin() + static_cast<std::ptrdiff_t>(count), request) != staged.begin() + static_cast<std::ptrdiff_t>(count))
            {
                ++processed;
                continue;
            }
            if (count == staged.size())
            {
                if (! outAccepted || processed == 0u)
                    return HRESULT_FROM_WIN32(ERROR_BUFFER_OVERFLOW);
                break;
            }
            staged[count++] = request;
            ++processed;
        }
        _state->jobs.swap(staged);
        const auto previousCount = _state->jobCount;
        _state->jobCount         = count;
        const HRESULT scheduled  = _state->Schedule(_state);
        if (FAILED(scheduled))
        {
            _state->jobs.swap(staged);
            _state->jobCount = previousCount;
        }
        else if (outAccepted)
            *outAccepted = processed;
        _state->SyncHasActiveOrResults();
        return scheduled;
    }
    void SetDocumentContext(std::wstring_view document) noexcept
    try
    {
        if (! _state)
            return;
        const std::lock_guard lock(_state->mutex);
        if (_state->documentPath != document)
            _state->documentPath.assign(document);
    }
    catch (const std::bad_alloc&)
    {
        DxUi::Failure::FailAllocation();
    }
    bool HasResults() const noexcept
    {
        return _state && _state->hasResults.load(std::memory_order_acquire);
    }
    bool HasActiveOrResults() const noexcept
    {
        return _state && _state->hasActiveOrResults.load(std::memory_order_acquire);
    }
    void DiscardCancelled() noexcept
    {
        if (! _state)
            return;
        std::lock_guard lock(_state->mutex);
        // Empty requests are cancelled too; only a live remote transfer owns this wake.
        if (_state->current.SourceKind() == DxUi::RichText::RichImageSourceKind::RemoteHttp && _state->current.Cancelled())
            (void)SetEvent(_state->networkAbort.get());
        std::size_t count{};
        for (std::size_t index = 0u; index < _state->jobCount; ++index)
            if (! _state->jobs[index].Cancelled())
                _state->jobs[count++] = _state->jobs[index];
        for (std::size_t index = count; index < _state->jobCount; ++index)
            _state->jobs[index] = {};
        _state->jobCount    = count;
        count               = 0u;
        _state->resultBytes = 0u;
        for (std::size_t index = 0u; index < _state->resultCount; ++index)
            if (! _state->results[index].request.Cancelled())
            {
                if (_state->results[index].image)
                    _state->resultBytes += _state->results[index].image->RetainedBytes();
                _state->results[count++] = _state->results[index];
            }
        for (std::size_t index = count; index < _state->resultCount; ++index)
            _state->results[index] = {};
        _state->resultCount = count;
        _state->hasResults.store(count != 0u, std::memory_order_release);
        // Pruning can free the completion reservation that stopped the worker.
        // Still-valid queued requests need the same event-driven wake as Drain.
        if (FAILED(_state->Schedule(_state)))
            OutputDebugStringW(L"RedTilde: image continuation was not admitted during process shutdown.\n");
        _state->SyncHasActiveOrResults();
    }
    void SetAllowLocalNetwork(bool allowed) noexcept
    {
        if (! _state)
            return;
        // Serialize policy publication with the worker's pop/reset of its abort event.
        const std::lock_guard lock(_state->mutex);
        if (_state->allowLocalNetwork.exchange(allowed, std::memory_order_relaxed) != allowed && ! allowed)
            static_cast<void>(SetEvent(_state->networkAbort.get()));
    }
    void Drain(std::vector<Result>& output)
    {
        std::vector<Result> staged(MaximumResults);
        staged.resize(Drain(std::span(staged)));
        output.swap(staged);
    }
    std::size_t Drain(std::span<Result> output) noexcept
    {
        if (! _state)
            return 0u;
        std::lock_guard lock(_state->mutex);
        const auto count = std::min(output.size(), _state->resultCount);
        for (std::size_t index = 0u; index < count; ++index)
            output[index] = _state->results[index];
        for (std::size_t index = count; index < _state->resultCount; ++index)
            _state->results[index - count] = _state->results[index];
        const auto remaining = _state->resultCount - count;
        for (std::size_t index = remaining; index < _state->resultCount; ++index)
            _state->results[index] = {};
        _state->resultCount = remaining;
        _state->resultBytes = 0u;
        for (std::size_t index = 0u; index < remaining; ++index)
            if (_state->results[index].image)
                _state->resultBytes += _state->results[index].image->RetainedBytes();
        _state->hasResults.store(remaining != 0u, std::memory_order_release);
        if (FAILED(_state->Schedule(_state)))
            OutputDebugStringW(L"RedTilde: image continuation was not admitted during process shutdown.\n");
        _state->SyncHasActiveOrResults();
        return count;
    }

private:
#if defined(ENABLE_TESTS)
    friend class RedTilde::DesignRefreshProbe;
    friend class RedTilde::PaperProfileProbe;
#endif
// Existing identity/RAII/reference traits intentionally delete these implicit operations.
// Preserve aggregate and overload behavior. Owner: repository maintainers; review: 2027-01-31.
#pragma warning(push)
#pragma warning(disable : 4625 4626 5026 5027)
    struct State
    {
        enum class WorkerPhase : std::uint8_t
        {
            Idle,
            Active,
            Closing,
            Stopped
        };
        static constexpr std::size_t MaximumJobs = MaximumResults, MaximumResultBytes = 67108864u,
                                     MaximumImageBytes = static_cast<std::size_t>(DxUi::RichText::RichImage::MaximumPixels) * 4u;
        using Work                                     = wil::unique_any<PTP_WORK, decltype(&CloseThreadpoolWork), CloseThreadpoolWork>;
        Work work;
        wil::unique_handle networkAbort;
        std::mutex mutex;
        std::array<DxUi::RichText::RichImageRequest, MaximumJobs> jobs{};
        std::array<Result, MaximumJobs> results{};
        DxUi::RichText::RichImageRequest current;
        std::size_t jobCount{}, resultCount{}, resultBytes{};
        std::atomic_bool hasResults{false};
        std::atomic_bool hasActiveOrResults{false};
        WorkerPhase phase{WorkerPhase::Idle};
        std::wstring documentPath;
        std::atomic_bool allowLocalNetwork{};
        HWND window{};
        UINT message{};
        WPARAM cookie{};
        std::shared_ptr<State> callbackLifetime;
        RedTilde::ProcessWorkLease callbackLease;
        void SyncHasActiveOrResults() noexcept
        {
            hasActiveOrResults.store(phase == WorkerPhase::Active || jobCount != 0u || resultCount != 0u, std::memory_order_release);
        }
        HRESULT Schedule(const std::shared_ptr<State>& lifetime) noexcept
        {
            if (phase != WorkerPhase::Idle || ! jobCount || resultCount == MaximumJobs || resultBytes > MaximumResultBytes - MaximumImageBytes)
                return S_OK;
            const HRESULT admitted = RedTilde::ProcessWork::Acquire(callbackLease);
            if (FAILED(admitted))
                return admitted;
            callbackLifetime = lifetime;
            phase            = WorkerPhase::Active;
            SyncHasActiveOrResults();
            SubmitThreadpoolWork(work.get());
            return S_OK;
        }
        static void CALLBACK Worker(PTP_CALLBACK_INSTANCE instance, void* context, PTP_WORK) noexcept
        {
            RedTilde::ProcessWorkLease lease;
            if (instance)
                (void)CallbackMayRunLong(instance);
            auto& state            = *static_cast<State*>(context);
            const auto initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            const auto apartment   = wil::scope_exit([=] noexcept
            {
                if (SUCCEEDED(initialized))
                    CoUninitialize();
            });
            const DxUi::Failure::Scope failureScope;
            std::shared_ptr<State> lifetime;
            {
                std::lock_guard lock(state.mutex);
                lease    = std::move(state.callbackLease);
                lifetime = state.callbackLifetime;
            }
            const bool comReady = SUCCEEDED(initialized) || initialized == RPC_E_CHANGED_MODE;
            wil::com_ptr_nothrow<IWICImagingFactory> factory;
            const auto factoryResult = comReady ? DxUi::Failure::InvokeNative(&CoCreateInstance,
                                                                              CLSID_WICImagingFactory,
                                                                              nullptr,
                                                                              static_cast<DWORD>(CLSCTX_INPROC_SERVER),
                                                                              __uuidof(IWICImagingFactory),
                                                                              reinterpret_cast<void**>(factory.put()))
                                                : initialized;
            for (;;)
            {
                DxUi::RichText::RichImageRequest request;
                std::wstring documentPath;
                bool allowNetworkFiles{};
                {
                    std::lock_guard lock(state.mutex);
                    if (state.phase == WorkerPhase::Closing || state.phase == WorkerPhase::Stopped || ! state.jobCount || state.resultCount == MaximumJobs ||
                        state.resultBytes > MaximumResultBytes - MaximumImageBytes)
                    {
                        state.phase = (state.phase == WorkerPhase::Closing || state.phase == WorkerPhase::Stopped) ? WorkerPhase::Stopped : WorkerPhase::Idle;
                        state.callbackLifetime.reset();
                        state.SyncHasActiveOrResults();
                        return;
                    }
                    request       = state.jobs[0u];
                    state.current = request;
                    try
                    {
                        documentPath = state.documentPath;
                    }
                    catch (const std::bad_alloc&)
                    {
                        DxUi::Failure::FailAllocation(); // Native callback ABI: allocation failure cannot escape.
                    }
                    allowNetworkFiles = state.allowLocalNetwork.load(std::memory_order_relaxed);
                    (void)ResetEvent(state.networkAbort.get());
                    for (std::size_t index = 1u; index < state.jobCount; ++index)
                        state.jobs[index - 1u] = state.jobs[index];
                    state.jobs[--state.jobCount] = {};
                }
                if (request.Cancelled())
                {
                    std::lock_guard lock(state.mutex);
                    state.current = {};
                    continue;
                }
                std::shared_ptr<const DxUi::RichText::RichImage> image;
                HRESULT status = factoryResult;
                if (SUCCEEDED(status))
                {
                    switch (request.SourceKind())
                    {
                        case DxUi::RichText::RichImageSourceKind::RemoteHttp:
                        {
                            std::vector<std::byte> encoded;
                            RedTilde::RemoteImageLimits limits;
                            limits.allowLocalNetwork = state.allowLocalNetwork.load(std::memory_order_relaxed);
                            status = RedTilde::FetchRemoteImage(request.Source(), encoded, request.Cancellation(), state.networkAbort.get(), limits);
                            if (SUCCEEDED(status))
                                status = DxUi::RichText::RichImage::Decode(factory.get(), encoded, image, request.Cancellation());
                            break;
                        }
                        case DxUi::RichText::RichImageSourceKind::LocalFile:
                        {
                            status = RedTilde::LoadLocalDocumentImage(factory.get(), request.FilePath(), image, request.Cancellation());
                            break;
                        }
                        case DxUi::RichText::RichImageSourceKind::NetworkFile:
                            // SDK admission and this application's transport policy
                            // are independent. Ordinary opt-in does not authorize a
                            // filesystem network operation through an empty local path.
                            {
                                const bool isSvg = RedTilde::EndsWithOrdinalIgnoreCase(request.Source(), L".svg");
                                std::string encoded;
                                status = allowNetworkFiles && RedTilde::SharesImageNetworkRoot(documentPath, request.Source())
                                             ? RedTilde::ReadImageFileBytes(request.Source(),
                                                                            encoded,
                                                                            request.Cancellation(),
                                                                            isSvg ? DxUi::RichText::RichImage::MaximumSvgBytes : 16u * 1024u * 1024u)
                                             : E_ACCESSDENIED;
                                if (SUCCEEDED(status))
                                    status = isSvg ? DxUi::RichText::RichImage::DecodeSvg(std::as_bytes(std::span(encoded)), image, request.Cancellation())
                                                   : DxUi::RichText::RichImage::Decode(
                                                         factory.get(), std::as_bytes(std::span(encoded)), image, request.Cancellation());
                                break;
                            }
                        case DxUi::RichText::RichImageSourceKind::WikiTarget:
                        case DxUi::RichText::RichImageSourceKind::Data:
                            // No wiki-target resolver exists and data images stay disabled;
                            // the embed keeps its exact source rather than reading a guessed path.
                            status = HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
                            break;
                    }
                }
                {
                    std::lock_guard lock(state.mutex);
                    state.current = {};
                    if (state.phase != WorkerPhase::Closing && state.phase != WorkerPhase::Stopped && ! request.Cancelled())
                    {
                        state.results[state.resultCount++] = {request, image, status};
                        if (image)
                            state.resultBytes += image->RetainedBytes();
                        state.hasResults.store(true, std::memory_order_release);
                        state.SyncHasActiveOrResults();
                        // PostMessage never invokes the owner synchronously.
                        // Keep the nonblocking post in the same critical section
                        // as closure so a retired HWND cannot receive a late post.
                        if (state.window)
                            PostMessageW(state.window, state.message, state.cookie, 0);
                    }
                }
            }
        }
    };
#pragma warning(pop)
    std::shared_ptr<State> _state;
};

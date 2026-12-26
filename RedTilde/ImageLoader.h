#pragma once
#include <DxUi/RichImage.h>
#include <cstddef>
#include <memory>
#include <span>
#include <string_view>
#include <vector>
#include <windows.h>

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

    RichImageLoader() noexcept;
    ~RichImageLoader();
    RichImageLoader(const RichImageLoader&)            = delete;
    RichImageLoader& operator=(const RichImageLoader&) = delete;

    HRESULT Initialize(HWND window, UINT message, WPARAM cookie) noexcept;
    void Shutdown() noexcept;
    HRESULT Submit(std::span<const DxUi::RichText::RichImageRequest> requests, std::size_t* outAccepted = nullptr) noexcept;
    void SetDocumentContext(std::wstring_view document) noexcept;
    bool HasResults() const noexcept;
    bool HasActiveOrResults() const noexcept;
    void DiscardCancelled() noexcept;
    void SetAllowLocalNetwork(bool allowed) noexcept;
    void Drain(std::vector<Result>& output);
    std::size_t Drain(std::span<Result> output) noexcept;

private:
#if defined(ENABLE_TESTS)
    friend class RedTilde::DesignRefreshProbe;
    friend class RedTilde::PaperProfileProbe;

    struct TestSnapshot
    {
        std::size_t jobCount{};
        std::size_t resultCount{};
        std::size_t resultBytes{};
        bool active{};
        bool idle{};
        bool hasCurrent{};
    };

    [[nodiscard]] bool HasStateForTest() const noexcept;
    [[nodiscard]] TestSnapshot SnapshotForTest() const noexcept;
    [[nodiscard]] HRESULT SeedWorkerForTest(const DxUi::RichText::RichImageRequest& request) noexcept;
    void RunWorkerDirectlyForTest() noexcept;
    [[nodiscard]] bool ResetNetworkAbortForTest() noexcept;
    [[nodiscard]] bool IsNetworkAbortSignalledForTest() const noexcept;
#endif

    struct State;
    std::shared_ptr<State> _state;
};

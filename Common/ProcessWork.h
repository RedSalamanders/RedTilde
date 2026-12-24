#pragma once
#include <cstddef>
#include <memory>
#include <utility>
#include <wil/resource.h>
#include <windows.h>

namespace RedTilde
{
class ProcessWork;
enum class ProcessWorkKind : std::uint8_t
{
    Durable,
    BestEffort
};
// Move one admitted callback's lease into its owned job before submission. Declare the callback-local lease
// before SDK scopes/owners so it is released only after those owners have been destroyed.
class ProcessWorkLease final
{
public:
    ProcessWorkLease() noexcept = default;
    ~ProcessWorkLease();
    ProcessWorkLease(const ProcessWorkLease&)            = delete;
    ProcessWorkLease& operator=(const ProcessWorkLease&) = delete;
    ProcessWorkLease(ProcessWorkLease&& other) noexcept;
    ProcessWorkLease& operator=(ProcessWorkLease&& other) noexcept;
    explicit operator bool() const noexcept
    {
        return _owner != nullptr;
    }
    void Reset() noexcept;

private:
    friend class ProcessWork;
    ProcessWork* _owner{};
    ProcessWorkKind _kind{ProcessWorkKind::Durable};
};

// Explicit, single-EXE process owner. Its only module-global state is a guarded borrowed admission pointer;
// callbacks hold counted leases rather than depending on an Application/HWND lifetime. No SDK object crosses it.
class ProcessWork final
{
public:
    static constexpr std::size_t MaximumCallbacks = 256u;
    ProcessWork() noexcept                        = default;
    ~ProcessWork();
    ProcessWork(const ProcessWork&)            = delete;
    ProcessWork& operator=(const ProcessWork&) = delete;
    ProcessWork(ProcessWork&&)                 = delete;
    ProcessWork& operator=(ProcessWork&&)      = delete;
    [[nodiscard]] HRESULT Start() noexcept;
    [[nodiscard]] static HRESULT Acquire(ProcessWorkLease& lease, ProcessWorkKind kind = ProcessWorkKind::Durable) noexcept;
    void CloseAdmission() noexcept;
    // Owner-thread shutdown only, after closing application producers. Pumps COM/owner messages while waiting.
    // Returns S_FALSE on timeout when only BestEffort leases remain; returns ERROR_TIMEOUT if any Durable lease remains.
    // Session end must retain this owner for process teardown instead of adding this ordinary shutdown wait.
    [[nodiscard]] HRESULT Wait(DWORD timeoutMs = 5000u) noexcept;
    [[nodiscard]] std::size_t ActiveCount() const noexcept;
    [[nodiscard]] bool HasOnlyBestEffortActive() const noexcept;
#if defined(ENABLE_TESTS)
    [[nodiscard]] static std::size_t CurrentCallbackCountForTest() noexcept;
#endif

private:
    friend class ProcessWorkLease;
    static void Release(ProcessWork* owner, ProcessWorkKind kind) noexcept;
    wil::unique_handle _idle;
    std::size_t _active{};
    std::size_t _durableActive{};
    std::size_t _bestEffortActive{};
    DWORD _ownerThread{};
    bool _closed = true;
};

// Canonical shared-state callback ownership used by the Files, Recovery and Settings services.
template <typename State> struct ProcessWorkItem final
{
    explicit ProcessWorkItem(std::shared_ptr<State> value) noexcept : state(std::move(value))
    {
    }
    ProcessWorkItem(const ProcessWorkItem&)            = delete;
    ProcessWorkItem& operator=(const ProcessWorkItem&) = delete;
    ProcessWorkItem(ProcessWorkItem&&)                 = delete;
    ProcessWorkItem& operator=(ProcessWorkItem&&)      = delete;
    ProcessWorkLease lease;
    std::shared_ptr<State> state;
};
} // namespace RedTilde

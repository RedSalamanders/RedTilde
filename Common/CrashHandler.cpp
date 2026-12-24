#include "CrashHandler.h"
#include "PathSecurity.h"
#include <DxUi/Failure.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <csignal>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <dbghelp.h>
#include <exception>
#include <new>
#include <string_view>
#include <strsafe.h>
#include <utility>
#include <vector>
#include <wil/resource.h>

namespace RedTilde
{
namespace
{
// Prepared before workers start. The fault path uses fixed buffers and already-loaded DbgHelp.
constexpr wchar_t kCrashReportPrefix[] = L"RedTilde-report-";
std::array<wchar_t, 1024> crashDirectory{};
volatile LONG ownerThread{};
wil::unique_handle dumpFinished;
// Pre-created SEH dump writer thread so stack-overflow faults never run MiniDumpWriteDump
// on the exhausted faulting stack.
wil::unique_handle sehDumpRequest;
wil::unique_handle sehDumpThread;
LONG sehRequestClaimed{};
PVOID sehPendingException{};
LONG sehPendingThreadId{};
DWORD WINAPI SehDumpWriter(void*) noexcept;
// Application-owned crash storage/retention differs from the SDK sample host. Fixed protocol fields and
// 64 addresses fit in this buffer; native module identity comes from the original-context minidump.
struct CrashRecordText
{
    std::array<char, 8192> bytes{};
    std::size_t used{};
    bool complete = true;
    void Add(std::string_view value) noexcept
    {
        if (value.size() > bytes.size() - used)
        {
            complete = false;
            return;
        }
        std::memcpy(bytes.data() + used, value.data(), value.size());
        used += value.size();
    }
    void Number(std::string_view key, std::uint64_t value, int base = 10) noexcept
    {
        Add(key);
        const auto converted = std::to_chars(bytes.data() + used, bytes.data() + bytes.size(), value, base);
        if (converted.ec != std::errc{})
        {
            complete = false;
            return;
        }
        used = static_cast<std::size_t>(converted.ptr - bytes.data());
        Add("\r\n");
    }
};
constexpr std::size_t CrashPathUnits = 1200u;
std::array<wchar_t, CrashPathUnits> dumpPathBuffer{};
std::array<wchar_t, CrashPathUnits> sidecarPathBuffer{};
std::array<wchar_t, CrashPathUnits> markerPathBuffer{};
std::array<wchar_t, CrashPathUnits> stagePathBuffer{};
using CrashIoPath = std::array<wchar_t, CrashPathUnits + 8u>;
CrashIoPath crashIoPath{};
alignas(FILE_RENAME_INFO) std::array<std::byte, offsetof(FILE_RENAME_INFO, FileName) + sizeof(CrashIoPath)> renameBuffer{};
CrashRecordText recordTextBuffer{};
#if defined(ENABLE_TESTS)
bool failProbeDumpFlush{};
#endif

const wchar_t* ReportIoPath(const wchar_t* path, CrashIoPath& expanded) noexcept
{
    const std::wstring_view name(path);
    if (name.size() < MAX_PATH - 12u || name.starts_with(L"\\\\?\\"))
        return path;
    // The healthy path already verified and normalized the drive or UNC root.
    const HRESULT formatted = name.starts_with(L"\\\\") ? StringCchPrintfW(expanded.data(), expanded.size(), L"\\\\?\\UNC\\%s", path + 2u)
                                                        : StringCchPrintfW(expanded.data(), expanded.size(), L"\\\\?\\%s", path);
    return SUCCEEDED(formatted) ? expanded.data() : nullptr;
}

HRESULT PublishReportFile(HANDLE staging, const wchar_t* destination, bool replace) noexcept
{
    const auto* ioPath = ReportIoPath(destination, crashIoPath);
    if (! ioPath)
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    const auto length       = wcslen(ioPath) * sizeof(wchar_t);
    auto* const rename      = reinterpret_cast<FILE_RENAME_INFO*>(renameBuffer.data());
    *rename                 = {};
    rename->ReplaceIfExists = replace;
    rename->FileNameLength  = static_cast<DWORD>(length);
    std::memcpy(rename->FileName, ioPath, length + sizeof(wchar_t));
    const auto bytes = static_cast<DWORD>(offsetof(FILE_RENAME_INFO, FileName) + length + sizeof(wchar_t));
    return SetFileInformationByHandle(staging, FileRenameInfo, rename, bytes) ? S_OK : HRESULT_FROM_WIN32(GetLastError());
}

void DiscardReportStage(HANDLE staging) noexcept
{
    FILE_DISPOSITION_INFO disposition{TRUE};
    (void)SetFileInformationByHandle(staging, FileDispositionInfo, &disposition, sizeof(disposition));
}

HRESULT PublishReportMarker() noexcept
{
    const HRESULT markerPath = StringCchPrintfW(markerPathBuffer.data(), markerPathBuffer.size(), L"%s\\pending.txt", crashDirectory.data());
    if (FAILED(markerPath))
        return markerPath;
    const HRESULT stagedPath = StringCchPrintfW(stagePathBuffer.data(), stagePathBuffer.size(), L"%s.pending-stage", dumpPathBuffer.data());
    if (FAILED(stagedPath))
        return stagedPath;
    const auto* ioPath = ReportIoPath(stagePathBuffer.data(), crashIoPath);
    if (! ioPath)
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    wil::unique_handle pending(CreateFileW(ioPath, GENERIC_WRITE | DELETE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (! pending)
        return HRESULT_FROM_WIN32(GetLastError());
    auto discard = wil::scope_exit([&] { DiscardReportStage(pending.get()); });
    DWORD written{};
    const auto bytes = static_cast<DWORD>(wcslen(dumpPathBuffer.data()) * sizeof(wchar_t));
    if (! WriteFile(pending.get(), dumpPathBuffer.data(), bytes, &written, nullptr))
        return HRESULT_FROM_WIN32(GetLastError());
    if (written != bytes)
        return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
    if (! FlushFileBuffers(pending.get()))
        return HRESULT_FROM_WIN32(GetLastError());
    const HRESULT published = PublishReportFile(pending.get(), markerPathBuffer.data(), true);
    if (SUCCEEDED(published))
        discard.release();
    return published;
}
HRESULT WriteRecord(HANDLE output, const DxUi::Failure::Record& record, HRESULT dumpResult) noexcept
{
    auto& text    = recordTextBuffer;
    text.used     = 0u;
    text.complete = true;
    text.Number("protocol=", record.version);
    text.Number("process=", GetCurrentProcessId());
    text.Number("thread=", record.threadId);
    text.Number("kind=", static_cast<std::uint32_t>(record.kind));
    text.Number("flags=", record.flags, 16);
    text.Number("result=", static_cast<std::uint32_t>(record.result), 16);
    text.Number("dump_result=", static_cast<std::uint32_t>(dumpResult), 16);
    text.Number("allocation_bytes=", record.requestedBytes);
    text.Number("line=", record.line);
    text.Add("file=");
    text.Add({record.file, strnlen_s(record.file, sizeof(record.file))});
    text.Add("\r\nfunction=");
    text.Add({record.function, strnlen_s(record.function, sizeof(record.function))});
    text.Add("\r\n");
    text.Number("exception_code=", record.exception.ExceptionCode, 16);
    text.Number("exception_address=", reinterpret_cast<std::uintptr_t>(record.exception.ExceptionAddress), 16);
    text.Number("context_flags=", record.context.ContextFlags, 16);
#if defined(_M_X64)
    text.Number("context_ip=", record.context.Rip, 16);
    text.Number("context_sp=", record.context.Rsp, 16);
#elif defined(_M_ARM64)
    text.Number("context_ip=", record.context.Pc, 16);
    text.Number("context_sp=", record.context.Sp, 16);
#endif
    for (std::size_t index = 0u; index < std::min<std::size_t>(record.frameCount, DxUi::Failure::MaximumFrames); ++index)
        text.Number("frame=", reinterpret_cast<std::uintptr_t>(record.frames[index]), 16);
    if (! text.complete)
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    LARGE_INTEGER beginning{};
    if (! SetFilePointerEx(output, beginning, nullptr, FILE_BEGIN) || ! SetEndOfFile(output))
        return HRESULT_FROM_WIN32(GetLastError());
    DWORD written{};
    if (! WriteFile(output, text.bytes.data(), static_cast<DWORD>(text.used), &written, nullptr))
        return HRESULT_FROM_WIN32(GetLastError());
    if (written != text.used)
        return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
    return FlushFileBuffers(output) ? S_OK : HRESULT_FROM_WIN32(GetLastError());
}

HRESULT WriteReport(EXCEPTION_POINTERS* exception, DWORD faultThread, const DxUi::Failure::Record* record = nullptr) noexcept
{
    if (crashDirectory[0] == L'\0')
        return E_UNEXPECTED;
    const auto currentThread = static_cast<LONG>(GetCurrentThreadId());
    const auto owner         = InterlockedCompareExchange(&ownerThread, currentThread, 0);
    if (owner != 0)
    {
        if (owner != currentThread && dumpFinished)
            (void)WaitForSingleObject(dumpFinished.get(), 10000);
        return HRESULT_FROM_WIN32(ERROR_BUSY);
    }
    const auto finished = wil::scope_exit([]
    {
        if (dumpFinished)
            (void)SetEvent(dumpFinished.get());
    });
    SYSTEMTIME time{};
    GetSystemTime(&time);
    FILETIME created{}, exited{}, kernel{}, user{};
    if (! GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user))
        return HRESULT_FROM_WIN32(GetLastError());
    ULARGE_INTEGER creation{};
    creation.LowPart        = created.dwLowDateTime;
    creation.HighPart       = created.dwHighDateTime;
    dumpPathBuffer[0]       = L'\0';
    const HRESULT formatted = StringCchPrintfW(dumpPathBuffer.data(),
                                               dumpPathBuffer.size(),
                                               L"%s\\%s%04u%02u%02u-%02u%02u%02u-%lu-%016llx.dmp",
                                               crashDirectory.data(),
                                               kCrashReportPrefix,
                                               time.wYear,
                                               time.wMonth,
                                               time.wDay,
                                               time.wHour,
                                               time.wMinute,
                                               time.wSecond,
                                               GetCurrentProcessId(),
                                               creation.QuadPart);
    if (FAILED(formatted))
        return formatted;
    wil::unique_handle recordFile;
    HRESULT recordResult = S_OK;
    if (record)
    {
        sidecarPathBuffer[0]    = L'\0';
        const auto prefixLength = wcslen(dumpPathBuffer.data()) - 4u;
        if (FAILED(StringCchCopyNW(sidecarPathBuffer.data(), sidecarPathBuffer.size(), dumpPathBuffer.data(), prefixLength)) ||
            FAILED(StringCchCatW(sidecarPathBuffer.data(), sidecarPathBuffer.size(), L".record")))
            return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
        const auto* ioPath = ReportIoPath(sidecarPathBuffer.data(), crashIoPath);
        if (! ioPath)
            return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
        recordFile.reset(CreateFileW(ioPath, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
        recordResult = recordFile ? WriteRecord(recordFile.get(), *record, E_PENDING) : HRESULT_FROM_WIN32(GetLastError());
    }
    const HRESULT stagedPath = StringCchPrintfW(stagePathBuffer.data(), stagePathBuffer.size(), L"%s.dump-stage", dumpPathBuffer.data());
    if (FAILED(stagedPath))
        return stagedPath;
    const auto* ioPath = ReportIoPath(stagePathBuffer.data(), crashIoPath);
    if (! ioPath)
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    wil::unique_handle file(CreateFileW(ioPath, GENERIC_WRITE | DELETE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
    HRESULT dumpResult = file ? S_OK : HRESULT_FROM_WIN32(GetLastError());
    if (file)
    {
        MINIDUMP_EXCEPTION_INFORMATION info{faultThread, exception, FALSE};
        if (! MiniDumpWriteDump(GetCurrentProcess(),
                                GetCurrentProcessId(),
                                file.get(),
                                static_cast<MINIDUMP_TYPE>(MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules),
                                exception ? &info : nullptr,
                                nullptr,
                                nullptr))
            dumpResult = HRESULT_FROM_WIN32(GetLastError());
#if defined(ENABLE_TESTS)
        if (SUCCEEDED(dumpResult) && failProbeDumpFlush)
            dumpResult = HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
#endif
        if (SUCCEEDED(dumpResult) && ! FlushFileBuffers(file.get()))
            dumpResult = HRESULT_FROM_WIN32(GetLastError());
        if (SUCCEEDED(dumpResult))
            dumpResult = PublishReportFile(file.get(), dumpPathBuffer.data(), false);
        if (FAILED(dumpResult))
            DiscardReportStage(file.get());
        file.reset();
    }
    if (recordFile)
    {
        const HRESULT finalRecord = WriteRecord(recordFile.get(), *record, dumpResult);
        if (SUCCEEDED(recordResult))
            recordResult = finalRecord;
    }
    if (FAILED(dumpResult))
        return dumpResult;
    const HRESULT marker = PublishReportMarker();
    return FAILED(marker) ? marker : recordResult;
}
DWORD WINAPI SehDumpWriter(void*) noexcept
{
    for (;;)
    {
        if (! sehDumpRequest)
            return 0u;
        const DWORD waited = WaitForSingleObject(sehDumpRequest.get(), INFINITE);
        if (waited != WAIT_OBJECT_0)
            return GetLastError();
        auto* const exception = static_cast<EXCEPTION_POINTERS*>(InterlockedCompareExchangePointer(&sehPendingException, nullptr, nullptr));
        const DWORD tid       = static_cast<DWORD>(InterlockedCompareExchange(&sehPendingThreadId, 0, 0));
        if (tid == 0u)
            return 0u;
        (void)WriteReport(exception, tid);
    }
}
LONG WINAPI Filter(EXCEPTION_POINTERS* exception) noexcept
{
    const DWORD currentTid = GetCurrentThreadId();
    if (sehDumpThread && sehDumpRequest && dumpFinished && currentTid != GetThreadId(sehDumpThread.get()))
    {
        if (InterlockedCompareExchange(&sehRequestClaimed, 1, 0) == 0)
        {
            (void)InterlockedExchangePointer(&sehPendingException, exception);
            (void)InterlockedExchange(&sehPendingThreadId, static_cast<LONG>(currentTid));
            if (SetEvent(sehDumpRequest.get()))
            {
                (void)WaitForSingleObject(dumpFinished.get(), 15000u);
                return EXCEPTION_EXECUTE_HANDLER;
            }
            InterlockedExchange(&sehRequestClaimed, 0);
        }
        else
        {
            (void)WaitForSingleObject(dumpFinished.get(), 10000u);
            return EXCEPTION_EXECUTE_HANDLER;
        }
    }
    (void)WriteReport(exception, currentTid);
    return EXCEPTION_EXECUTE_HANDLER;
}
[[noreturn]] void Fatal(DWORD code) noexcept
{
    __try
    {
        RaiseException(code, EXCEPTION_NONCONTINUABLE, 0, nullptr);
    }
    __except (Filter(GetExceptionInformation()))
    {
        TerminateProcess(GetCurrentProcess(), code);
    }
    ExitProcess(code);
}
void Terminated() noexcept
{
    Fatal(0xE0525401);
}
void InvalidParameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned, uintptr_t) noexcept
{
    Fatal(0xE0525402);
}
void PureCall() noexcept
{
    Fatal(0xE0525403);
}
void Aborted(int) noexcept
{
    Fatal(0xE0525404);
}
} // namespace
HRESULT WriteDxUiFailureReport(DxUi::Failure::Record& record) noexcept
{
    if (record.size != sizeof(record) || record.version != DxUi::Failure::ProtocolVersion || ! record.threadId)
        return E_INVALIDARG;
    // The reporter owns a copied record while the original thread remains held before unwinding.
    EXCEPTION_POINTERS exception{&record.exception, &record.context};
    return WriteReport(&exception, record.threadId, &record);
}
HRESULT InstallCrashHandler(const std::filesystem::path& directory) noexcept
try
{
    // Prepare the bounded fault path even when healthy directory creation/retention later reports an error.
    // The SDK reporter can then attempt the configured destination and preserve its native failure result.
    if (! directory.is_absolute() || ! IsValidWin32PathString(directory.native()))
        return E_INVALIDARG;
    auto normalized = directory.lexically_normal();
    normalized.make_preferred();
    std::wstring trimmed = normalized.native();
    const auto rootEnd   = RootNameEnd(trimmed);
    if (rootEnd == std::wstring::npos)
        return E_INVALIDARG;
    while (trimmed.size() > rootEnd + 1u && trimmed.back() == L'\\')
        trimmed.pop_back();
    normalized = std::filesystem::path(std::move(trimmed));
    InterlockedExchange(&sehRequestClaimed, 0);
    if (normalized.native().size() >= crashDirectory.size())
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    if (FAILED(StringCchCopyW(crashDirectory.data(), crashDirectory.size(), normalized.c_str())))
        return E_INVALIDARG;
    if (! dumpFinished)
        dumpFinished.reset(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    else if (! ResetEvent(dumpFinished.get()))
        return HRESULT_FROM_WIN32(GetLastError());
    if (! dumpFinished)
        return HRESULT_FROM_WIN32(GetLastError());
    if (! sehDumpRequest)
        sehDumpRequest.reset(CreateEventW(nullptr, FALSE, FALSE, nullptr));
    else if (! ResetEvent(sehDumpRequest.get()))
        return HRESULT_FROM_WIN32(GetLastError());
    if (! sehDumpRequest)
        return HRESULT_FROM_WIN32(GetLastError());
    if (! sehDumpThread)
        sehDumpThread.reset(CreateThread(nullptr, 0u, SehDumpWriter, nullptr, 0u, nullptr));
    if (! sehDumpThread)
        return HRESULT_FROM_WIN32(GetLastError());
    ULONG stackGuarantee = 65536u;
    (void)SetThreadStackGuarantee(&stackGuarantee);
    SetUnhandledExceptionFilter(Filter);
    std::set_terminate(Terminated);
    _set_invalid_parameter_handler(InvalidParameter);
    _set_purecall_handler(PureCall);
    (void)signal(SIGABRT, Aborted);
    CrashIoPath expanded{};
    const auto* ioPath = ReportIoPath(normalized.c_str(), expanded);
    if (! ioPath)
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    std::error_code error;
    std::filesystem::create_directories(std::filesystem::path(ioPath), error);
    if (error)
        return HRESULT_FROM_WIN32(static_cast<DWORD>(error.value()));
    return S_OK;
}
catch (const std::bad_alloc&)
{
    return E_OUTOFMEMORY;
}
catch (const std::filesystem::filesystem_error& error)
{
    return HRESULT_FROM_WIN32(static_cast<DWORD>(error.code().value()));
}

void RetainRecentCrashReports(const std::filesystem::path& directory)
{
    std::error_code enumerationError;
    const auto ioDirectory = ExtendedWin32Path(directory);
    std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> reports;
    for (std::filesystem::directory_iterator iterator(ioDirectory, enumerationError), end; ! enumerationError && iterator != end;
         iterator.increment(enumerationError))
    {
        const auto& report = *iterator;
        const auto name    = report.path().filename().native();
        if (! name.starts_with(kCrashReportPrefix) || report.path().extension() != L".dmp")
            continue;
        std::error_code error;
        if (! std::filesystem::is_regular_file(report.symlink_status(error)) || error)
            continue;
        const auto written = report.last_write_time(error);
        if (! error)
            reports.emplace_back(written, report.path());
    }
    if (enumerationError)
        return;

    // Order by the dump's write time. The leaf gives a deterministic tie-breaker.
    std::ranges::sort(reports, std::greater<>{});
    constexpr std::size_t kRetainedReportCount = 10;
    for (std::size_t index = kRetainedReportCount; index < reports.size(); ++index)
    {
        std::error_code error;
        const auto& dump = reports[index].second;
        if (! std::filesystem::remove(dump, error))
            continue;

        auto sidecar = dump;
        sidecar.replace_extension(L".record");
        if (std::filesystem::is_regular_file(std::filesystem::symlink_status(sidecar, error)) && ! error)
            std::filesystem::remove(sidecar, error);
    }
}

std::optional<std::filesystem::path> TakePendingCrashNotice(const std::filesystem::path& directory, bool interactive)
{
    if (! interactive)
        return std::nullopt;

    auto marker = directory / L"pending.txt";
    marker.make_preferred();
    CrashIoPath expanded{};
    const auto* ioPath = ReportIoPath(marker.c_str(), expanded);
    if (! ioPath)
        return std::nullopt;
    // The reader holds DELETE access with no delete sharing. A second ordinary
    // startup cannot claim the same marker while this one is reading it.
    wil::unique_handle pending(
        CreateFileW(ioPath, GENERIC_READ | DELETE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_DELETE_ON_CLOSE | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (! pending)
        return std::nullopt;

    std::array<wchar_t, CrashPathUnits> path{};
    DWORD bytes{};
    if (! ReadFile(pending.get(), path.data(), static_cast<DWORD>(sizeof(path)), &bytes, nullptr) || bytes == 0u || bytes >= sizeof(path) ||
        bytes % sizeof(wchar_t) != 0u)
        return directory;
    const std::wstring_view reportedPath(path.data(), bytes / sizeof(wchar_t));
    if (reportedPath.contains(L'\0'))
        return directory;

    const auto filename = std::filesystem::path(reportedPath).filename();
    if (! filename.native().starts_with(L"RedTilde-") || filename.extension() != L".dmp")
        return directory;
    return directory / filename;
}

bool CrashReportingPrepared() noexcept
{
    return crashDirectory[0] != L'\0' && static_cast<bool>(dumpFinished);
}
#if defined(ENABLE_TESTS)
[[noreturn]] void CrashProbe() noexcept
{
    wchar_t injection[2]{};
    failProbeDumpFlush =
        GetEnvironmentVariableW(L"REDTILDE_TEST_CRASH_DUMP_FLUSH", injection, static_cast<DWORD>(std::size(injection))) == 1u && injection[0] == L'1';
    Fatal(0xE05254FF);
}
#endif
} // namespace RedTilde

#include "Storage.h"
#include "PathSecurity.h"
#include "Recovery.h"
#include "TextUtilities.h"
#include <DxUi/DxUi.h>
#include <DxUi/Failure.h>
#include <DxUi/RichDocument.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <format>
#include <new>
#include <shlobj.h>
#include <stdexcept>
#include <wil/resource.h>

namespace RedTilde
{
#ifdef ENABLE_TESTS
namespace
{
thread_local AtomicWriteFailure atomicWriteFailure{};
thread_local AtomicWriteHook atomicWriteHook{};
thread_local void* atomicWriteContext{};
} // namespace
void SetAtomicWriteFailureForTest(AtomicWriteFailure failure) noexcept
{
    atomicWriteFailure = failure;
}
void SetAtomicWriteHookForTest(AtomicWriteHook hook, void* context) noexcept
{
    atomicWriteHook    = hook;
    atomicWriteContext = context;
}
#endif
namespace
{
constexpr std::size_t MaximumBytes = DefaultDocumentBytes;
std::atomic_uint64_t sequence{};
std::uint64_t FileTimeValue(FILETIME value) noexcept
{
    return (static_cast<std::uint64_t>(value.dwHighDateTime) << 32u) | value.dwLowDateTime;
}
HRESULT LastError() noexcept
{
    return HRESULT_FROM_WIN32(GetLastError());
}
FileStamp Stamp(const BY_HANDLE_FILE_INFORMATION& info, std::uint64_t hash) noexcept
{
    return {true,
            (static_cast<std::uint64_t>(info.nFileSizeHigh) << 32u) | info.nFileSizeLow,
            FileTimeValue(info.ftLastWriteTime),
            hash,
            info.dwVolumeSerialNumber,
            (static_cast<std::uint64_t>(info.nFileIndexHigh) << 32u) | info.nFileIndexLow};
}
std::uint64_t VolumeRootFingerprint(HANDLE file) noexcept
{
    wchar_t buffer[1024]{};
    const DWORD length = GetFinalPathNameByHandleW(file, buffer, static_cast<DWORD>(std::size(buffer)), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (length == 0u || length >= std::size(buffer))
        return 0u;
    const std::wstring_view path(buffer, length);
    std::wstring_view prefix;
    std::size_t lowerLimit{};
    if (path.starts_with(L"\\\\?\\UNC\\"))
    {
        const std::size_t serverEnd = path.find(L'\\', 8u);
        if (serverEnd == path.npos || serverEnd <= 8u || serverEnd + 1u >= path.size())
            return 0u;
        std::size_t shareEnd = path.find(L'\\', serverEnd + 1u);
        if (shareEnd == path.npos)
            shareEnd = path.size();
        if (shareEnd <= serverEnd + 1u)
            return 0u;
        prefix     = path.substr(0u, shareEnd);
        lowerLimit = serverEnd;
    }
    else if (path.starts_with(L"\\\\?\\") && path.size() >= 6u && path[5u] == L':')
    {
        prefix     = path.substr(0u, 6u);
        lowerLimit = 5u;
    }
    else
        return 0u;
    std::uint64_t hash = 14695981039346656037ull;
    for (std::size_t index = 0u; index < prefix.size(); ++index)
    {
        wchar_t ch = prefix[index];
        if (index < lowerLimit && ch >= L'A' && ch <= L'Z')
            ch = static_cast<wchar_t>(ch + (L'a' - L'A'));
        const auto unit = static_cast<std::uint16_t>(ch);
        hash ^= static_cast<unsigned char>(unit & 0xFFu);
        hash *= 1099511628211ull;
        hash ^= static_cast<unsigned char>((unit >> 8u) & 0xFFu);
        hash *= 1099511628211ull;
    }
    return hash ? hash : 1ull;
}
HRESULT CompleteIdentity(HANDLE file, FileStamp& stamp) noexcept
{
    FILE_ID_INFO info{};
    if (GetFileInformationByHandleEx(file, FileIdInfo, &info, sizeof(info)))
    {
        std::uint64_t low{}, high{};
        std::memcpy(&low, info.FileId.Identifier, sizeof(low));
        std::memcpy(&high, info.FileId.Identifier + sizeof(low), sizeof(high));
        if (! low && ! high && (stamp.fileIndex || stamp.fileIndexHigh))
        {
            if (! stamp.volume)
                stamp.volume = VolumeRootFingerprint(file);
            return S_OK;
        }
        stamp.volume        = info.VolumeSerialNumber;
        stamp.fileIndex     = low;
        stamp.fileIndexHigh = high;
        if (stamp.volume == 0u && (stamp.fileIndex || stamp.fileIndexHigh))
            stamp.volume = VolumeRootFingerprint(file);
        return S_OK;
    }
    const auto error = GetLastError();
    // Older remote providers can expose only BY_HANDLE_FILE_INFORMATION's
    // legacy identity. Preserve that capability without masking other failures,
    // and bind a normalized volume/share root fingerprint when dwVolumeSerialNumber is zero (such as WSL 2 9P).
    if (error == ERROR_INVALID_PARAMETER || error == ERROR_NOT_SUPPORTED || error == ERROR_INVALID_FUNCTION)
    {
        if (stamp.volume == 0u && (stamp.fileIndex || stamp.fileIndexHigh))
            stamp.volume = VolumeRootFingerprint(file);
        return S_OK;
    }
    return HRESULT_FROM_WIN32(error);
}
bool SameObject(const FileStamp& left, const FileStamp& right) noexcept
{
    return left.HasStableIdentity() && right.HasStableIdentity() && left.volume == right.volume && left.fileIndex == right.fileIndex &&
           left.fileIndexHigh == right.fileIndexHigh;
}

HRESULT ReadOpenedIdentity(HANDLE file, FileStamp& stamp, DWORD* links = nullptr) noexcept
{
    BY_HANDLE_FILE_INFORMATION info{};
    if (! GetFileInformationByHandle(file, &info))
        return LastError();
    if ((info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
        return HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
    if (links)
        *links = info.nNumberOfLinks;
    stamp = Stamp(info, 0);
    return CompleteIdentity(file, stamp);
}

HRESULT CheckGuardedName(const std::filesystem::path& path, const FileStamp& guarded, bool rejectHardlinkedTarget, bool refuseSurrogateReparse) noexcept
{
    const auto pathIo = ExtendedWin32Path(path);
    const DWORD flags = refuseSurrogateReparse ? FILE_FLAG_OPEN_REPARSE_POINT : FILE_ATTRIBUTE_NORMAL;
    wil::unique_handle selected(CreateFileW(pathIo.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, flags, nullptr));
    if (! selected)
    {
        const DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
            return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
        return HRESULT_FROM_WIN32(error);
    }
    if (refuseSurrogateReparse)
    {
        bool reparse{};
        const HRESULT verifyHr = VerifyDiskHandle(selected.get(), false, &reparse);
        if (FAILED(verifyHr))
            return reparse ? HRESULT_FROM_WIN32(ERROR_CANT_ACCESS_FILE) : (verifyHr == E_INVALIDARG ? HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED) : verifyHr);
    }
    FileStamp identity;
    DWORD links{};
    const auto result = ReadOpenedIdentity(selected.get(), identity, &links);
    if (FAILED(result))
        return result;
    if (! identity.HasStableIdentity())
        return FileIdentityUnavailable;
    if (! SameObject(identity, guarded) || identity.size != guarded.size || identity.modified != guarded.modified)
        return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
    return rejectHardlinkedTarget && links > 1u ? HRESULT_FROM_WIN32(ERROR_RETRY) : S_OK;
}

void RefreshPublishedTimestamp(const std::filesystem::path& path, FileStamp& stamp, bool refuseSurrogateReparse = false) noexcept
{
    const auto pathIo = ExtendedWin32Path(path);
    const DWORD flags = refuseSurrogateReparse ? FILE_FLAG_OPEN_REPARSE_POINT : FILE_ATTRIBUTE_NORMAL;
    wil::unique_handle published(
        CreateFileW(pathIo.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, flags, nullptr));
    if (! published)
        return;
    BY_HANDLE_FILE_INFORMATION info{};
    if (! GetFileInformationByHandle(published.get(), &info))
        return;
    auto refreshed = Stamp(info, stamp.hash);
    if (SUCCEEDED(CompleteIdentity(published.get(), refreshed)) && SameObject(refreshed, stamp) && refreshed.size == stamp.size)
        stamp.modified = refreshed.modified;
}
// Borrow one already-opened file at position zero. Both stable shared reads and
// protected in-place saves use this one bounded read/identity implementation.
HRESULT ReadOpenedStamp(HANDLE file, FileStamp& stamp) noexcept
{
    if (GetFileType(file) != FILE_TYPE_DISK)
        return E_INVALIDARG;
    BY_HANDLE_FILE_INFORMATION info{};
    if (! GetFileInformationByHandle(file, &info))
        return LastError();
    if ((info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0u)
        return HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
    std::array<char, 65536> chunk{};
    std::uint64_t hash = 14695981039346656037ull;
    std::uint64_t total{};
    for (;;)
    {
        DWORD count{};
        if (! ReadFile(file, chunk.data(), static_cast<DWORD>(chunk.size()), &count, nullptr))
            return LastError();
        if (count == 0u)
            break;
        total += count;
        for (DWORD i = 0u; i < count; ++i)
        {
            hash ^= static_cast<unsigned char>(chunk[i]);
            hash *= 1099511628211ull;
        }
    }
    BY_HANDLE_FILE_INFORMATION after{};
    if (! GetFileInformationByHandle(file, &after))
        return LastError();
    auto identity = Stamp(info, hash);
    if (identity != Stamp(after, hash) || identity.size != total)
        return HRESULT_FROM_WIN32(ERROR_RETRY);
    const auto identityResult = CompleteIdentity(file, identity);
    if (FAILED(identityResult))
        return identityResult;
    stamp = identity;
    return S_OK;
}
HRESULT ReadOpenedBytes(HANDLE file, std::string& bytes, FileStamp* stamp, std::size_t maximumBytes = MaximumBytes)
{
    if (GetFileType(file) != FILE_TYPE_DISK)
        return E_INVALIDARG;
    BY_HANDLE_FILE_INFORMATION info{};
    if (! GetFileInformationByHandle(file, &info))
        return LastError();
    const std::uint64_t fileSize = (static_cast<std::uint64_t>(info.nFileSizeHigh) << 32u) | info.nFileSizeLow;
    if ((info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fileSize > maximumBytes)
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    std::string staged(static_cast<std::size_t>(fileSize), '\0');
    std::size_t offset{};
    while (offset < staged.size())
    {
        DWORD count{};
        const DWORD chunk = static_cast<DWORD>(std::min<std::size_t>(staged.size() - offset, 1u << 20u));
        if (! ReadFile(file, staged.data() + offset, chunk, &count, nullptr))
            return LastError();
        if (count == 0u)
            return HRESULT_FROM_WIN32(ERROR_READ_FAULT);
        offset += count;
    }
    BY_HANDLE_FILE_INFORMATION after{};
    if (! GetFileInformationByHandle(file, &after))
        return LastError();
    auto identity = Stamp(info, ContentHash(staged));
    if (identity != Stamp(after, identity.hash))
        return HRESULT_FROM_WIN32(ERROR_RETRY);
    const auto identityResult = CompleteIdentity(file, identity);
    if (FAILED(identityResult))
        return identityResult;
    if (stamp)
        *stamp = identity;
    bytes.swap(staged);
    return S_OK;
}
bool MatchesSavedContent(const FileStamp& current, const FileStamp& expected) noexcept
{
    // A timestamp-only touch of the same file with identical bytes is harmless.
    return current.exists == expected.exists &&
           (! current.exists || (SameObject(current, expected) && current.size == expected.size && current.hash == expected.hash));
}
HRESULT NeedsExpectedComparison(
    const FileStamp& identity, const FileStamp* expected, bool sameIdentityOnly, const std::filesystem::path* baselinePath, bool& compare)
{
    compare = expected != nullptr;
    if (! expected || ! sameIdentityOnly || ! expected->HasStableIdentity())
        return S_OK;
    // A distinct Save As destination has picker overwrite consent. An alias of
    // either the saved object or its replaced original still needs the baseline.
    compare = ! identity.HasStableIdentity() || SameObject(identity, *expected);
    if (compare || ! baselinePath || baselinePath->empty())
        return S_OK;
    wil::unique_handle original(
        CreateFileW(baselinePath->c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (! original)
    {
        const auto error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? S_OK : HRESULT_FROM_WIN32(error);
    }
    BY_HANDLE_FILE_INFORMATION info{};
    if (! GetFileInformationByHandle(original.get(), &info))
        return LastError();
    auto baseline     = Stamp(info, 0);
    const auto result = CompleteIdentity(original.get(), baseline);
    if (FAILED(result))
        return result;
    compare = ! baseline.HasStableIdentity() || SameObject(identity, baseline);
    return S_OK;
}
} // namespace

std::uint64_t ContentHash(std::string_view bytes) noexcept
{
    std::uint64_t hash = 14695981039346656037ull;
    for (const char unit : bytes)
    {
        const auto value = static_cast<unsigned char>(unit);
        hash ^= value;
        hash *= 1099511628211ull;
    }
    return hash;
}

HRESULT ReadBytes(const std::filesystem::path& path, std::string& bytes, FileStamp* stamp, std::size_t maximumBytes) noexcept
try
{
    if (path.empty() || ! path.is_absolute() || ! IsValidWin32PathString(path.native()))
        return E_INVALIDARG;
    const auto ioPath = ExtendedWin32Path(path);
    wil::unique_handle file(CreateFileW(
        ioPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (! file)
        return LastError();
    return ReadOpenedBytes(file.get(), bytes, stamp, maximumBytes);
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}

HRESULT ObserveFileStamp(const std::filesystem::path& path, FileStamp& stamp) noexcept
try
{
    stamp = {};
    if (path.empty() || ! path.is_absolute() || ! IsValidWin32PathString(path.native()))
        return E_INVALIDARG;
    const auto ioPath = ExtendedWin32Path(path);
    wil::unique_handle file(CreateFileW(
        ioPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (! file)
        return LastError();
    return ReadOpenedStamp(file.get(), stamp);
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}

HRESULT ReadBytesNoReparse(const std::filesystem::path& path, std::string& bytes, FileStamp* stamp, std::size_t maximumBytes, bool* outReparseRejected) noexcept
try
{
    if (outReparseRejected)
        *outReparseRejected = false;
    if (path.empty() || ! path.is_absolute())
        return E_INVALIDARG;
    wil::unique_handle file;
    RETURN_IF_FAILED(OpenPinnedDiskEntry(path.native(), false, file, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, outReparseRejected));
    return ReadOpenedBytes(file.get(), bytes, stamp, maximumBytes);
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}

bool SharesImageNetworkRoot(std::wstring_view document, std::wstring_view image) noexcept
{
    // SDK image requests already contain canonical decoded UNC paths. Do not
    // reinterpret URI spelling or a local file://localhost authority here.
    const auto ordinary = [](std::wstring_view path) noexcept -> std::wstring_view
    {
        if (path.starts_with(L"\\\\?\\UNC\\"))
            return path.substr(8u);
        if (UncShareEnd(path) != path.npos)
            return path.substr(2u);
        return {};
    };
    document = ordinary(document);
    image    = ordinary(image);
    if (document.empty() || image.empty())
        return false;
    const auto as = document.find(L'\\'), bs = image.find(L'\\');
    if (as == document.npos || bs == image.npos || ! as || ! bs)
        return false;
    auto a = document.find(L'\\', as + 1u), b = image.find(L'\\', bs + 1u);
    a = a == document.npos ? document.size() : a;
    b = b == image.npos ? image.size() : b;
    return a > as + 1u && b > bs + 1u && CompareStringOrdinal(document.data(), static_cast<int>(as), image.data(), static_cast<int>(bs), TRUE) == CSTR_EQUAL &&
           EqualOrdinalIgnoreCase(document.substr(as + 1u, a - as - 1u), image.substr(bs + 1u, b - bs - 1u));
}
HRESULT ReadImageFileBytes(std::wstring_view path, std::string& bytes, const std::atomic_bool* cancel, std::size_t maximumBytes) noexcept
try
{
    if (cancel && cancel->load(std::memory_order_relaxed))
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    wil::unique_handle file;
    RETURN_IF_FAILED(OpenPinnedDiskEntry(path, false, file));
    std::string staged;
    RETURN_IF_FAILED(ReadOpenedBytes(file.get(), staged, nullptr, (std::min)(maximumBytes, std::size_t{16u * 1024u * 1024u})));
    if (cancel && cancel->load(std::memory_order_relaxed))
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    bytes.swap(staged);
    return S_OK;
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}
HRESULT LoadLocalDocumentImage(IWICImagingFactory* factory,
                               std::wstring_view path,
                               std::shared_ptr<const DxUi::RichText::RichImage>& image,
                               const std::atomic_bool* cancel) noexcept
{
    using DxUi::RichText::RichImage;
    if (path.starts_with(L"\\\\"))
        return E_ACCESSDENIED;
    std::string encoded;
#if defined(DXUI_HAS_MANUSCRIPT_TYPESETTING)
    if (path.size() >= 4u && EqualOrdinalIgnoreCase(path.substr(path.size() - 4u), L".svg"))
    {
        RETURN_IF_FAILED(ReadImageFileBytes(path, encoded, cancel, RichImage::MaximumSvgBytes));
        return RichImage::DecodeSvg(std::as_bytes(std::span(encoded)), image, cancel);
    }
#endif
    RETURN_IF_FAILED(ReadImageFileBytes(path, encoded, cancel));
    return RichImage::Decode(factory, std::as_bytes(std::span(encoded)), image, cancel);
}

HRESULT OpenImageDirectoryForNotifications(std::wstring_view path, wil::unique_handle& directory) noexcept
try
{
    wil::unique_handle staged;
    RETURN_IF_FAILED(OpenPinnedDiskEntry(path, true, staged, FILE_SHARE_READ, nullptr, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE));
    directory = std::move(staged);
    return S_OK;
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}

HRESULT WriteNewBytesDurable(const std::filesystem::path& path, std::string_view bytes, FileStamp& saved, std::size_t maximumBytes) noexcept
try
{
    if (! path.is_absolute() || ! IsValidWin32PathString(path.native()) || ! maximumBytes || maximumBytes > 64u * 1024u * 1024u)
        return E_INVALIDARG;
    if (bytes.size() > maximumBytes)
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    wil::unique_handle file(
        CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE | DELETE, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (! file)
        return LastError();
    auto removeFailed = wil::scope_exit([&]() noexcept
    {
        FILE_DISPOSITION_INFO disposition{TRUE};
        if (! SetFileInformationByHandle(file.get(), FileDispositionInfo, &disposition, sizeof(disposition)))
            OutputDebugStringW(L"RedTilde: could not retire an incomplete newly-created asset.\n");
    });
    DWORD written{};
    if (! bytes.empty() && ! WriteFile(file.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr))
        return LastError();
    if (written != bytes.size())
        return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
    if (! FlushFileBuffers(file.get()))
        return LastError();
    // A known explicit final timestamp avoids a stamp made before close's
    // deferred last-write update. No further data writes follow this point.
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    if (! SetFileTime(file.get(), nullptr, nullptr, &now) || ! FlushFileBuffers(file.get()))
        return LastError();
    BY_HANDLE_FILE_INFORMATION info{};
    if (! GetFileInformationByHandle(file.get(), &info))
        return LastError();
    auto stamp = Stamp(info, ContentHash(bytes));
    RETURN_IF_FAILED(CompleteIdentity(file.get(), stamp));
    if (stamp.size != bytes.size() || ! stamp.HasStableIdentity() || info.nNumberOfLinks != 1u)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    removeFailed.release();
    file.reset();
    RefreshPublishedTimestamp(path, stamp);
    saved = stamp;
    return S_OK;
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}

HRESULT RemoveCreatedBytesIfUnchanged(const std::filesystem::path& path, const FileStamp& expected, std::size_t maximumBytes) noexcept
try
{
    if (! path.is_absolute() || ! IsValidWin32PathString(path.native()) || ! expected.HasStableIdentity() || ! maximumBytes ||
        maximumBytes > 64u * 1024u * 1024u)
        return E_INVALIDARG;
    wil::unique_handle file(CreateFileW(
        path.c_str(), GENERIC_READ | DELETE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (! file)
    {
        const auto error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? S_FALSE : HRESULT_FROM_WIN32(error);
    }
    BY_HANDLE_FILE_INFORMATION info{};
    if (! GetFileInformationByHandle(file.get(), &info))
        return LastError();
    if ((info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) || info.nNumberOfLinks != 1u)
        return HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
    std::string bytes;
    FileStamp current;
    RETURN_IF_FAILED(ReadOpenedBytes(file.get(), bytes, &current, maximumBytes));
    if (current != expected)
        return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
    FILE_DISPOSITION_INFO disposition{TRUE};
    return SetFileInformationByHandle(file.get(), FileDispositionInfo, &disposition, sizeof(disposition)) ? S_OK : LastError();
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}

static HRESULT WriteBytesAtomicImpl(const std::filesystem::path& path,
                                    std::string_view bytes,
                                    const FileStamp* expected,
                                    FileStamp* saved,
                                    bool sameIdentityOnly,
                                    const std::filesystem::path* baselinePath,
                                    bool rejectHardlinkedTarget,
                                    bool* unsupportedReplacement,
                                    std::size_t maximumBytes,
                                    bool refuseSurrogateReparse,
                                    bool recoveryCheckpoint) noexcept
try
{
    if (unsupportedReplacement)
        *unsupportedReplacement = false;
    if (! path.is_absolute() || ! IsValidWin32PathString(path.native()))
        return E_INVALIDARG;
    if (baselinePath && ! baselinePath->empty() && ! IsValidWin32PathString(baselinePath->native()))
        return E_INVALIDARG;
    if (bytes.size() > maximumBytes)
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);

    const auto pathIo = ExtendedWin32Path(path);
    wil::unique_handle pinnedParent;
    if (refuseSurrogateReparse)
    {
        if (path.parent_path().empty())
            return E_INVALIDARG;
        bool parentReparse{};
        const HRESULT pinHr = OpenPinnedDiskEntry(path.parent_path().native(), true, pinnedParent, FILE_SHARE_READ | FILE_SHARE_WRITE, &parentReparse);
        if (FAILED(pinHr))
            return parentReparse ? HRESULT_FROM_WIN32(ERROR_CANT_ACCESS_FILE) : pinHr;
    }

    bool exists{};
    FileStamp beforeStaging;
    if (refuseSurrogateReparse)
    {
        wil::unique_handle selected(CreateFileW(
            pathIo.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        if (! selected)
        {
            const DWORD error = GetLastError();
            if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND)
                return HRESULT_FROM_WIN32(error);
        }
        else
        {
            bool reparse{};
            const HRESULT verifyHr = VerifyDiskHandle(selected.get(), false, &reparse);
            if (FAILED(verifyHr))
                return reparse ? HRESULT_FROM_WIN32(ERROR_CANT_ACCESS_FILE) : (verifyHr == E_INVALIDARG ? HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED) : verifyHr);
            exists            = true;
            const auto result = ReadOpenedIdentity(selected.get(), beforeStaging);
            if (FAILED(result))
                return result;
            if (! beforeStaging.HasStableIdentity())
                return FileIdentityUnavailable;
        }
    }
    else
    {
        const DWORD attributes = GetFileAttributesW(pathIo.c_str());
        exists                 = attributes != INVALID_FILE_ATTRIBUTES;
        if (! exists && GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND)
            return LastError();
        if (exists && (attributes & FILE_ATTRIBUTE_DIRECTORY))
            return HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
        if (exists)
        {
            wil::unique_handle selected(
                CreateFileW(pathIo.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
            if (! selected)
            {
                const DWORD error = GetLastError();
                if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
                    return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
                return HRESULT_FROM_WIN32(error);
            }
            const auto result = ReadOpenedIdentity(selected.get(), beforeStaging);
            if (FAILED(result))
                return result;
            if (! beforeStaging.HasStableIdentity())
                return FileIdentityUnavailable;
        }
    }
    std::filesystem::path temporary;
    std::filesystem::path temporaryIo;
    wil::unique_handle file;
    for (unsigned attempt = 0; attempt < 8 && ! file; ++attempt)
    {
        // Keep the staging leaf independent of the target's length, in the same directory for atomic publication.
        temporary   = path.parent_path() / std::format(L".redtilde-{}-{}-{}.tmp", GetCurrentProcessId(), GetTickCount64(), sequence.fetch_add(1));
        temporaryIo = ExtendedWin32Path(temporary);
        file.reset(CreateFileW(temporaryIo.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (! file && GetLastError() != ERROR_FILE_EXISTS)
            return LastError();
    }
    if (! file)
        return HRESULT_FROM_WIN32(ERROR_FILE_EXISTS);
    FileStamp writtenStamp;
    auto removeTemporary = wil::scope_exit([&]
    {
        file.reset(); // The share-none staging handle must close before deletion on every failure path.
        if (exists && writtenStamp.HasStableIdentity())
            (void)RemoveCreatedBytesIfUnchanged(temporaryIo, writtenStamp, maximumBytes);
        else
            DeleteFileW(temporaryIo.c_str());
    });
#ifdef ENABLE_TESTS
    if (atomicWriteFailure == AtomicWriteFailure::Write)
        return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
#endif
    std::size_t writtenTotal{};
    while (writtenTotal < bytes.size())
    {
        DWORD writtenChunk{};
        const DWORD chunk = static_cast<DWORD>(std::min<std::size_t>(bytes.size() - writtenTotal, 1u << 20u));
        if (! WriteFile(file.get(), bytes.data() + writtenTotal, chunk, &writtenChunk, nullptr))
            return LastError();
        if (writtenChunk != chunk)
            return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
        writtenTotal += writtenChunk;
    }
#ifdef ENABLE_TESTS
    if (atomicWriteFailure == AtomicWriteFailure::Flush)
        return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
    if (atomicWriteFailure == AtomicWriteFailure::FlushUnsupported)
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
#endif
    if (! FlushFileBuffers(file.get()))
        return LastError();
    // Metadata-only access is compatible with the exclusive writer. Keep this
    // object available while closing that writer so its final write time is visible.
    wil::unique_handle metadata;
    if (saved || exists)
    {
        metadata.reset(CreateFileW(temporaryIo.c_str(),
                                   0,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                   nullptr,
                                   OPEN_EXISTING,
                                   refuseSurrogateReparse ? FILE_FLAG_OPEN_REPARSE_POINT : FILE_ATTRIBUTE_NORMAL,
                                   nullptr));
        if (! metadata)
            return LastError();
    }
    file.reset();
    if (metadata)
    {
        BY_HANDLE_FILE_INFORMATION info{};
        if (! GetFileInformationByHandle(metadata.get(), &info))
            return LastError();
        writtenStamp = Stamp(info, ContentHash(bytes));
        if (writtenStamp.size != bytes.size())
            return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
        const auto identityResult = CompleteIdentity(metadata.get(), writtenStamp);
        if (FAILED(identityResult))
            return identityResult;
        metadata.reset();
    }
#ifdef ENABLE_TESTS
    if (atomicWriteHook)
        atomicWriteHook(AtomicWriteCheckpoint::Staged, path, atomicWriteContext);
#endif
    wil::unique_handle guard;
    FileStamp guarded;
    bool finalExists{};
    if (refuseSurrogateReparse)
    {
        // Open directly with FILE_FLAG_OPEN_REPARSE_POINT so symlinks are never traversed.
        guard.reset(CreateFileW(
            pathIo.c_str(), GENERIC_READ | DELETE, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        if (! guard)
        {
            const DWORD error = GetLastError();
            if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
                finalExists = false;
            else if (error == ERROR_SHARING_VIOLATION)
                return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
            else
                return HRESULT_FROM_WIN32(error);
        }
        else
        {
            finalExists = true;
            bool reparse{};
            const HRESULT verifyHr = VerifyDiskHandle(guard.get(), false, &reparse);
            if (FAILED(verifyHr))
                return reparse ? HRESULT_FROM_WIN32(ERROR_CANT_ACCESS_FILE) : (verifyHr == E_INVALIDARG ? HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED) : verifyHr);
        }
        if (finalExists != exists)
            return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
    }
    else
    {
        const DWORD finalAttributes = GetFileAttributesW(pathIo.c_str());
        finalExists                 = finalAttributes != INVALID_FILE_ATTRIBUTES;
        if (! finalExists && GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND)
            return LastError();
        if (finalExists && (finalAttributes & FILE_ATTRIBUTE_DIRECTORY))
            return HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
        if (finalExists != exists)
            return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
        if (finalExists)
        {
            // ReplaceFileW can publish while this handle stays open. Deny writers on
            // the selected object, then recheck the name before the pathname commit.
            guard.reset(CreateFileW(
                pathIo.c_str(), GENERIC_READ | DELETE, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
            if (! guard)
            {
                const DWORD error = GetLastError();
                if (error == ERROR_SHARING_VIOLATION || error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
                    return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
                return HRESULT_FROM_WIN32(error);
            }
        }
    }
    if (finalExists)
    {
        DWORD links{};
        const auto identityResult = ReadOpenedIdentity(guard.get(), guarded, &links);
        if (FAILED(identityResult))
            return identityResult;
        if (! guarded.HasStableIdentity())
            return FileIdentityUnavailable;
        if (! SameObject(guarded, beforeStaging))
            return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
        if (rejectHardlinkedTarget && links > 1u)
            return HRESULT_FROM_WIN32(ERROR_RETRY);
        bool compareExpected{};
        const auto comparison = NeedsExpectedComparison(guarded, expected, sameIdentityOnly, baselinePath, compareExpected);
        if (FAILED(comparison))
            return comparison;
        if (compareExpected)
        {
            if (expected->exists && ! expected->HasStableIdentity())
                return FileIdentityUnavailable;
            if (! SameObject(guarded, *expected) || guarded.size != expected->size)
                return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
            if (guarded.size > maximumBytes)
            {
                const HRESULT result = ReadOpenedStamp(guard.get(), guarded);
                if (FAILED(result))
                    return result;
            }
            else
            {
                std::string previous;
                const HRESULT result = ReadOpenedBytes(guard.get(), previous, &guarded, maximumBytes);
                if (FAILED(result))
                    return result;
            }
            if (! guarded.HasStableIdentity())
                return FileIdentityUnavailable;
            if (! MatchesSavedContent(guarded, *expected))
                return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
        }
        else if (guarded != beforeStaging)
            return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
#ifdef ENABLE_TESTS
        if (atomicWriteHook)
            atomicWriteHook(AtomicWriteCheckpoint::BeforeGuardedNameCheck, path, atomicWriteContext);
#endif
        const auto named = CheckGuardedName(path, guarded, rejectHardlinkedTarget, refuseSurrogateReparse);
        if (FAILED(named))
            return named;
    }
    else if (expected && ! sameIdentityOnly && expected->exists)
        return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);

    if (finalExists)
    {
#ifdef ENABLE_TESTS
        if (atomicWriteFailure == AtomicWriteFailure::ReplaceUnsupported)
        {
            if (unsupportedReplacement)
                *unsupportedReplacement = true;
            guard.reset();
            if (atomicWriteHook)
                atomicWriteHook(AtomicWriteCheckpoint::ReplacementUnsupported, path, atomicWriteContext);
            return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
        }
#endif
        const auto replace = [&]() noexcept -> DWORD
        {
#ifdef ENABLE_TESTS
            if (atomicWriteFailure == AtomicWriteFailure::RemoveReplaced)
                return ERROR_UNABLE_TO_REMOVE_REPLACED;
#endif
            return ReplaceFileW(pathIo.c_str(), temporaryIo.c_str(), nullptr, 0, nullptr, nullptr) ? ERROR_SUCCESS : GetLastError();
        };
        auto error = replace();
        // ERROR_UNABLE_TO_REMOVE_REPLACED retains both original names. Hold the
        // destination guard and recheck both identities before reusing the flushed file.
        if (error == ERROR_UNABLE_TO_REMOVE_REPLACED && writtenStamp.HasStableIdentity())
        {
            for (const DWORD delay : {5u, 20u})
            {
                if (error != ERROR_UNABLE_TO_REMOVE_REPLACED)
                    break;
#ifdef ENABLE_TESTS
                if (atomicWriteHook)
                    atomicWriteHook(recoveryCheckpoint ? AtomicWriteCheckpoint::BeforeRecoveryRetry : AtomicWriteCheckpoint::BeforeImmediateRetry,
                                    temporary,
                                    atomicWriteContext);
#endif
                // Only the leased recovery worker can wait. All other callers retry immediately after verification.
                if (recoveryCheckpoint)
                    Sleep(delay);
                // Instability here is a conflict. ERROR_RETRY would instead let
                // SaveDocument restart and possibly switch to its hard-link path.
                const auto verified = [](HRESULT result) noexcept
                { return result == HRESULT_FROM_WIN32(ERROR_RETRY) ? HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH) : result; };
                wil::unique_handle staged;
                if (refuseSurrogateReparse)
                    RETURN_IF_FAILED(verified(OpenPinnedDiskEntry(temporaryIo.native(), false, staged)));
                else
                {
                    staged.reset(CreateFileW(temporaryIo.c_str(),
                                             GENERIC_READ,
                                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                             nullptr,
                                             OPEN_EXISTING,
                                             FILE_ATTRIBUTE_NORMAL,
                                             nullptr));
                    if (! staged)
                        return verified(LastError());
                }
                std::string observed;
                FileStamp latest;
                RETURN_IF_FAILED(verified(ReadOpenedBytes(staged.get(), observed, &latest, maximumBytes)));
                if (latest != writtenStamp || observed != bytes)
                    return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
                RETURN_IF_FAILED(verified(CheckGuardedName(temporaryIo, writtenStamp, rejectHardlinkedTarget, refuseSurrogateReparse)));
                RETURN_IF_FAILED(verified(CheckGuardedName(pathIo, guarded, rejectHardlinkedTarget, refuseSurrogateReparse)));
                staged.reset();
                error = replace();
            }
        }
        if (error != ERROR_SUCCESS)
        {
            const bool unsupported = error == ERROR_NOT_SUPPORTED || error == ERROR_INVALID_FUNCTION || error == ERROR_CALL_NOT_IMPLEMENTED;
            if (unsupported)
            {
                const auto named = CheckGuardedName(pathIo, guarded, rejectHardlinkedTarget, refuseSurrogateReparse);
                if (FAILED(named))
                    return named;
                guard.reset();
                // Providers without ReplaceFileW (such as WSL 2 9P) still support single-link atomic replacement via MoveFileExW.
                if (! MoveFileExW(temporaryIo.c_str(), pathIo.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                {
                    const auto moveError = GetLastError();
                    const bool moveUnsupported =
                        moveError == ERROR_NOT_SUPPORTED || moveError == ERROR_INVALID_FUNCTION || moveError == ERROR_CALL_NOT_IMPLEMENTED;
                    if (unsupportedReplacement)
                        *unsupportedReplacement = moveUnsupported;
#ifdef ENABLE_TESTS
                    if (moveUnsupported && atomicWriteHook)
                        atomicWriteHook(AtomicWriteCheckpoint::ReplacementUnsupported, path, atomicWriteContext);
#endif
                    return HRESULT_FROM_WIN32(moveError == ERROR_SHARING_VIOLATION ? ERROR_REVISION_MISMATCH : moveError);
                }
            }
            else
            {
                if (unsupportedReplacement)
                    *unsupportedReplacement = false;
                return HRESULT_FROM_WIN32(error == ERROR_SHARING_VIOLATION ? ERROR_REVISION_MISMATCH : error);
            }
        }
    }
    else if (! MoveFileExW(temporaryIo.c_str(), pathIo.c_str(), MOVEFILE_WRITE_THROUGH))
    {
        const DWORD error = GetLastError();
        return HRESULT_FROM_WIN32(error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS ? ERROR_REVISION_MISMATCH : error);
    }
    guard.reset();
    removeTemporary.release();
#ifdef ENABLE_TESTS
    if (atomicWriteHook)
        atomicWriteHook(AtomicWriteCheckpoint::BeforeTimestampRefresh, path, atomicWriteContext);
#endif
    if (saved)
    {
        RefreshPublishedTimestamp(path, writtenStamp, refuseSurrogateReparse);
        *saved = writtenStamp;
    }
#ifdef ENABLE_TESTS
    if (atomicWriteHook)
        atomicWriteHook(AtomicWriteCheckpoint::Published, path, atomicWriteContext);
#endif
    return S_OK;
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}
catch (const std::filesystem::filesystem_error& error)
{
    return HRESULT_FROM_WIN32(static_cast<DWORD>(error.code().value()));
}

HRESULT WriteBytesAtomic(const std::filesystem::path& path,
                         std::string_view bytes,
                         const FileStamp* expected,
                         FileStamp* saved,
                         bool sameIdentityOnly,
                         const std::filesystem::path* baselinePath,
                         bool rejectHardlinkedTarget,
                         bool* unsupportedReplacement,
                         std::size_t maximumBytes,
                         bool refuseSurrogateReparse) noexcept
{
    return WriteBytesAtomicImpl(path,
                                bytes,
                                expected,
                                saved,
                                sameIdentityOnly,
                                baselinePath,
                                rejectHardlinkedTarget,
                                unsupportedReplacement,
                                maximumBytes,
                                refuseSurrogateReparse,
                                false);
}

HRESULT WriteRecoveryCheckpoint(const std::filesystem::path& path, std::string_view bytes) noexcept
{
    return WriteBytesAtomicImpl(path, bytes, nullptr, nullptr, false, nullptr, true, nullptr, MaximumRecoveryBytes, true, true);
}

HRESULT LoadDocument(const std::filesystem::path& path, StoredDocument& document, std::size_t* rejectedUnits) noexcept
try
{
    if (rejectedUnits)
        *rejectedUnits = 0;
    std::string bytes;
    StoredDocument staged;
    const HRESULT result = ReadBytes(path, bytes, &staged.stamp);
    if (FAILED(result))
        return result;
    staged.bom         = bytes.starts_with("\xEF\xBB\xBF");
    const auto encoded = std::string_view(bytes).substr(staged.bom ? 3u : 0u);
    // The SDK decoder deliberately stops at editor capacity. Count bounded,
    // validated input first so the app can explain the actual rejected length.
    if (! encoded.empty())
    {
        const int units = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, encoded.data(), static_cast<int>(encoded.size()), nullptr, 0);
        if (units == 0)
            return HRESULT_FROM_WIN32(ERROR_NO_UNICODE_TRANSLATION);
        if (static_cast<std::size_t>(units) > DxUi::RichText::Document::MaximumUnits)
        {
            if (rejectedUnits)
                *rejectedUnits = static_cast<std::size_t>(units);
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
    }
    const auto decoded = DxUi::RichText::TryDecodeUtf8(encoded, staged.text);
    if (decoded != DxUi::RichText::SourceResult::Success)
        return HRESULT_FROM_WIN32(decoded == DxUi::RichText::SourceResult::CapacityExceeded ? ERROR_FILE_TOO_LARGE : ERROR_NO_UNICODE_TRANSLATION);
    if (staged.text.size() > DxUi::RichText::Document::MaximumUnits)
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    // The pinned decoder admits U+0000 for counted editor source; documents still reject NUL.
    if (! DxUi::RichText::IsValidUtf16(staged.text))
        return HRESULT_FROM_WIN32(ERROR_NO_UNICODE_TRANSLATION);
    document = std::move(staged);
    return S_OK;
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}
catch (const std::invalid_argument&)
{
    return HRESULT_FROM_WIN32(ERROR_NO_UNICODE_TRANSLATION);
}
catch (const std::length_error&)
{
    return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
}

namespace
{
HRESULT SaveProtectedDocument(const std::filesystem::path& target,
                              const std::filesystem::path& originalPath,
                              std::wstring_view text,
                              std::string_view bytes,
                              bool bom,
                              const FileStamp* expected,
                              FileStamp& saved,
                              bool sameIdentityOnly,
                              const std::filesystem::path* baselinePath,
                              const SaveRecoveryContext* recovery)
{
    // Deny cooperative writers/deletion across every alias until publication.
    // The earlier metadata-only probe is already closed; any concurrent metadata probe still shares all access.
    wil::unique_handle file(CreateFileW(target.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (! file)
        return LastError();
    BY_HANDLE_FILE_INFORMATION info{};
    if (! GetFileInformationByHandle(file.get(), &info))
        return LastError();
    auto current          = Stamp(info, 0);
    const auto identified = CompleteIdentity(file.get(), current);
    if (FAILED(identified))
        return identified;
    if (! current.HasStableIdentity())
        return FileIdentityUnavailable;
    bool compare{};
    const auto comparison = NeedsExpectedComparison(current, expected, sameIdentityOnly, baselinePath, compare);
    if (FAILED(comparison))
        return comparison;
    if (compare)
    {
        if (expected->exists && ! expected->HasStableIdentity())
            return FileIdentityUnavailable;
        if (! SameObject(current, *expected) || current.size != expected->size)
            return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
        std::string previous;
        const auto read = ReadOpenedBytes(file.get(), previous, &current);
        if (FAILED(read))
            return read;
        if (! MatchesSavedContent(current, *expected))
            return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
    }
    if (! recovery)
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    SaveRecoveryProtection protection;
    const RecoverySnapshot snapshot{std::wstring(text), originalPath, bom, recovery->selection, recovery->generation};
    const auto admitted = protection.Admit(recovery->dataDirectory, snapshot);
    if (FAILED(admitted))
        return admitted;
#ifdef ENABLE_TESTS
    if (atomicWriteHook)
        atomicWriteHook(AtomicWriteCheckpoint::InPlaceProtected, target, atomicWriteContext);
    if (atomicWriteFailure == AtomicWriteFailure::InPlaceWrite)
        return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
#endif
    wil::unique_handle metadata(
        CreateFileW(target.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (! metadata)
        return LastError();
    if (! SetFilePointerEx(file.get(), LARGE_INTEGER{}, nullptr, FILE_BEGIN))
        return LastError();
    DWORD written{};
#ifdef ENABLE_TESTS
    if (atomicWriteFailure == AtomicWriteFailure::InPlacePartialWrite)
    {
        const auto partial = static_cast<DWORD>((std::max)(std::size_t{1u}, bytes.size() / 2u));
        if (! bytes.empty() && ! WriteFile(file.get(), bytes.data(), partial, &written, nullptr))
            return LastError();
        if (atomicWriteHook)
            atomicWriteHook(AtomicWriteCheckpoint::InPlacePartialWritten, target, atomicWriteContext);
        return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
    }
#endif
    if (! bytes.empty() && ! WriteFile(file.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr))
        return LastError();
    if (written != bytes.size() || ! SetEndOfFile(file.get()))
        return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
#ifdef ENABLE_TESTS
    if (atomicWriteFailure == AtomicWriteFailure::InPlaceFlush)
        return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
#endif
    if (! FlushFileBuffers(file.get()))
        return LastError();
    // Pin an explicit final timestamp before closing so remote providers do not
    // advance ftLastWriteTime asynchronously after handle close.
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    if (! SetFileTime(file.get(), nullptr, nullptr, &now) || ! FlushFileBuffers(file.get()))
        return LastError();
    file.reset(); // Publish final write time before reading metadata, never content readback.
    BY_HANDLE_FILE_INFORMATION after{};
    if (! GetFileInformationByHandle(metadata.get(), &after))
        return LastError();
    auto result         = Stamp(after, ContentHash(bytes));
    const auto identity = CompleteIdentity(metadata.get(), result);
    if (FAILED(identity))
        return identity;
    if (result.size != bytes.size() || ! SameObject(current, result))
        return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
    metadata.reset();
#ifdef ENABLE_TESTS
    if (atomicWriteHook)
        atomicWriteHook(AtomicWriteCheckpoint::BeforeTimestampRefresh, target, atomicWriteContext);
#endif
    RefreshPublishedTimestamp(target, result);
    saved = result;
    (void)protection.Retire(); // Failure is logged; a valid extra recovery copy remains available.
#ifdef ENABLE_TESTS
    if (atomicWriteHook)
        atomicWriteHook(AtomicWriteCheckpoint::Published, target, atomicWriteContext);
#endif
    return S_OK;
}
HRESULT ResolveSymbolicTarget(const std::filesystem::path& path, wil::unique_handle& followed, std::filesystem::path& target, wil::unique_handle& link)
{
    const auto attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || ! (attributes & FILE_ATTRIBUTE_REPARSE_POINT))
        return S_OK;
    wil::unique_handle probe(
        CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    FILE_ATTRIBUTE_TAG_INFO tag{};
    if (! probe || ! GetFileInformationByHandleEx(probe.get(), FileAttributeTagInfo, &tag, sizeof(tag)))
        return LastError();
    if (! IsReparseTagNameSurrogate(tag.ReparseTag))
        return S_OK; // Cloud and other non-name-surrogate tags retain their provider path.
    probe.reset(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (! probe || ! GetFileInformationByHandleEx(probe.get(), FileAttributeTagInfo, &tag, sizeof(tag)))
        return LastError();
    if (! IsReparseTagNameSurrogate(tag.ReparseTag))
        return HRESULT_FROM_WIN32(ERROR_RETRY);
    // Follow again after acquiring the entry lease: its target may have changed
    // between the caller's first metadata probe and this protected resolution.
    wil::unique_handle current(
        CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (! current)
        return LastError();
    const auto count = GetFinalPathNameByHandleW(current.get(), nullptr, 0u, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (! count)
        return LastError();
    if (count > 32767u)
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    std::wstring name(count + 1u, L'\0');
    const auto length = GetFinalPathNameByHandleW(current.get(), name.data(), static_cast<DWORD>(name.size()), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (! length)
        return LastError();
    if (length >= name.size())
        return HRESULT_FROM_WIN32(ERROR_RETRY);
    name.resize(length);
    target = name;
    followed.swap(current);
    link.swap(probe); // Keep the chosen link entry intact while its target is saved.
    return S_OK;
}
} // namespace

HRESULT SaveDocument(const std::filesystem::path& path,
                     std::wstring_view text,
                     bool bom,
                     const FileStamp* expected,
                     FileStamp& saved,
                     bool sameIdentityOnly,
                     const std::filesystem::path* baselinePath,
                     const SaveRecoveryContext* recovery) noexcept
try
{
    if (! path.is_absolute() || ! IsValidWin32PathString(path.native()))
        return E_INVALIDARG;
    if (baselinePath && ! baselinePath->empty() && ! IsValidWin32PathString(baselinePath->native()))
        return E_INVALIDARG;
    if (text.size() > DxUi::RichText::Document::MaximumUnits)
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    if (text.find(L'\0') != text.npos)
        return HRESULT_FROM_WIN32(ERROR_NO_UNICODE_TRANSLATION);
    std::string bytes = bom ? "\xEF\xBB\xBF" : "";
    std::string encoded;
    const auto encodedResult = DxUi::RichText::TryEncodeUtf8(text, encoded);
    if (encodedResult != DxUi::RichText::SourceResult::Success)
        return HRESULT_FROM_WIN32(encodedResult == DxUi::RichText::SourceResult::CapacityExceeded ? ERROR_FILE_TOO_LARGE : ERROR_NO_UNICODE_TRANSLATION);
    bytes += encoded;
    for (unsigned attempt = 0u; attempt < 2u; ++attempt)
    {
        std::filesystem::path target = path;
        wil::unique_handle link;
        bool protectInPlace{};
        {
            wil::unique_handle metadata(
                CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
            if (! metadata)
            {
                const auto error = GetLastError();
                if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND)
                    return HRESULT_FROM_WIN32(error);
                if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES)
                    return HRESULT_FROM_WIN32(error); // Never replace a dangling link entry.
            }
            else
            {
                BY_HANDLE_FILE_INFORMATION info{};
                if (! GetFileInformationByHandle(metadata.get(), &info))
                    return LastError();
                if (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                    return HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
                const auto resolved = ResolveSymbolicTarget(path, metadata, target, link);
                if (FAILED(resolved))
                    return resolved;
                if (! GetFileInformationByHandle(metadata.get(), &info))
                    return LastError();
                if (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                    return HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
                protectInPlace = info.nNumberOfLinks > 1u;
            }
        }
        if (protectInPlace)
            return SaveProtectedDocument(target, path, text, bytes, bom, expected, saved, sameIdentityOnly, baselinePath, recovery);
        bool unsupportedReplacement{};
        const auto result = WriteBytesAtomic(target, bytes, expected, &saved, sameIdentityOnly, baselinePath, true, &unsupportedReplacement);
        // Only an explicit unsupported result from replacement permits this
        // fallback. Staging, access and sharing failures never authorize writes.
        // Reuse the same identity lock and independently durable recovery as a
        // hard-link save; the previous saved stamp survives partial failure.
        if (unsupportedReplacement)
            return SaveProtectedDocument(target, path, text, bytes, bom, expected, saved, sameIdentityOnly, baselinePath, recovery);
        if (result != HRESULT_FROM_WIN32(ERROR_RETRY))
            return result;
        // A new hard-link alias appeared during staging. Re-evaluate once;
        // ordinary conflicts and unsupported recovery still decline unchanged.
    }
    return HRESULT_FROM_WIN32(ERROR_RETRY);
}
catch (const std::bad_alloc&)
{
    DxUi::Failure::FailAllocation();
}
catch (const std::invalid_argument&)
{
    return HRESULT_FROM_WIN32(ERROR_NO_UNICODE_TRANSLATION);
}
catch (const std::filesystem::filesystem_error& error)
{
    return HRESULT_FROM_WIN32(static_cast<DWORD>(error.code().value()));
}

std::wstring ErrorText(HRESULT result)
{
    wchar_t message[512]{};
    if (FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                       nullptr,
                       static_cast<DWORD>(result),
                       0,
                       message,
                       static_cast<DWORD>(std::size(message)),
                       nullptr))
        return message;
    return std::format(L"Error 0x{:08X}", static_cast<unsigned>(result));
}

std::filesystem::path DefaultDataDirectory()
{
    wil::unique_cotaskmem_string local;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, local.put())))
        return {};
    return std::filesystem::path(local.get()) / L"RedTilde";
}
} // namespace RedTilde

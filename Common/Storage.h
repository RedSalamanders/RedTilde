#pragma once
#include <DxUi/RichDocument.h>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <wil/resource.h>
#include <windows.h>

struct IWICImagingFactory;
namespace DxUi::RichText
{
class RichImage;
}

namespace RedTilde
{
#ifdef ENABLE_TESTS
// Thread-local faults affect only an explicitly directed native storage test.
// Production builds contain neither this control nor its injection branches.
enum class AtomicWriteFailure
{
    None,
    Write,
    Flush,
    FlushUnsupported,
    ReplaceUnsupported,
    RemoveReplaced,
    InPlaceWrite,
    InPlacePartialWrite,
    InPlaceFlush
};
void SetAtomicWriteFailureForTest(AtomicWriteFailure failure) noexcept;
enum class AtomicWriteCheckpoint
{
    Staged,
    BeforeGuardedNameCheck,
    ReplacementUnsupported,
    BeforeRecoveryRetry,
    BeforeImmediateRetry,
    BeforeTimestampRefresh,
    Published,
    InPlaceProtected,
    InPlacePartialWritten
};
using AtomicWriteHook = void (*)(AtomicWriteCheckpoint, const std::filesystem::path&, void*) noexcept;
void SetAtomicWriteHookForTest(AtomicWriteHook hook, void* context) noexcept;
#endif
struct FileStamp
{
    bool exists{};
    std::uint64_t size{}, modified{}, hash{};
    std::uint64_t volume{}, fileIndex{}, fileIndexHigh{};
    [[nodiscard]] bool HasStableIdentity() const noexcept
    {
        return volume != 0u && (fileIndex != 0u || fileIndexHigh != 0u);
    }
    bool operator==(const FileStamp&) const = default;
};
inline constexpr HRESULT FileIdentityUnavailable = HRESULT_FROM_WIN32(ERROR_FILE_IDENTITY_NOT_PERSISTENT);
struct StoredDocument
{
    std::wstring text;
    bool bom{};
    FileStamp stamp;
};
// An admitted document save owns these values independently of ordinary
// coalesced autosave. Hard-link writes require a separate durable save copy.
struct SaveRecoveryContext
{
    std::filesystem::path dataDirectory;
    DxUi::RichText::Selection selection;
    std::uint64_t generation{};
};
inline constexpr std::size_t MaximumDocumentUtf8Bytes = 3u * DxUi::RichText::Document::MaximumUnits;
// Keep a bounded allowance to report the decoded length of oversized files.
inline constexpr std::size_t DefaultDocumentBytes = 4u * DxUi::RichText::Document::MaximumUnits + 4096u;
[[nodiscard]] HRESULT ReadBytes(const std::filesystem::path& path,
                                std::string& bytes,
                                FileStamp* stamp         = nullptr,
                                std::size_t maximumBytes = DefaultDocumentBytes) noexcept;
// Observe a regular file's identity and streaming content hash without buffering the file in memory.
[[nodiscard]] HRESULT ObserveFileStamp(const std::filesystem::path& path, FileStamp& stamp) noexcept;
[[nodiscard]] HRESULT ReadBytesNoReparse(const std::filesystem::path& path,
                                         std::string& bytes,
                                         FileStamp* stamp         = nullptr,
                                         std::size_t maximumBytes = DefaultDocumentBytes,
                                         bool* outReparseRejected = nullptr) noexcept;
// Worker-only image I/O. Pin checked parents while opening each component, refuse
// name-surrogate reparse points and read at most 16 MiB through the retained file.
// Network permission and same-share admission are the transport caller's policy.
[[nodiscard]] bool SharesImageNetworkRoot(std::wstring_view document, std::wstring_view image) noexcept;
[[nodiscard]] HRESULT ReadImageFileBytes(std::wstring_view path,
                                         std::string& bytes,
                                         const std::atomic_bool* cancel = nullptr,
                                         std::size_t maximumBytes       = 16u * 1024u * 1024u) noexcept;
[[nodiscard]] HRESULT LoadLocalDocumentImage(IWICImagingFactory* factory,
                                             std::wstring_view path,
                                             std::shared_ptr<const DxUi::RichText::RichImage>& image,
                                             const std::atomic_bool* cancel) noexcept;
// The returned directory handle is overlapped and permits ordinary rename/write
// notifications. Setup uses the same parent/reparse checks as the image reader.
[[nodiscard]] HRESULT OpenImageDirectoryForNotifications(std::wstring_view path, wil::unique_handle& directory) noexcept;
// App-created binary assets only: never replace a pre-existing entry. The
// bounded caller allowance does not change the document read/write limit.
[[nodiscard]] HRESULT WriteNewBytesDurable(const std::filesystem::path& path, std::string_view bytes, FileStamp& saved, std::size_t maximumBytes) noexcept;
// Remove only the same unchanged single-link file under a write/delete-deny
// handle. Foreign/replaced/modified/reparse entries remain untouched.
[[nodiscard]] HRESULT RemoveCreatedBytesIfUnchanged(const std::filesystem::path& path, const FileStamp& expected, std::size_t maximumBytes) noexcept;
// Worker only. Retry a transient failure to remove a leased recovery snapshot.
[[nodiscard]] HRESULT WriteRecoveryCheckpoint(const std::filesystem::path& path, std::string_view bytes) noexcept;
// The optional flag identifies only an unsupported native replacement. An
// equal HRESULT from another phase cannot authorize non-atomic publication.
[[nodiscard]] HRESULT WriteBytesAtomic(const std::filesystem::path& path,
                                       std::string_view bytes,
                                       const FileStamp* expected                 = nullptr,
                                       FileStamp* saved                          = nullptr,
                                       bool sameIdentityOnly                     = false,
                                       const std::filesystem::path* baselinePath = nullptr,
                                       bool rejectHardlinkedTarget               = false,
                                       bool* unsupportedReplacement              = nullptr,
                                       std::size_t maximumBytes                  = DefaultDocumentBytes,
                                       bool refuseSurrogateReparse               = false) noexcept;
[[nodiscard]] HRESULT LoadDocument(const std::filesystem::path& path, StoredDocument& document, std::size_t* rejectedUnits = nullptr) noexcept;
[[nodiscard]] HRESULT SaveDocument(const std::filesystem::path& path,
                                   std::wstring_view text,
                                   bool bom,
                                   const FileStamp* expected,
                                   FileStamp& saved,
                                   bool sameIdentityOnly                     = false,
                                   const std::filesystem::path* baselinePath = nullptr,
                                   const SaveRecoveryContext* recovery       = nullptr) noexcept;
[[nodiscard]] std::wstring ErrorText(HRESULT result);
[[nodiscard]] std::filesystem::path DefaultDataDirectory();
[[nodiscard]] std::uint64_t ContentHash(std::string_view bytes) noexcept;
} // namespace RedTilde

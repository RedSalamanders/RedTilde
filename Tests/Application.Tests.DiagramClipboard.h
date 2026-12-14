#pragma once

#include <windows.h>

#include <format>
#include <wil/resource.h>
#include <wil/result.h>

namespace RedTilde::Tests
{
// Test child only. A dedicated desktop in the noninteractive window station
// keeps clipboard operations away from the person's interactive station.
class DiagramClipboardStation final
{
public:
    DiagramClipboardStation()                                          = default;
    DiagramClipboardStation(const DiagramClipboardStation&)            = delete;
    DiagramClipboardStation& operator=(const DiagramClipboardStation&) = delete;
    ~DiagramClipboardStation() noexcept
    {
        if (_attachedProcess)
        {
            _activeThread  = 0u;
            _activeStation = nullptr;
            (void)SetProcessWindowStation(_previousStation);
        }
    }

    HRESULT Start()
    {
        _previousStation = GetProcessWindowStation();
        if (! _previousStation)
            return HRESULT_FROM_WIN32(ERROR_INVALID_STATE);
        USEROBJECTFLAGS flags{};
        DWORD required{};
        if (! GetUserObjectInformationW(_previousStation, UOI_FLAGS, &flags, sizeof(flags), &required))
            return HRESULT_FROM_WIN32(GetLastError());
        if ((flags.dwFlags & WSF_VISIBLE) == 0u)
            return E_UNEXPECTED;
        // Windows assigns the logon session's station name for a standard-account caller.
        _station.reset(CreateWindowStationW(nullptr, 0u, WINSTA_ALL_ACCESS, nullptr));
        if (! _station)
            return HRESULT_FROM_WIN32(GetLastError());
        if (! GetUserObjectInformationW(_station.get(), UOI_FLAGS, &flags, sizeof(flags), &required))
            return HRESULT_FROM_WIN32(GetLastError());
        if ((flags.dwFlags & WSF_VISIBLE) != 0u)
            return E_UNEXPECTED;
        const auto name = std::format(L"RedTilde.DiagramClipboard.{}.{}", GetCurrentProcessId(), GetTickCount64());
        if (! SetProcessWindowStation(_station.get()))
            return HRESULT_FROM_WIN32(GetLastError());
        _attachedProcess = true;
        _desktop.reset(CreateDesktopW(name.c_str(), nullptr, nullptr, 0u, GENERIC_ALL, nullptr));
        return _desktop ? S_OK : HRESULT_FROM_WIN32(GetLastError());
    }

    HRESULT AttachCurrentThread() noexcept
    {
        if (! _desktop || ! _attachedProcess)
            return E_UNEXPECTED;
        if (! SetThreadDesktop(_desktop.get()))
            return HRESULT_FROM_WIN32(GetLastError());
        _activeStation = _station.get();
        _activeThread  = GetCurrentThreadId();
        return S_OK;
    }

    static bool Active() noexcept
    {
        return _activeThread == GetCurrentThreadId() && _activeStation && GetProcessWindowStation() == _activeStation;
    }

private:
    inline static HWINSTA _activeStation{};
    inline static DWORD _activeThread{};
    HWINSTA _previousStation{};
    bool _attachedProcess{};
    wil::unique_any<HWINSTA, decltype(&CloseWindowStation), CloseWindowStation> _station;
    wil::unique_any<HDESK, decltype(&CloseDesktop), CloseDesktop> _desktop;
};

// Each writer shares the station, but owns its clipboard data only while its HWND lives.
class ScopedPrivateClipboard final
{
public:
    explicit ScopedPrivateClipboard(HWND window) noexcept : _window(window)
    {
    }
    ScopedPrivateClipboard(const ScopedPrivateClipboard&)            = delete;
    ScopedPrivateClipboard& operator=(const ScopedPrivateClipboard&) = delete;
    ~ScopedPrivateClipboard() noexcept
    {
        if (_window)
            (void)ClearOwned();
    }

    [[nodiscard]] static bool IsEmpty() noexcept
    {
        if (! DiagramClipboardStation::Active() || ! OpenClipboard(nullptr))
            return false;
        const auto close = wil::scope_exit([]() noexcept { (void)CloseClipboard(); });
        return GetClipboardOwner() == nullptr && CountClipboardFormats() == 0;
    }

    [[nodiscard]] bool ClearOwned() noexcept
    {
        // A null opener leaves no owner after EmptyClipboard. Check ownership under the same lock.
        if (! _window || ! DiagramClipboardStation::Active() || ! OpenClipboard(nullptr))
            return false;
        const auto close = wil::scope_exit([]() noexcept { (void)CloseClipboard(); });
        if (GetClipboardOwner() != _window || ! EmptyClipboard())
            return false;
        _window = nullptr;
        return GetClipboardOwner() == nullptr && CountClipboardFormats() == 0;
    }

private:
    HWND _window{};
};
} // namespace RedTilde::Tests

#pragma once

#include <windows.h>

#include <format>
#include <wil/resource.h>
#include <wil/result.h>

namespace RedTilde::Tests
{
// Test process only. Window stations own their clipboards. The separate station also
// keeps the operating system's clipboard listeners and the user's formats out of this run.
class DiagramClipboardStation final
{
public:
    DiagramClipboardStation()                                          = default;
    DiagramClipboardStation(const DiagramClipboardStation&)            = delete;
    DiagramClipboardStation& operator=(const DiagramClipboardStation&) = delete;
    ~DiagramClipboardStation() noexcept
    {
        if (_activeStation == _station.get() && _activeStation)
        {
            _activeStation = nullptr;
            (void)SetProcessWindowStation(_previousStation);
            (void)SetThreadDesktop(_previousDesktop);
        }
    }

    HRESULT Start()
    {
        const auto name  = std::format(L"RedTilde.DiagramClipboard.{}", GetCurrentProcessId());
        _previousStation = GetProcessWindowStation();
        _previousDesktop = GetThreadDesktop(GetCurrentThreadId());
        if (! _previousStation || ! _previousDesktop)
            return HRESULT_FROM_WIN32(ERROR_INVALID_STATE);
        _station.reset(CreateWindowStationW(name.c_str(), CWF_CREATE_ONLY, WINSTA_ALL_ACCESS, nullptr));
        if (! _station)
            return HRESULT_FROM_WIN32(GetLastError());
        USEROBJECTFLAGS flags{};
        DWORD required{};
        if (! GetUserObjectInformationW(_station.get(), UOI_FLAGS, &flags, sizeof(flags), &required))
            return HRESULT_FROM_WIN32(GetLastError());
        if ((flags.dwFlags & WSF_VISIBLE) != 0u)
            return E_UNEXPECTED;
        if (! SetProcessWindowStation(_station.get()))
            return HRESULT_FROM_WIN32(GetLastError());
        auto restore = wil::scope_exit([&]() noexcept { (void)SetProcessWindowStation(_previousStation); });
        _desktop.reset(CreateDesktopW(L"Default", nullptr, nullptr, 0u, GENERIC_ALL, nullptr));
        if (! _desktop || ! SetThreadDesktop(_desktop.get()))
            return HRESULT_FROM_WIN32(GetLastError());
        _activeStation = _station.get();
        restore.release();
        return S_OK;
    }

    static bool Active() noexcept
    {
        return _activeStation && GetProcessWindowStation() == _activeStation;
    }

private:
    inline static HWINSTA _activeStation{};
    HWINSTA _previousStation{};
    HDESK _previousDesktop{};
    wil::unique_any<HWINSTA, decltype(&CloseWindowStation), CloseWindowStation> _station;
    wil::unique_any<HDESK, decltype(&CloseDesktop), CloseDesktop> _desktop;
};
} // namespace RedTilde::Tests

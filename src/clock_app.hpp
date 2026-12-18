#pragma once
#include <windows.h>
#include <vector>
#include "about_window.hpp"
#include "calendar_service.hpp"
#include "graphics_device.hpp"
#include "native_calendar.hpp"
#include "taskbar_clock_locator.hpp"
#include "tooltip_window.hpp"
#include "tray_icon.hpp"
namespace hengam {
class ClockApp {
public:
    explicit ClockApp(HINSTANCE instance);
    ~ClockApp();
    ClockApp(const ClockApp&) = delete;
    ClockApp& operator=(const ClockApp&) = delete;
    bool Initialize();
    int Run();
    void SetRevealOnStart() { revealOnStart_ = true; }
private:
    static LRESULT CALLBACK WindowProc(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK MouseHookProc(int code, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(HWND, UINT, WPARAM, LPARAM);
    bool CreateMessageWindow();
    void Shutdown();
    void OnPoll();
    void OnTrayEvent(LPARAM lParam);
    void ShowTrayMenu();
    void ShowAbout();
    void AddTrayIcon();
    void ResetHover();
    void RecreateGraphics();
    void DismissForOutsideClick(POINT screenPoint);
    static void SuppressNativeClockTooltip(const ClockPlacement& placement);
    void RefreshPopoverContent(const CalendarSnapshot& snapshot);
    const ClockPlacement& PreferredPlacement() const;
    static bool CursorOverClock(const ClockPlacement& placement, POINT cursor);
    static bool TaskbarIsUnderClock(const ClockPlacement& placement);
    static ClockApp* mouseHookOwner_;
    HHOOK mouseHook_ = nullptr;
    HINSTANCE instance_ = nullptr;
    HWND window_ = nullptr;
    HICON icon_ = nullptr;
    UINT taskbarCreatedMessage_ = 0;
    UINT_PTR pollTimerId_ = 0;
    GraphicsDevice graphics_;
    TrayIcon tray_;
    TaskbarClockLocator locator_;
    CalendarService calendar_;
    TooltipWindow tooltip_;
    AboutWindow about_;
    std::vector<ClockPlacement> placements_;
    ClockPlacement placement_;
    PopoverContent popoverContent_;
    PopoverContent shownContent_;
    CalendarSnapshot contentSnapshot_{};
    Date contentDay_{};
    bool contentDayValid_ = false;
    bool shuttingDown_ = false;
    bool hovering_ = false;
    bool clickSuppressed_ = false;
    bool hasShownContent_ = false;
    bool menuOpen_ = false;
    bool revealOnStart_ = false;
    ULONGLONG lastTrayRetryTick_ = 0;
    ULONGLONG lastTopMostTick_ = 0;
    ULONGLONG hoverSinceTick_ = 0;
    ULONGLONG lastGraphicsRetryTick_ = 0;
};
}  // namespace hengam

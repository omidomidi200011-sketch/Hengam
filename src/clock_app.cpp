#include "clock_app.hpp"
#include "app_messages.hpp"
#include "resource_ids.hpp"
#include "window_proc.hpp"
#include <cstdlib>
#include <cwchar>
#include <string>
namespace hengam {
namespace {
constexpr wchar_t kMessageWindowClass[]=L"HengamMessageWindow";
constexpr wchar_t kRunKeyPath[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRunValueName[]=L"Hengam";
constexpr wchar_t kSettingsKeyPath[]=L"Software\\AyubSoftware\\Hengam";
constexpr wchar_t kStartAtLogonValue[]=L"StartAtLogon";
constexpr UINT outsideClick=WM_APP+2;
bool Startup(){
    return RegGetValueW(HKEY_CURRENT_USER,kRunKeyPath,kRunValueName,RRF_RT_REG_SZ,nullptr,nullptr,nullptr)==ERROR_SUCCESS;
}
bool ToggleStartup(){
    DWORD enable=!Startup();
    if(enable){
        wchar_t path[32768]{};
        if(!GetModuleFileNameW(nullptr,path,32768)) return false;
        std::wstring cmd=L"\""+std::wstring(path)+L"\"";
        if(RegSetKeyValueW(HKEY_CURRENT_USER,kRunKeyPath,kRunValueName,REG_SZ,cmd.c_str(),
            DWORD((cmd.size()+1)*sizeof(wchar_t)))!=ERROR_SUCCESS) return false;
    }else if(RegDeleteKeyValueW(HKEY_CURRENT_USER,kRunKeyPath,kRunValueName)!=ERROR_SUCCESS) return false;
    RegSetKeyValueW(HKEY_CURRENT_USER,kSettingsKeyPath,kStartAtLogonValue,REG_DWORD,&enable,sizeof(enable));
    return true;
}
bool SameDate(Date a,Date b){return a.year==b.year&&a.month==b.month&&a.day==b.day;}
template<class T> bool SameContent(const T& a,const T& b){
    if(!SameDate(a.gregorian,b.gregorian)||!SameDate(a.hijri,b.hijri)||!SameDate(a.jalali,b.jalali)||
       a.holiday!=b.holiday||a.jalaliMonthName!=b.jalaliMonthName||a.hijriMonthName!=b.hijriMonthName||
       a.occasions.size()!=b.occasions.size()) return false;
    for(size_t i=0;i<a.occasions.size();++i){
        auto& x=a.occasions[i];auto& y=b.occasions[i];
        if(x.text!=y.text||x.url!=y.url||x.holiday!=y.holiday) return false;
    }
    return true;
}
bool SameSnapshot(const CalendarSnapshot& a,const CalendarSnapshot& b){
    return a.valid==b.valid&&SameContent(a,b);
}
bool IsNativeTooltipClass(HWND w){
    wchar_t name[128]{};GetClassNameW(w,name,128);
    if(!wcscmp(name,L"HengamTooltipWindow")||!wcscmp(name,L"HengamAboutWindow")) return false;
    return !_wcsicmp(name,L"tooltips_class32");
}
}
ClockApp* ClockApp::mouseHookOwner_=nullptr;
ClockApp::ClockApp(HINSTANCE h):instance_(h){}
ClockApp::~ClockApp(){Shutdown();}
bool ClockApp::CreateMessageWindow(){
    WNDCLASSW c{};c.lpfnWndProc=WindowProc;c.hInstance=instance_;c.lpszClassName=kMessageWindowClass;
    if(!RegisterClassW(&c)) return false;
    taskbarCreatedMessage_=RegisterWindowMessageW(L"TaskbarCreated");
    window_=CreateWindowExW(WS_EX_TOOLWINDOW,kMessageWindowClass,L"هنگام",WS_POPUP,
        0,0,0,0,nullptr,nullptr,instance_,this);
    return window_!=nullptr;
}
bool ClockApp::Initialize(){
    if(!CreateMessageWindow()||!graphics_.Initialize(instance_)||!tooltip_.Create(graphics_,instance_)||
       !about_.Create(graphics_,instance_)) return false;
    tooltip_.SetAboutHandler([this]{ShowAbout();});
    icon_=LoadIconW(instance_,MAKEINTRESOURCEW(IDI_APP_ICON));
    if(!icon_) icon_=LoadIconW(nullptr,IDI_APPLICATION);
    AddTrayIcon();locator_.Start();calendar_.Start();
    mouseHookOwner_=this;
    mouseHook_=SetWindowsHookExW(WH_MOUSE_LL,MouseHookProc,instance_,0);
    pollTimerId_=SetTimer(window_,kPollTimerId,kPollIntervalMs,nullptr);
    return mouseHook_&&pollTimerId_;
}
int ClockApp::Run(){
    MSG message{};int status;
    while((status=GetMessageW(&message,nullptr,0,0))>0){TranslateMessage(&message);DispatchMessageW(&message);}
    return status<0?1:int(message.wParam);
}
void ClockApp::Shutdown(){
    if(shuttingDown_) return;
    shuttingDown_=true;
    if(mouseHook_) UnhookWindowsHookEx(mouseHook_);
    mouseHookOwner_=nullptr;
    if(pollTimerId_) KillTimer(window_,pollTimerId_);
    tray_.Remove();tooltip_.Destroy();about_.Destroy();locator_.Stop();graphics_.Shutdown();
    if(window_) DestroyWindow(window_);
    calendar_.Stop();
}
LRESULT CALLBACK ClockApp::WindowProc(HWND w,UINT m,WPARAM a,LPARAM b){
    return WindowProcDispatch(w,m,a,b,&ClockApp::HandleMessage);
}
LRESULT CALLBACK ClockApp::MouseHookProc(int code,WPARAM a,LPARAM b){
    if(code==HC_ACTION&&mouseHookOwner_&&(a==WM_LBUTTONDOWN||a==WM_RBUTTONDOWN||a==WM_MBUTTONDOWN||a==WM_XBUTTONDOWN)){
        auto p=reinterpret_cast<MSLLHOOKSTRUCT*>(b)->pt;
        PostMessageW(mouseHookOwner_->window_,outsideClick,WPARAM(p.x),LPARAM(p.y));
    }
    return CallNextHookEx(nullptr,code,a,b);
}
LRESULT ClockApp::HandleMessage(HWND w,UINT m,WPARAM a,LPARAM b){
    if(m&&m==taskbarCreatedMessage_){tray_.Remove();AddTrayIcon();return 0;}
    switch(m){
    case WM_TIMER:OnPoll();return 0;
    case kTrayCallbackMessage:OnTrayEvent(b);return 0;
    case outsideClick:DismissForOutsideClick({LONG(a),LONG(b)});return 0;
    case WM_CLOSE:PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,m,a,b);
}
void ClockApp::DismissForOutsideClick(POINT p){
    RECT r{};
    if(about_.ScreenRect(r)&&!PtInRect(&r,p)) about_.Hide();
    if(!tooltip_.ContainsPoint(p)){
        if(!hovering_&&!revealOnStart_&&!tooltip_.IsVisible()){
            for(auto& loc:placements_) if(PtInRect(&loc.clock,p)) clickSuppressed_=true;
            return;
        }
        tooltip_.HideNow();ResetHover();revealOnStart_=false;
        for(auto& loc:placements_) if(PtInRect(&loc.clock,p)) clickSuppressed_=true;
    }
}
void ClockApp::AddTrayIcon(){
    lastTrayRetryTick_=GetTickCount64();tray_.Add(window_,icon_,L"هنگام");
}
void ClockApp::OnTrayEvent(LPARAM msg){
    if(msg==WM_RBUTTONUP||msg==WM_CONTEXTMENU) ShowTrayMenu();
    if(msg==WM_LBUTTONUP){revealOnStart_=true;clickSuppressed_=false;hoverSinceTick_=0;hovering_=false;}
}
void ClockApp::ShowTrayMenu(){
    auto menu=CreatePopupMenu();
    if(!menu) return;
    menuOpen_=true;tooltip_.HideNow();about_.Hide();
    AppendMenuW(menu,MF_STRING|(Startup()?MF_CHECKED:0),kTrayStartupCommand,L"\u200EStart with Windows");
    AppendMenuW(menu,MF_STRING,kTrayAboutCommand,L"\u200EAbout");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,kTrayExitCommand,L"\u200EExit");
    POINT p{};GetCursorPos(&p);SetForegroundWindow(window_);
    const UINT cmd=static_cast<UINT>(TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,p.x,p.y,0,window_,nullptr));
    DestroyMenu(menu);PostMessageW(window_,WM_NULL,0,0);menuOpen_=false;
    if(cmd==kTrayExitCommand) PostQuitMessage(0);
    if(cmd==kTrayAboutCommand) ShowAbout();
    if(cmd==kTrayStartupCommand&&!ToggleStartup()) MessageBoxW(nullptr,L"تغییر تنظیمات ممکن نشد.",L"هنگام",MB_ICONERROR);
}
const ClockPlacement& ClockApp::PreferredPlacement() const{
    POINT p{};GetCursorPos(&p);
    for(auto& loc:placements_) if(PtInRect(&loc.monitor,p)) return loc;
    return placements_.empty()?placement_:placements_.front();
}
void ClockApp::RecreateGraphics(){
    tooltip_.Destroy();about_.Destroy();graphics_.Shutdown();ResetHover();
    if(!graphics_.Initialize(instance_)||!tooltip_.Create(graphics_,instance_)||!about_.Create(graphics_,instance_)){
        // Release the windows before the devices they use; OnPoll retries later.
        tooltip_.Destroy();about_.Destroy();graphics_.Shutdown();
    }
}
void ClockApp::ShowAbout(){
    if(graphics_.IsLost()) return;
    tooltip_.HideNow();ResetHover();revealOnStart_=false;
    placements_=locator_.Placements();
    auto& loc=PreferredPlacement();
    if(loc.valid) about_.Show(window_,loc.clock,loc.monitor,loc.dpi);
}
bool ClockApp::TaskbarIsUnderClock(const ClockPlacement& p){
    POINT center{(p.clock.left+p.clock.right)/2,(p.clock.top+p.clock.bottom)/2};
    return GetAncestor(WindowFromPoint(center),GA_ROOT)==p.taskbarWindow;
}
bool ClockApp::CursorOverClock(const ClockPlacement& p,POINT cursor){
    return p.valid&&p.taskbarVisible&&PtInRect(&p.clock,cursor)&&
        (GetAncestor(WindowFromPoint(cursor),GA_ROOT)==p.taskbarWindow||TaskbarIsUnderClock(p));
}
void ClockApp::SuppressNativeClockTooltip(const ClockPlacement& p){
    DWORD pid=0;GetWindowThreadProcessId(p.taskbarWindow,&pid);
    struct Query{DWORD pid;RECT clock;} query{pid,p.clock};
    EnumWindows([](HWND w,LPARAM param)->BOOL{
        auto& q=*reinterpret_cast<Query*>(param);
        DWORD owner=0;GetWindowThreadProcessId(w,&owner);
        RECT r{};
        if(owner==q.pid&&IsWindowVisible(w)&&IsNativeTooltipClass(w)&&GetWindowRect(w,&r)&&
           r.right>=q.clock.left&&r.left<=q.clock.right&&abs(r.bottom-q.clock.top)<48&&
           r.bottom-r.top<160&&r.right-r.left<650) ShowWindowAsync(w,SW_HIDE);
        return TRUE;
    },reinterpret_cast<LPARAM>(&query));
}
void ClockApp::ResetHover(){
    hovering_=false;hoverSinceTick_=0;hasShownContent_=false;
}
void ClockApp::RefreshPopoverContent(const CalendarSnapshot& s){
    SYSTEMTIME t{};GetLocalTime(&t);Date now{t.wYear,t.wMonth,t.wDay};
    if(!contentDayValid_||!SameDate(contentDay_,now)||!SameSnapshot(contentSnapshot_,s)){
        contentDayValid_=true;contentDay_=now;contentSnapshot_=s;
        popoverContent_=MakePopoverContent(s);
        if(!popoverContent_.fromApi) calendar_.RequestToday();
    }
}
void ClockApp::OnPoll(){
    auto now=GetTickCount64();
    if(!tray_.IsAdded()&&now-lastTrayRetryTick_>=kTrayRetryIntervalMs) AddTrayIcon();
    if(menuOpen_||shuttingDown_) return;
    if(graphics_.IsLost()){
        if(now-lastGraphicsRetryTick_>=kTrayRetryIntervalMs){lastGraphicsRetryTick_=now;RecreateGraphics();}
        return;
    }
    if(now-lastTopMostTick_>=kTopMostReassertIntervalMs){
        tooltip_.EnsureTopMost();about_.EnsureTopMost();lastTopMostTick_=now;
    }
    RECT aboutRect{};
    if(about_.ScreenRect(aboutRect)) return;
    placements_=locator_.Placements();
    POINT pt{};GetCursorPos(&pt);
    const ClockPlacement* hit=nullptr;
    for(auto& loc:placements_) if(CursorOverClock(loc,pt)){hit=&loc;break;}
    if(!hit) clickSuppressed_=false;
    if(clickSuppressed_) return;
    if(revealOnStart_&&hovering_&&now-hoverSinceTick_>4500) revealOnStart_=false;
    if(!hit&&revealOnStart_&&!placements_.empty()) hit=&PreferredPlacement();
    if(!hit&&!tooltip_.ContainsPoint(pt,MulDiv(11,placement_.dpi,96))){
        tooltip_.Hide();ResetHover();return;
    }
    if(hit){
        if(!hovering_||hit->taskbarWindow!=placement_.taskbarWindow){
            hoverSinceTick_=now;hovering_=true;tooltip_.HideNow();hasShownContent_=false;
        }
        if(!EqualRect(&hit->clock,&placement_.clock)||hit->dpi!=placement_.dpi) hasShownContent_=false;
        placement_=*hit;
    }
    auto elapsed=now-hoverSinceTick_;
    if(!revealOnStart_&&elapsed<kPopoverHoverDelayMs) return;
    if(hit&&!revealOnStart_) SuppressNativeClockTooltip(placement_);
    RefreshPopoverContent(calendar_.Snapshot());
    if(!popoverContent_.fromApi&&calendar_.IsPending()&&elapsed<kPopoverDataWaitMs&&!tooltip_.IsVisible()) return;
    if(!hasShownContent_||!SameContent(shownContent_,popoverContent_)||shownContent_.fromApi!=popoverContent_.fromApi){
        auto& p=placement_;
        hasShownContent_=tooltip_.IsVisible()?tooltip_.Update(popoverContent_,p.clock,p.monitor,p.dpi):
            tooltip_.Show(popoverContent_,p.clock,p.monitor,p.dpi);
        if(hasShownContent_) shownContent_=popoverContent_;
    }
}
}

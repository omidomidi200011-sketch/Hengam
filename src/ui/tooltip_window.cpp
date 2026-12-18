#include "tooltip_window.hpp"
#include "window_proc.hpp"
#include <windowsx.h>
#include <algorithm>
#include <cmath>
namespace hengam {
using Microsoft::WRL::ComPtr;
using D2D1::ColorF;
namespace {
// Logical pixels reserved on the left for the large Jalali day numeral.
constexpr float kNumeralColumn=80;
constexpr float kCardWidth=380+kNumeralColumn;
}
LRESULT CALLBACK TooltipWindow::WindowProc(HWND w,UINT m,WPARAM a,LPARAM b){
    return WindowProcDispatch(w,m,a,b,&TooltipWindow::HandleMessage);
}
bool TooltipWindow::Create(GraphicsDevice& d,HINSTANCE h){
    instance_=h;device_=&d;
    WNDCLASSW cls{};
    cls.hInstance=h;cls.lpszClassName=kClassName;cls.lpfnWndProc=WindowProc;
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) return false;
    window_=CreateWindowExW(WS_EX_LAYERED|WS_EX_NOREDIRECTIONBITMAP|WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,
        kClassName,L"هنگام",WS_POPUP,-32000,-32000,1,1,nullptr,nullptr,h,this);
    if(!window_||!SetLayeredWindowAttributes(window_,0,255,LWA_ALPHA)||!paint_.Initialize(d,h)||
       !surface_.Initialize(d)||!surface_.BindWindow(window_)) return false;
    motion_.Attach(d.CompositionDevice(),surface_.Visual(),surface_.EffectGroup());
    return true;
}
void TooltipWindow::Destroy(){
    motion_.Attach(nullptr,nullptr,nullptr);
    surface_.Shutdown();paint_.Shutdown();
    if(window_) DestroyWindow(window_);
    window_=nullptr;visible_=animatingOut_=false;
}
void TooltipWindow::EnsureTopMost(){
    if(visible_) SetWindowPos(window_,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
}
LRESULT TooltipWindow::HandleMessage(HWND w,UINT m,WPARAM a,LPARAM b){
    switch(m){
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_NCHITTEST:return HTCLIENT;
    case WM_ERASEBKGND:return 1;
    case WM_TIMER:
        if(motion_.Tick()){
            KillTimer(w,1);
            if(!motion_.IsVisible()){ShowWindow(w,SW_HIDE);visible_=false;}
        }
        return 0;
    case WM_LBUTTONUP:
        if(GET_X_LPARAM(b)>=surface_.Width()-Px(126)&&
           GET_Y_LPARAM(b)>=surface_.Height()-Px(44)&&aboutHandler_) aboutHandler_();
        return 0;
    case WM_RBUTTONUP:
        if(contextMenuHandler_) contextMenuHandler_();
        return 0;
    case WM_SETCURSOR:{
        POINT p{};GetCursorPos(&p);ScreenToClient(w,&p);
        if(p.x>=surface_.Width()-Px(126)&&p.y>=surface_.Height()-Px(44)){
            SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;
        }
        break;
    }
    }
    return DefWindowProcW(w,m,a,b);
}
namespace {
RECT Position(RECT anchor,RECT monitor,int width,int height,int gap){
    MONITORINFO info{sizeof(info)};
    if(GetMonitorInfoW(MonitorFromRect(&anchor,MONITOR_DEFAULTTONEAREST),&info)) monitor=info.rcWork;
    LONG x=std::max(monitor.left+gap,std::min(anchor.right,monitor.right-gap)-width);
    LONG y=anchor.top-height-gap;
    if(y<monitor.top) y=anchor.bottom+gap;
    y=std::max(monitor.top,std::min(y,monitor.bottom-height));
    return {x,y,x+width,y+height};
}
}

bool TooltipWindow::Show(const PopoverContent& c,RECT a,RECT m,UINT dpi){
    if(!Update(c,a,m,dpi)) return false;
    animatingOut_=false;visible_=true;
    RECT r{};GetWindowRect(window_,&r);
    motion_.BeginShow(6,r.top<a.top?1:-1,125);
    ShowWindow(window_,SW_SHOWNOACTIVATE);SetTimer(window_,1,16,nullptr);
    return true;
}
bool TooltipWindow::Update(const PopoverContent& c,RECT a,RECT m,UINT dpi){
    dpi_=dpi;anchor_=a;monitor_=m;content_=c;
    int w=Px(kCardWidth),h=MeasureHeight(c,w);
    RECT r=Position(a,m,w,h,MulDiv(8,dpi,96));
    if(!surface_.EnsureSurface(w,h)) return false;
    auto ctx=surface_.Context();
    ctx->BeginDraw();Render(c,w,h);
    if(FAILED(ctx->EndDraw())||!surface_.Present()) return false;
    int arc=Px(24);
    HRGN bounds=CreateRoundRectRgn(0,0,w+1,h+1,arc,arc);
    if(bounds&&!SetWindowRgn(window_,bounds,FALSE)) DeleteObject(bounds);
    return SetWindowPos(window_,HWND_TOPMOST,r.left,r.top,w,h,SWP_NOACTIVATE)!=FALSE;
}
void TooltipWindow::Hide(){
    if(!visible_||animatingOut_) return;
    animatingOut_=true;
    RECT r{};GetWindowRect(window_,&r);
    motion_.BeginHide(motion_.alpha(),6,r.top<anchor_.top?1:-1,85);
    SetTimer(window_,1,16,nullptr);
}
void TooltipWindow::HideNow(){
    if(!window_) return;
    KillTimer(window_,1);motion_.HideNow();ShowWindow(window_,SW_HIDE);visible_=animatingOut_=false;
}
bool TooltipWindow::IsVisible() const{return visible_&&!animatingOut_;}
bool TooltipWindow::ContainsPoint(POINT p,int margin) const{
    RECT r{};
    if(!IsVisible()||!GetWindowRect(window_,&r)) return false;
    InflateRect(&r,margin,margin);return PtInRect(&r,p)!=FALSE;
}
float TooltipWindow::LayoutScale() const{return dpi_/96.f*paint_.TextScale();}
int TooltipWindow::Px(float logical) const{return int(std::lround(logical*LayoutScale()));}
int TooltipWindow::MeasureHeight(const PopoverContent& c,int width){
    const float s=LayoutScale();
    if(!showOccasions_) return int(std::ceil(200*s));
    ComPtr<IDWriteTextFormat> f;
    f.Attach(paint_.CreateFormat(13*s,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_TEXT_ALIGNMENT_LEADING,DWRITE_PARAGRAPH_ALIGNMENT_CENTER));
    if(f) f->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
    float h=214*s;
    if(c.occasions.empty()) h+=26*s;
    for(auto& o:c.occasions)
        h+=std::max(26*s,paint_.MeasureText(surface_.Context(),o.text,f.Get(),width-58*s).height+6*s);
    return int(std::ceil(h));
}
void TooltipWindow::Render(const PopoverContent& c,int width,int height){
    auto ctx=surface_.Context();
    const float pixelWidth=static_cast<float>(width),pixelHeight=static_cast<float>(height);
    const float s=LayoutScale(),w=pixelWidth/s,h=pixelHeight/s;
    const Palette& pal=paint_.Colors();
    ctx->Clear(ColorF(0u,0.f));
    auto rect=D2D1::RectF(s,s,pixelWidth-s,pixelHeight-s);
    paint_.FillRoundedRect(ctx,rect,12*s,ColorF(pal.background));
    paint_.DrawRoundedRect(ctx,rect,12*s,ColorF(pal.border),s);
    const UINT ink=pal.ink,gray=pal.label,red=pal.holiday,gold=pal.link;
    auto text=[&](const std::wstring& str,float size,UINT color,float left,float right,float y,float line,bool wrap=false){
        ComPtr<IDWriteTextFormat> f;
        // DirectWrite leading is the physical right edge for RTL.
        f.Attach(paint_.CreateFormat(size*s,size>20?DWRITE_FONT_WEIGHT_SEMI_BOLD:DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_TEXT_ALIGNMENT_LEADING,DWRITE_PARAGRAPH_ALIGNMENT_CENTER));
        if(f&&wrap) f->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
        if(wrap) line=std::max(line,paint_.MeasureText(ctx,str,f.Get(),(right-left)*s).height/s+6);
        paint_.DrawText(ctx,str,f.Get(),{left*s,y*s,right*s,(y+line)*s},ColorF(color));
        return line;
    };
    text(c.weekday,22,c.holiday?red:ink,120+kNumeralColumn,w-22,10,40);
    if(c.holiday) text(L"تعطیل",13,red,20+kNumeralColumn,78+kNumeralColumn,10,40);
    auto row=[&](float y,const wchar_t* label,Date d,const std::wstring& month){
        text(label,12,gray,282+kNumeralColumn,w-22,y,31);
        const std::wstring value=d.year>0?L"\u2066"+ToPersianDigits(FormatDate(d))+L"\u2069":std::wstring(L"—");
        text(value,15,ink,146+kNumeralColumn,265+kNumeralColumn,y,31);
        text(month,15,ink,14+kNumeralColumn,132+kNumeralColumn,y,31);
    };
    row(53,L"خورشیدی",c.jalali,c.jalaliMonthName);
    row(84,L"میلادی",c.gregorian,c.gregorianMonthName);
    row(115,L"قمری",c.hijri,c.hijriMonthName);
    // Large Jalali day numeral in its own column on the left, centred on the date block
    // (y 10..146). It is 2.4x the date value size (15) and uses the accent colour.
    if(c.jalali.year>0&&c.jalali.day>0){
        ComPtr<IDWriteTextFormat> f;
        f.Attach(paint_.CreateFormat(36*s,DWRITE_FONT_WEIGHT_SEMI_BOLD,DWRITE_TEXT_ALIGNMENT_CENTER,DWRITE_PARAGRAPH_ALIGNMENT_CENTER));
        paint_.DrawText(ctx,ToPersianDigits(std::to_wstring(c.jalali.day)),f.Get(),
            {8*s,43*s,(kNumeralColumn+4)*s,113*s},ColorF(gold));
    }
    if(showOccasions_){
        paint_.DrawLine(ctx,{22*s,155*s},{(w-22)*s,155*s},ColorF(pal.separator),s);
        float y=165;
        if(c.occasions.empty()) text(c.fromApi?L"مناسبت خاصی نیست":L"مناسبت‌ها در دسترس نیست",13,gray,22,w-22,y,26);
        for(auto& o:c.occasions){
            text(L"•",16,o.holiday?red:gold,w-34,w-22,y,26);
            y+=text(o.text,13,o.holiday?red:ink,20,w-38,y,26,true);
        }
    }
    text(L"درباره هنگام",13,gold,w-126,w-22,h-44,40);
}
}

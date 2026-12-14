#define UNICODE
#define _UNICODE
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <string>
#include <vector>
#include <algorithm>
using Microsoft::WRL::ComPtr;
#pragma comment(lib,"user32")
#pragma comment(lib,"gdi32")
#pragma comment(lib,"advapi32")
#pragma comment(lib,"dwmapi")
#pragma comment(lib,"d2d1")
#pragma comment(lib,"dwrite")

extern "C" {
void resize(int,int,int);
void render();
void select_row(int);
void navigate(int,int);
void scroll_to(int);
void change_theme(int,int);
void refresh_theme();
}

struct Face {
    std::wstring family, label;
    DWRITE_FONT_WEIGHT weight;
    DWRITE_FONT_STYLE style;
    DWRITE_FONT_STRETCH stretch;
};
static std::vector<Face> faces;
static ComPtr<IDWriteFactory> writer;
static ComPtr<IDWriteFontCollection> collection;
static ComPtr<ID2D1Factory> drawing;
static ComPtr<ID2D1HwndRenderTarget> target;
static ComPtr<ID2D1SolidColorBrush> brush;
static ComPtr<IDWriteTextFormat> labelStyle;
static HWND window;
static HMENU themes;
static bool dark;
static int dpi = 96, width, wheelRemainder;
static int px(int value) { return MulDiv(value,dpi,96); }
static const wchar_t sentence[] = L"The quick brown fox jumps over the lazy dog.";
static const wchar_t prefKey[] = L"Software\\FontShelf";

static std::wstring localized(IDWriteLocalizedStrings* names) {
    wchar_t locale[LOCALE_NAME_MAX_LENGTH] = {};
    GetUserDefaultLocaleName(locale, LOCALE_NAME_MAX_LENGTH);
    UINT32 index=0, length=0;
    BOOL found=FALSE;
    names->FindLocaleName(locale,&index,&found);
    if (!found) names->FindLocaleName(L"en-us",&index,&found);
    if (!found) index=0;
    if (FAILED(names->GetStringLength(index,&length))) return {};
    std::wstring value(length+1,L'\0');
    if (FAILED(names->GetString(index,&value[0],length+1))) return {};
    value.resize(length);
    return value;
}

static bool loadFonts() {
    if (FAILED(writer->GetSystemFontCollection(&collection,TRUE))) return false;
    for (UINT32 i=0;i<collection->GetFontFamilyCount();++i) {
        ComPtr<IDWriteFontFamily> family;
        ComPtr<IDWriteLocalizedStrings> names;
        if (FAILED(collection->GetFontFamily(i,&family)) || FAILED(family->GetFamilyNames(&names))) continue;
        auto familyName=localized(names.Get());
        for (UINT32 j=0;j<family->GetFontCount();++j) {
            ComPtr<IDWriteFont> font;
            ComPtr<IDWriteLocalizedStrings> styles;
            if (FAILED(family->GetFont(j,&font)) || font->GetSimulations()!=DWRITE_FONT_SIMULATIONS_NONE) continue;
            auto label=familyName;
            if (SUCCEEDED(font->GetFaceNames(&styles))) {
                auto style=localized(styles.Get());
                if (!style.empty() && style!=L"Regular") label+=L" "+style;
            }
            faces.push_back({familyName,label,font->GetWeight(),font->GetStyle(),font->GetStretch()});
        }
    }
    std::stable_sort(faces.begin(),faces.end(),[](const Face& a,const Face& b){
        return CompareStringOrdinal(a.label.c_str(),-1,b.label.c_str(),-1,TRUE)==CSTR_LESS_THAN;
    });
    return !faces.empty();
}

extern "C" void redraw() { if (window) InvalidateRect(window,nullptr,FALSE); }
extern "C" void set_scroll(int position,int total,int page) {
    SCROLLINFO info={sizeof(info),SIF_RANGE|SIF_PAGE|SIF_POS};
    info.nMax=std::max(0,total-1); info.nPage=page; info.nPos=position;
    SetScrollInfo(window,SB_VERT,&info,TRUE);
}
extern "C" int system_dark() {
    DWORD light=1, size=sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&size);
    return light==0;
}
extern "C" void save_theme(int mode) {
    DWORD value=mode;
    RegSetKeyValueW(HKEY_CURRENT_USER,prefKey,L"Theme",REG_DWORD,&value,sizeof(value));
}
extern "C" void apply_theme(int value,int mode) {
    dark=value!=0;
    BOOL enabled=dark;
    DwmSetWindowAttribute(window,20,&enabled,sizeof(enabled));
    CheckMenuRadioItem(themes,101,103,101+mode,MF_BYCOMMAND);
}

static void ink(UINT32 color) { brush->SetColor(D2D1::ColorF(color)); }
extern "C" void paint_row(int index,int top,int height,int selected) {
    auto& face=faces[index];
    float w=width*96.f/dpi, y=top*96.f/dpi, h=height*96.f/dpi;
    auto rect=D2D1::RectF(0,y,w,y+h);
    ink(selected?(dark?0x203530:0xE1F3ED):(dark?0x191B1D:0xFCFBF9));
    target->FillRectangle(rect,brush.Get());
    ink(dark?0x35383A:0xDEDFD9);
    target->FillRectangle(D2D1::RectF(18,y+h-1,w-18,y+h),brush.Get());
    ink(dark?0xB2C0B9:0x506258);
    target->DrawText(face.label.c_str(),(UINT32)face.label.size(),labelStyle.Get(),
        D2D1::RectF(20,y+8,w-16,y+26),brush.Get(),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    ComPtr<IDWriteTextFormat> format;
    if (FAILED(writer->CreateTextFormat(face.family.c_str(),collection.Get(),face.weight,face.style,
        face.stretch,24,L"",&format))) return;
    format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    ComPtr<IDWriteTextLayout> layout;
    if (FAILED(writer->CreateTextLayout(sentence,ARRAYSIZE(sentence)-1,format.Get(),8192,128,&layout))) return;
    DWRITE_TEXT_METRICS metrics={};
    layout->GetMetrics(&metrics);
    float scale=std::min(1.f,std::min(std::max(1.f,w-40)/std::max(1.f,metrics.width),
        (h-32)/std::max(1.f,metrics.height)));
    target->PushAxisAlignedClip(rect,D2D1_ANTIALIAS_MODE_ALIASED);
    target->SetTransform(D2D1::Matrix3x2F::Scale(scale,scale)*D2D1::Matrix3x2F::Translation(20,y+27));
    ink(dark?0xF0F0EA:0x202521);
    target->DrawTextLayout(D2D1::Point2F(0,0),layout.Get(),brush.Get(),
        static_cast<D2D1_DRAW_TEXT_OPTIONS>(4)); // color glyphs on Windows 8.1+
    target->SetTransform(D2D1::Matrix3x2F::Identity());
    target->PopAxisAlignedClip();
}

static void paint(HWND hwnd) {
    PAINTSTRUCT ps;
    BeginPaint(hwnd,&ps);
    RECT rc; GetClientRect(hwnd,&rc);
    if (!target && rc.right>0 && rc.bottom>0) {
        auto props=D2D1::RenderTargetProperties(); props.dpiX=props.dpiY=(float)dpi;
        drawing->CreateHwndRenderTarget(props,D2D1::HwndRenderTargetProperties(hwnd,
            D2D1::SizeU(rc.right,rc.bottom)),&target);
        if (target && FAILED(target->CreateSolidColorBrush(D2D1::ColorF(0u),&brush))) target.Reset();
    }
    if (target) {
        target->BeginDraw();
        target->Clear(D2D1::ColorF(dark?0x191B1D:0xFCFBF9));
        render();
        if (target->EndDraw()==D2DERR_RECREATE_TARGET) {
            brush.Reset(); target.Reset(); redraw();
        }
    }
    EndPaint(hwnd,&ps);
}

static LRESULT CALLBACK procedure(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg) {
    case WM_CREATE: window=hwnd; dpi=GetDpiForWindow(hwnd); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: paint(hwnd); return 0;
    case WM_SIZE:
        width=LOWORD(lp);
        if (target) target->Resize(D2D1::SizeU(width,HIWORD(lp)));
        resize((int)faces.size(),std::max(1,(int)HIWORD(lp)),px(77)); return 0;
    case WM_GETMINMAXINFO: {
        auto limits=(MINMAXINFO*)lp;
        limits->ptMinTrackSize={px(350),px(220)}; return 0;
    }
    case WM_DPICHANGED: {
        dpi=HIWORD(wp); if (target) target->SetDpi((float)dpi,(float)dpi);
        auto r=(RECT*)lp;
        SetWindowPos(hwnd,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
        return 0;
    }
    case WM_MOUSEWHEEL: {
        wheelRemainder+=GET_WHEEL_DELTA_WPARAM(wp);
        int steps=wheelRemainder/WHEEL_DELTA; wheelRemainder%=WHEEL_DELTA;
        UINT lines=3; SystemParametersInfoW(SPI_GETWHEELSCROLLLINES,0,&lines,0);
        if (steps) navigate(lines==WHEEL_PAGESCROLL?1:0,-steps*(lines==WHEEL_PAGESCROLL?1:(int)std::min(100u,lines)));
        return 0;
    }
    case WM_VSCROLL:
        switch(LOWORD(wp)) {
        case SB_LINEUP: navigate(0,-1); break;
        case SB_LINEDOWN: navigate(0,1); break;
        case SB_PAGEUP: navigate(1,-1); break;
        case SB_PAGEDOWN: navigate(1,1); break;
        case SB_TOP: navigate(2,-1); break;
        case SB_BOTTOM: navigate(2,1); break;
        case SB_THUMBTRACK: case SB_THUMBPOSITION: {
            SCROLLINFO info={sizeof(info),SIF_TRACKPOS}; GetScrollInfo(hwnd,SB_VERT,&info);
            scroll_to(info.nTrackPos); break;
        }}
        return 0;
    case WM_KEYDOWN:
        switch(wp) {
        case VK_UP: navigate(0,-1); return 0;
        case VK_DOWN: navigate(0,1); return 0;
        case VK_PRIOR: navigate(1,-1); return 0;
        case VK_NEXT: navigate(1,1); return 0;
        case VK_HOME: navigate(2,-1); return 0;
        case VK_END: navigate(2,1); return 0;
        } break;
    case WM_LBUTTONDOWN: select_row(GET_Y_LPARAM(lp)); return 0;
    case WM_COMMAND:
        if (LOWORD(wp)>=101 && LOWORD(wp)<=103) { change_theme(LOWORD(wp)-101,1); return 0; }
        break;
    case WM_SETTINGCHANGE: case WM_THEMECHANGED: refresh_theme(); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}

extern "C" int run() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    dpi=GetDpiForSystem();
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown**>(writer.GetAddressOf()))) || FAILED(D2D1CreateFactory(
        D2D1_FACTORY_TYPE_SINGLE_THREADED,drawing.GetAddressOf())) || !loadFonts() ||
        FAILED(writer->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,
        DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,13,L"",&labelStyle))) {
        MessageBoxW(nullptr,L"Windows could not open its font collection or drawing service.",L"Font Shelf",MB_ICONERROR);
        return 1;
    }
    labelStyle->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    WNDCLASSW wc={}; wc.hInstance=GetModuleHandleW(nullptr); wc.lpfnWndProc=procedure;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW); wc.lpszClassName=L"FontShelfWindow";
    if (!RegisterClassW(&wc)) return 1;
    HMENU menu=CreateMenu(); themes=CreatePopupMenu();
    AppendMenuW(themes,MF_STRING,101,L"Follow &system");
    AppendMenuW(themes,MF_STRING,102,L"&Light");
    AppendMenuW(themes,MF_STRING,103,L"&Dark");
    AppendMenuW(menu,MF_POPUP,(UINT_PTR)themes,L"&Theme");
    auto title=L"Font Shelf  \u2014  "+std::to_wstring(faces.size())+L" font faces";
    window=CreateWindowW(wc.lpszClassName,title.c_str(),WS_OVERLAPPEDWINDOW|WS_VSCROLL,
        CW_USEDEFAULT,CW_USEDEFAULT,px(660),px(510),nullptr,menu,wc.hInstance,nullptr);
    if (!window) return 1;
    DWORD mode=0,bytes=sizeof(mode);
    RegGetValueW(HKEY_CURRENT_USER,prefKey,L"Theme",RRF_RT_REG_DWORD,nullptr,&mode,&bytes);
    change_theme(mode<=2?(int)mode:0,0);
    ShowWindow(window,SW_SHOWNORMAL); UpdateWindow(window);
    MSG msg; int result;
    while ((result=GetMessageW(&msg,nullptr,0,0))>0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return result<0?1:(int)msg.wParam;
}

#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <functional>
#include "preference.h"
#include "gallery.h"
#include "gallery_controls.h"
#include "update.h"

// Use the system button theme in both the app and the screen saver dialog.
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace sf::settings {
inline std::wstring duration(UINT seconds) {
    if(!seconds) return L"Never";
    auto part=[](UINT n,const wchar_t *unit) {return std::to_wstring(n)+L" "+unit+(n==1?L"":L"s");};
    std::wstring result;
    if(seconds>=60) result=part(seconds/60,L"minute");
    if(seconds%60) result+=(result.empty()?L"":L" ")+part(seconds%60,L"second");
    return result;
}
inline std::wstring name(const std::wstring &path,bool enabled) {
    if(!enabled || path.empty()) return L"Off";
    auto title=path.substr(path.find_last_of(L"\\/")+1);
    if(auto ext=title.find_last_of(L'.');ext!=std::wstring::npos) title.resize(ext);
    return _wcsicmp(title.c_str(),L"ScreenFractal")==0 ? L"Glimlow" : title;
}

struct Playback {
    Art playing;
    std::function<void(Preferences,Setting)> apply;
    std::function<void(HWND,Preferences)> preview;
};

inline std::wstring wide(std::string_view text) {
    return {text.begin(),text.end()};
}

constexpr int pageSize=6, pages=(count+pageSize-1)/pageSize;
inline void poster(HWND dlg,const DRAWITEMSTRUCT &item,int page) {
    using namespace gallery;
    int slot=int(item.CtlID)-161;
    int i=page*pageSize+slot;
    if(i>=count) return;
    const int w=item.rcItem.right,h=item.rcItem.bottom;
    auto dc=item.hDC;
    bool selected=IsDlgButtonChecked(dlg,151+slot)==BST_CHECKED;
    FillRect(dc,&item.rcItem,GetSysColorBrush(selected?COLOR_HIGHLIGHT:COLOR_WINDOW));
    std::vector<unsigned char> bgr(rgb[i],rgb[i]+sizeof rgb[i]);
    for(size_t j=0;j<bgr.size();j+=3) std::swap(bgr[j],bgr[j+2]);
    BITMAPINFO info{};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=24;
    info.bmiHeader.biWidth=width;info.bmiHeader.biHeight=-height;
    int inset=selected?3:1;
    SetStretchBltMode(dc,HALFTONE);
    SetBrushOrgEx(dc,0,0,nullptr);
    StretchDIBits(dc,inset,inset,w-2*inset,h-2*inset,0,0,width,height,bgr.data(),&info,DIB_RGB_COLORS,SRCCOPY);
}

struct View {
    Playback *playback=nullptr;
    GalleryScroll swipe;
    winupdate::Job updateJob;
    HFONT title=nullptr,heading=nullptr;
    bool restore=false,editing=false;
    int page=0;
    ~View(){DeleteObject(title);DeleteObject(heading);}
    void fonts(HWND dlg) {
        LOGFONTW base{};
        GetObjectW(reinterpret_cast<HFONT>(SendMessageW(dlg,WM_GETFONT,0,0)),sizeof(base),&base);
        base.lfWeight=FW_SEMIBOLD;
        auto old=heading;
        heading=CreateFontIndirectW(&base);
        for(int id:{113,114,117,118,121,124,131,141,180}) SendDlgItemMessageW(dlg,id,WM_SETFONT,(WPARAM)heading,TRUE);
        DeleteObject(old);
        old=title;
        base.lfHeight=MulDiv(base.lfHeight,5,3);
        title=CreateFontIndirectW(&base);
        SendDlgItemMessageW(dlg,111,WM_SETFONT,(WPARAM)title,TRUE);
        DeleteObject(old);
    }
    void display(HWND dlg,const std::wstring &current,bool selected,const std::wstring &delay,
                 const std::wstring &previous,bool canRestore) {
        restore=canRestore;
        SetDlgItemTextW(dlg,122,current.c_str());
        SetDlgItemTextW(dlg,132,delay.c_str());
        SetDlgItemTextW(dlg,142,previous.c_str());
        SetDlgItemTextW(dlg,103,restore?L"Restore Previous Saver":L"Choose Saver...");
        ShowWindow(GetDlgItem(dlg,101),selected?SW_HIDE:SW_SHOWNA);
        for(int id:{123,124}) ShowWindow(GetDlgItem(dlg,id),selected?SW_SHOWNA:SW_HIDE);
        if(selected && GetFocus()==GetDlgItem(dlg,101)) SetFocus(GetDlgItem(dlg,102));
    }
};

inline bool highContrast() {
    HIGHCONTRASTW state{sizeof(state)};
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(state),&state,0) && (state.dwFlags&HCF_HIGHCONTRASTON);
}
inline RECT galleryBounds(HWND dlg) {
    RECT box{13,59,263,176};
    MapDialogRect(dlg,&box);
    return box;
}
inline void panel(HWND dlg) {
    PAINTSTRUCT ps{};
    HDC dc=BeginPaint(dlg,&ps);
    RECT box{13,264,263,372};
    MapDialogRect(dlg,&box);
    int radius=(box.bottom-box.top)/8;
    auto edge=CreatePen(PS_SOLID,1,highContrast()?GetSysColor(COLOR_WINDOWTEXT):RGB(220,220,224));
    auto pen=SelectObject(dc,edge);
    auto fill=SelectObject(dc,GetSysColorBrush(COLOR_WINDOW));
    RoundRect(dc,box.left,box.top,box.right,box.bottom,radius,radius);
    RECT galleryBox=galleryBounds(dlg);
    RoundRect(dc,galleryBox.left,galleryBox.top,galleryBox.right,galleryBox.bottom,radius,radius);
    for(int y:{300,336}){
        RECT line{48,y,254,y};
        MapDialogRect(dlg,&line);
        MoveToEx(dc,line.left,line.top,nullptr);LineTo(dc,line.right,line.top);
    }
    SelectObject(dc,fill);SelectObject(dc,pen);DeleteObject(edge);
    EndPaint(dlg,&ps);
}
inline void icon(const DRAWITEMSTRUCT &item) {
    RECT r=item.rcItem;
    HDC dc=item.hDC;
    const int w=r.right-r.left,h=r.bottom-r.top,size=w<h?w:h;
    const int x=(w-size)/2,y=(h-size)/2;
    if(item.CtlID==110) {
        auto app=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(100),IMAGE_ICON,size,size,LR_SHARED);
        DrawIconEx(dc,x,y,app,size,size,0,nullptr,DI_NORMAL);
        return;
    }
    const bool check=item.CtlID==123;
    const auto color=item.CtlID==120?RGB(58,132,247):item.CtlID==130?RGB(91,80,233):
                     check?RGB(44,159,78):RGB(238,132,47);
    const int saved=SaveDC(dc);
    auto tile=CreateSolidBrush(highContrast()?GetSysColor(COLOR_HIGHLIGHT):color);
    SelectObject(dc,GetStockObject(NULL_PEN));SelectObject(dc,tile);
    int corner=check?size:size/2;
    RoundRect(dc,x,y,x+size+1,y+size+1,corner,corner);
    auto symbols=CreateFontW(-(check?size*2/3:size*3/5),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,
        DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Segoe MDL2 Assets");
    SelectObject(dc,symbols);
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,highContrast()?GetSysColor(COLOR_HIGHLIGHTTEXT):RGB(255,255,255));
    auto glyph=item.CtlID==120?L"\uE7F4":item.CtlID==130?L"\uE916":check?L"\uE73E":L"\uE7A7";
    DrawTextW(dc,glyph,1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
    RestoreDC(dc,saved);DeleteObject(tile);DeleteObject(symbols);
}
inline INT_PTR label(HDC dc,HWND control) {
    const int id=GetDlgCtrlID(control);
    bool row=(id>=120 && id<=166) || id==184 || id==185;
    SetBkMode(dc,TRANSPARENT);
    bool detail=id==115 || id==116 || id==182 || id==183 || id==185 || id==112 || id==122 || id==132 || id==142;
    SetTextColor(dc,detail && !highContrast()?RGB(95,95,99):GetSysColor(row?COLOR_WINDOWTEXT:COLOR_BTNTEXT));
    return (INT_PTR)GetSysColorBrush(row?COLOR_WINDOW:COLOR_BTNFACE);
}
}

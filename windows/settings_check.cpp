#include <windows.h>
#include <shellapi.h>
#include "settings.h"
#include <cassert>

static RECT bounds(HWND window,int id) {
    HWND child=GetDlgItem(window,id);
    RECT r{},area{};
    assert(child && IsWindowVisible(child));
    GetWindowRect(child,&r);
    GetClientRect(window,&area);
    MapWindowPoints(nullptr,window,reinterpret_cast<POINT*>(&r),2);
    assert(r.left>=0 && r.top>=0 && r.right<=area.right && r.bottom<=area.bottom);
    wchar_t text[256]{};
    int length=GetWindowTextW(child,text,256);
    HDC dc=GetDC(child);
    auto font=SelectObject(dc,(HFONT)SendMessageW(child,WM_GETFONT,0,0));
    SIZE size{};
    assert(length && GetTextExtentPoint32W(dc,text,length,&size));
    assert(size.cx<=r.right-r.left && size.cy<=r.bottom-r.top);
    SelectObject(dc,font);ReleaseDC(child,dc);
    return r;
}

// Capture just the dialog client area, populated with fixture values.
static void capture(HWND window,const char *file) {
    RECT r{};
    GetClientRect(window,&r);
    BITMAPINFO bmi{};
    auto &info=bmi.bmiHeader;
    info.biSize=sizeof(info);
    info.biWidth=r.right;info.biHeight=r.bottom;
    info.biPlanes=1;info.biBitCount=32;
    info.biSizeImage=r.right*r.bottom*4;
    HDC dc=CreateCompatibleDC(nullptr);
    void *pixels=nullptr;
    auto bitmap=CreateDIBSection(dc,&bmi,DIB_RGB_COLORS,&pixels,nullptr,0);
    assert(bitmap && pixels);
    auto old=SelectObject(dc,bitmap);
    assert(PrintWindow(window,dc,PW_CLIENTONLY));
    GdiFlush();
    BITMAPFILEHEADER header{};
    header.bfType=0x4d42;header.bfOffBits=sizeof(header)+sizeof(info);
    header.bfSize=header.bfOffBits+info.biSizeImage;
    std::ofstream out(file,std::ios::binary);
    out.write((char*)&header,sizeof(header)).write((char*)&info,sizeof(info)).write((char*)pixels,info.biSizeImage);
    assert(out.good());
    SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
}

int main() {
    using namespace sf::settings;
    assert(duration(0)==L"Never" && duration(61)==L"1 minute 1 second" && duration(300)==L"5 minutes");
    assert(name(L"C:\\Windows\\System32\\ScreenFractal.scr",true)==L"Glimlow");
    assert(name(L"Other.scr",false)==L"Off");
    HWND dlg=CreateDialogW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(201),nullptr,sf::configure);
    assert(dlg);
    ShowWindow(dlg,SW_SHOW);
    auto view=reinterpret_cast<View*>(GetWindowLongPtrW(dlg,DWLP_USER));
    assert(view);
    view->display(dlg,L"Ribbons",false,L"5 minutes",L"No saved selection",false);
    for(int id:{111,112,113,121,122,131,132,141,142}) bounds(dlg,id);
    RECT update=bounds(dlg,104),activate=bounds(dlg,101),timer=bounds(dlg,102),choose=bounds(dlg,103);
    assert(update.bottom<activate.top && activate.bottom<timer.top && timer.bottom<choose.top);
    assert(activate.left==timer.left && timer.left==choose.left && !view->restore);
    assert(!IsWindowVisible(GetDlgItem(dlg,124)));
    capture(dlg,"windows-activate.bmp");
    view->display(dlg,L"Glimlow",true,L"5 minutes",L"Ribbons",true);
    RECT restore=bounds(dlg,103);
    assert(view->restore && EqualRect(&restore,&choose) && !IsWindowVisible(GetDlgItem(dlg,101)));
    bounds(dlg,124);
    capture(dlg,"windows-selected.bmp");
    view->display(dlg,std::wstring(180,L'X'),false,L"1 minute",L"Off",true);
    assert(bounds(dlg,101).left==activate.left);
    DestroyWindow(dlg);
}

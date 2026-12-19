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
    // Redirect HKCU for this process only. A local test must never replace a user's choice.
    auto test=L"Software\\GlimlowSettingsTest-"+std::to_wstring(GetCurrentProcessId());
    HKEY root=nullptr;
    DWORD disposition=0;
    assert(RegCreateKeyExW(HKEY_CURRENT_USER,test.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&root,&disposition)==ERROR_SUCCESS);
    assert(disposition==REG_CREATED_NEW_KEY);
    assert(RegOverridePredefKey(HKEY_CURRENT_USER,root)==ERROR_SUCCESS);
    sf::initSettings();
    int applied=0;
    Playback playback{sf::Art::Evolve,[&](sf::Preferences,sf::Setting){++applied;}};
    HWND dlg=CreateDialogParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(201),nullptr,sf::configure,(LPARAM)&playback);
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
    assert(IsDlgButtonChecked(dlg,150)==BST_CHECKED && applied==0);
    for(int i=1;i<=sf::count;i++) {
        bounds(dlg,150+i);
        SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(160+i,STN_CLICKED),0);
        assert(IsDlgButtonChecked(dlg,150+i)==BST_CHECKED && sf::favorite().style==sf::styleAt(i));
    }
    SendDlgItemMessageW(dlg,150,BM_CLICK,0,0);
    assert(sf::favorite().style==sf::Art::Evolve);
    SendDlgItemMessageW(dlg,152,BM_CLICK,0,0);
    SendDlgItemMessageW(dlg,170,CB_SETCURSEL,5,0);
    SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(170,CBN_SELCHANGE),0);
    assert(SendDlgItemMessageW(dlg,171,TBM_GETLINESIZE,0,0)==5);
    SendDlgItemMessageW(dlg,171,TBM_SETPOS,TRUE,72);
    SendMessageW(dlg,WM_HSCROLL,0,(LPARAM)GetDlgItem(dlg,171));
    assert(SendDlgItemMessageW(dlg,171,TBM_GETPOS,0,0)==70);
    SendDlgItemMessageW(dlg,171,TBM_SETPOS,TRUE,73);
    SendMessageW(dlg,WM_HSCROLL,0,(LPARAM)GetDlgItem(dlg,171));
    auto prefs=sf::favorite();
    assert(prefs.style==sf::Art::Prism && prefs.color==5 && prefs.chaos==75 && applied>=10);
    capture(dlg,"windows-activate.bmp");
    view->display(dlg,L"Glimlow",true,L"5 minutes",L"Ribbons",true);
    RECT restore=bounds(dlg,103);
    assert(view->restore && EqualRect(&restore,&choose) && !IsWindowVisible(GetDlgItem(dlg,101)));
    bounds(dlg,124);
    capture(dlg,"windows-selected.bmp");
    view->display(dlg,std::wstring(180,L'X'),false,L"1 minute",L"Off",true);
    assert(bounds(dlg,101).left==activate.left);
    SendMessageW(dlg,WM_CLOSE,0,0);
    assert(!IsWindow(dlg));
    assert(RegOverridePredefKey(HKEY_CURRENT_USER,nullptr)==ERROR_SUCCESS);
    RegCloseKey(root);
    assert(RegDeleteTreeW(HKEY_CURRENT_USER,test.c_str())==ERROR_SUCCESS);
}

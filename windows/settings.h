#pragma once
#include <string>
#include <objbase.h>
#include "update.h"
#include "settings_view.h"
namespace sf {
constexpr auto desktopKey=L"Control Panel\\Desktop";
constexpr auto prefsKey=L"Software\\Glimlow";
inline std::wstring value(LPCWSTR key,LPCWSTR name,LSTATUS *status=nullptr) {
    wchar_t s[32768]{};
    DWORD n=sizeof(s);
    auto result=RegGetValueW(HKEY_CURRENT_USER,key,name,RRF_RT_REG_SZ,nullptr,s,&n);
    if(status) *status=result;
    if(result!=ERROR_SUCCESS) return {};
    return s;
}
inline bool store(LPCWSTR key,LPCWSTR name,const std::wstring& s) {
    return RegSetKeyValueW(HKEY_CURRENT_USER,key,name,REG_SZ,s.c_str(),DWORD((s.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
}
inline std::wstring saverPath() {
    wchar_t system[MAX_PATH]{};
    GetSystemDirectoryW(system,MAX_PATH);
    return std::wstring(system)+L"\\ScreenFractal.scr";
}
inline void refresh(HWND dlg,settings::View &view) {
    LSTATUS status;
    auto current=value(desktopKey,L"SCRNSAVE.EXE",&status);
    BOOL active=FALSE;
    bool known=(status==ERROR_SUCCESS || status==ERROR_FILE_NOT_FOUND)
        && SystemParametersInfoW(SPI_GETSCREENSAVEACTIVE,0,&active,0);
    const bool ours=known && _wcsicmp(saverPath().c_str(),current.c_str())==0;
    auto previous=value(prefsKey,L"Previous",&status);
    auto saved=value(prefsKey,L"Active");
    bool backup=status==ERROR_SUCCESS && (saved==L"1" || saved==L"0");
    UINT seconds=0;
    auto delay=SystemParametersInfoW(SPI_GETSCREENSAVETIMEOUT,0,&seconds,0)
        ? settings::duration(seconds) : L"Set in Windows";
    view.display(dlg,known?settings::name(current,active!=FALSE):L"Set in Windows",ours && active,delay,
        backup?settings::name(previous,saved==L"1"):L"No saved selection",ours && backup);
}
inline INT_PTR CALLBACK configure(HWND dlg,UINT msg,WPARAM w,LPARAM param) {
    auto view=reinterpret_cast<settings::View*>(GetWindowLongPtrW(dlg,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        view=new settings::View;
        SetWindowLongPtrW(dlg,DWLP_USER,reinterpret_cast<LONG_PTR>(view));
        view->fonts(dlg);
        refresh(dlg,*view);
        return TRUE;
    }
    if(!view) return FALSE;
    if(msg==WM_NCDESTROY) {SetWindowLongPtrW(dlg,DWLP_USER,0);delete view;return FALSE;}
    if(msg==WM_PAINT) {settings::panel(dlg);return TRUE;}
    if(msg==WM_DRAWITEM) {settings::icon(*reinterpret_cast<DRAWITEMSTRUCT*>(param));return TRUE;}
    if(msg==WM_CTLCOLORSTATIC) return settings::label(reinterpret_cast<HDC>(w),reinterpret_cast<HWND>(param));
    if(msg==WM_DPICHANGED) PostMessageW(dlg,WM_APP+56,0,0);
    if(msg==WM_APP+56) view->fonts(dlg);
    if((msg==WM_ACTIVATE && LOWORD(w)!=WA_INACTIVE) || msg==WM_SETTINGCHANGE) refresh(dlg,*view);
    if(msg==winupdate::done){winupdate::finish(dlg,param);return TRUE;}
    if(!IsWindowEnabled(GetDlgItem(dlg,104)) && (msg==WM_CLOSE || msg==WM_COMMAND))return TRUE;
    if(msg==WM_CLOSE){EndDialog(dlg,0);return TRUE;}
    if(msg!=WM_COMMAND) return FALSE;
    int id=LOWORD(w);
    if(id==IDCANCEL || id==IDOK){EndDialog(dlg,0);return TRUE;}
    if(id==104){winupdate::start(dlg);return TRUE;}
    if(id==102 || (id==103 && !view->restore)) {
        if(reinterpret_cast<INT_PTR>(ShellExecuteW(dlg,L"open",L"control.exe",L"desk.cpl,,@screensaver",nullptr,SW_SHOW))<=32)
            MessageBoxW(dlg,L"Open Screen Saver Settings in Windows and adjust the Wait time.",L"Glimlow",MB_OK);
        return TRUE;
    }
    if(id!=101 && id!=103) return FALSE;
    std::wstring path=saverPath();
    LSTATUS readStatus;
    auto current=value(desktopKey,L"SCRNSAVE.EXE",&readStatus);
    bool selected=_wcsicmp(path.c_str(),current.c_str())==0;
    BOOL active=FALSE;
    bool ok=SystemParametersInfoW(SPI_GETSCREENSAVEACTIVE,0,&active,0)!=FALSE;
    const BOOL wasActive=active;
    if(!ok || (readStatus!=ERROR_SUCCESS && readStatus!=ERROR_FILE_NOT_FOUND)){
        MessageBoxW(dlg,L"Windows could not read screen saver settings.",L"Glimlow",MB_OK);return TRUE;
    }
    if(id==101){
        if(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES) {
            MessageBoxW(dlg,L"Run the Glimlow MSI to install the screen saver first.",L"Glimlow",MB_OK);return TRUE;
        }
        if(selected && active){
            MessageBoxW(dlg,L"Glimlow is already your screen saver. Choose Configure Timer to adjust the wait time.",L"Glimlow",MB_OK);
            return TRUE;
        }
        if(!selected) ok=ok && store(prefsKey,L"Previous",current) && store(prefsKey,L"Active",active?L"1":L"0");
        ok=ok && store(desktopKey,L"SCRNSAVE.EXE",path);
        active=TRUE;
    } else {
        if(!selected){MessageBoxW(dlg,L"Glimlow is not the current screen saver. Nothing changed.",L"Glimlow",MB_OK);return TRUE;}
        auto previous=value(prefsKey,L"Previous",&readStatus);
        auto saved=value(prefsKey,L"Active");
        if(readStatus!=ERROR_SUCCESS || (saved!=L"0" && saved!=L"1")){
            MessageBoxW(dlg,L"No previous screen saver was saved. Choose Configure Timer to select a different saver in Windows.",L"Glimlow",MB_OK);
            return TRUE;
        }
        active=!previous.empty() && saved==L"1";
        ok=ok && (previous.empty()? RegDeleteKeyValueW(HKEY_CURRENT_USER,desktopKey,L"SCRNSAVE.EXE")==ERROR_SUCCESS
                                   :store(desktopKey,L"SCRNSAVE.EXE",previous));
        path=previous;
    }
    BOOL verify=FALSE;
    ok=ok && SystemParametersInfoW(SPI_SETSCREENSAVEACTIVE,active,nullptr,SPIF_UPDATEINIFILE|SPIF_SENDCHANGE)
          && SystemParametersInfoW(SPI_GETSCREENSAVEACTIVE,0,&verify,0) && verify==active
          && value(desktopKey,L"SCRNSAVE.EXE")==path;
    if(!ok) {
        if(current.empty()) RegDeleteKeyValueW(HKEY_CURRENT_USER,desktopKey,L"SCRNSAVE.EXE");
        else store(desktopKey,L"SCRNSAVE.EXE",current);
        SystemParametersInfoW(SPI_SETSCREENSAVEACTIVE,wasActive,nullptr,SPIF_UPDATEINIFILE|SPIF_SENDCHANGE);
    }
    if(ok && id==103){
        RegDeleteKeyValueW(HKEY_CURRENT_USER,prefsKey,L"Active");
        RegDeleteKeyValueW(HKEY_CURRENT_USER,prefsKey,L"Previous");
    }
    refresh(dlg,*view);
    MessageBoxW(dlg,ok?(id==101?L"Glimlow is now your screen saver. Choose Configure Timer to adjust the wait time.":
        active?L"Your previous screen saver is active again. Glimlow is still installed.":L"Screen saver playback is off again. Glimlow is still installed."):
        L"Windows could not confirm the change. Choose Configure Timer to review your settings.",L"Glimlow",MB_OK);
    return TRUE;
}
inline void preferences(HWND owner) {
    DialogBoxW(GetModuleHandle(nullptr),MAKEINTRESOURCEW(201),owner,configure);
}
}

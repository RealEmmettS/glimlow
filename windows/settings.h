#pragma once
#include <string>
#include <objbase.h>
#include "update.h"
namespace sf {
constexpr auto desktopKey=L"Control Panel\\Desktop";
constexpr auto prefsKey=L"Software\\Glimlow";
inline std::wstring value(LPCWSTR key,LPCWSTR name) {
    wchar_t s[32768]{};
    DWORD n=sizeof(s);
    if(RegGetValueW(HKEY_CURRENT_USER,key,name,RRF_RT_REG_SZ,nullptr,s,&n)!=ERROR_SUCCESS) return {};
    return s;
}
inline bool store(LPCWSTR key,LPCWSTR name,const std::wstring& s) {
    return RegSetKeyValueW(HKEY_CURRENT_USER,key,name,REG_SZ,s.c_str(),DWORD((s.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
}
inline INT_PTR CALLBACK configure(HWND dlg,UINT msg,WPARAM w,LPARAM param) {
    if(msg==WM_INITDIALOG) return TRUE;
    if(msg==winupdate::done){winupdate::finish(dlg,param);return TRUE;}
    if(!IsWindowEnabled(GetDlgItem(dlg,104)) && (msg==WM_CLOSE || msg==WM_COMMAND))return TRUE;
    if(msg==WM_CLOSE){EndDialog(dlg,0);return TRUE;}
    if(msg!=WM_COMMAND) return FALSE;
    int id=LOWORD(w);
    if(id==IDCANCEL || id==IDOK){EndDialog(dlg,0);return TRUE;}
    if(id==104){winupdate::start(dlg);return TRUE;}
    if(id==102) {
        ShellExecuteW(dlg,L"open",L"control.exe",L"desk.cpl,,@screensaver",nullptr,SW_SHOW);
        return TRUE;
    }
    if(id!=101 && id!=103) return FALSE;
    wchar_t system[MAX_PATH]{};
    GetSystemDirectoryW(system,MAX_PATH);
    std::wstring path=std::wstring(system)+L"\\ScreenFractal.scr";
    auto current=value(desktopKey,L"SCRNSAVE.EXE");
    bool selected=_wcsicmp(path.c_str(),current.c_str())==0;
    BOOL active=FALSE;
    bool ok=SystemParametersInfoW(SPI_GETSCREENSAVEACTIVE,0,&active,0)!=FALSE;
    const BOOL wasActive=active;
    if(!ok){MessageBoxW(dlg,L"Windows could not read screen saver settings.",L"Glimlow",MB_OK);return TRUE;}
    if(id==101){
        if(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES) {
            MessageBoxW(dlg,L"Run the Glimlow MSI to install the screen saver first.",L"Glimlow",MB_OK);return TRUE;
        }
        if(!selected) ok=ok && store(prefsKey,L"Previous",current) && store(prefsKey,L"Active",active?L"1":L"0");
        ok=ok && store(desktopKey,L"SCRNSAVE.EXE",path);
        active=TRUE;
    } else {
        if(!selected){MessageBoxW(dlg,L"Glimlow is not the current screen saver. Nothing changed.",L"Glimlow",MB_OK);return TRUE;}
        auto previous=value(prefsKey,L"Previous");
        active=!previous.empty() && value(prefsKey,L"Active")==L"1";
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
    MessageBoxW(dlg,ok?(id==101?L"Glimlow selected. Choose Configure to adjust the wait time.":L"Glimlow removed as the default."):
        L"Windows could not confirm the change. Choose Configure to review your settings.",L"Glimlow",MB_OK);
    return TRUE;
}
inline void preferences(HWND owner) {
    DialogBoxW(GetModuleHandle(nullptr),MAKEINTRESOURCEW(201),owner,configure);
}
}

#pragma once
#include <string>
#include <objbase.h>
#include <commctrl.h>
#include <windowsx.h>
#include "update.h"
#include "settings_view.h"
#include "system_audio.h"
#include <bit>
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
inline Preferences favorite() {
    auto text=value(prefsKey,L"Playback");
    if(text.size()>=64 || std::any_of(text.begin(),text.end(),[](wchar_t c){return c>127;})) return {};
    return Preferences::decode(std::string(text.begin(),text.end()));
}
inline bool saveFavorite(Preferences prefs) {
    auto text=settings::wide(prefs.encode());
    return store(prefsKey,L"Playback",text) && value(prefsKey,L"Playback")==text;
}

inline void displayAudio(HWND dlg,const settings::View &view) {
    bool available=view.playback && view.playback->apply;
    auto mode=available?systemAudio.selected():AudioMode::Off;
    EnableWindow(GetDlgItem(dlg,181),available);
    if(SendDlgItemMessageW(dlg,181,CB_GETCURSEL,0,0)!=int(mode))
        SendDlgItemMessageW(dlg,181,CB_SETCURSEL,int(mode),0);
    SetDlgItemTextW(dlg,182,!available?L"Desktop app only":systemAudio.failed()?L"Denied or unavailable":
        systemAudio.starting()?L"Starting...":L"");
    if(mode==AudioMode::Off) KillTimer(dlg,181);
    else SetTimer(dlg,181,500,nullptr);
}
inline void displayPreferences(HWND dlg,settings::View &view,Preferences prefs) {
    bool live=view.playback && view.playback->apply;
    auto playing=live?view.playback->playing:prefs.style;
    auto text=(live?L"Playing now · ":L"Saved · ")+settings::wide(styleName(playing));
    SetDlgItemTextW(dlg,115,text.c_str());
    auto title=view.editing?L"Included · "+std::to_wstring(std::popcount(prefs.enabled))+L" of "+std::to_wstring(count)
        :prefs.style==Art::Evolve?std::wstring(L"Preferred style"):L"Preferred style · "+settings::wide(styleName(prefs.style));
    SetDlgItemTextW(dlg,114,title.c_str());
    auto number=std::to_wstring(view.page+1)+L" / "+std::to_wstring(settings::pages);
    SetDlgItemTextW(dlg,116,number.c_str());
    SetDlgItemTextW(dlg,185,view.editing?L"Sequential and Shuffle share this list. Keep at least one style."
        :L"A favorite pauses rotation. Choose Automatic to resume.");
    ShowWindow(GetDlgItem(dlg,185),view.page==settings::pages-1?SW_SHOWNA:SW_HIDE);
    SetDlgItemTextW(dlg,176,view.editing?L"Done":L"Edit rotation");
    SendDlgItemMessageW(dlg,175,CB_SETCURSEL,prefs.shuffle?1:0,0);
    ShowWindow(GetDlgItem(dlg,177),view.editing?SW_SHOWNA:SW_HIDE);
    ShowWindow(GetDlgItem(dlg,150),view.editing?SW_HIDE:SW_SHOWNA);
    CheckDlgButton(dlg,150,prefs.style==Art::Evolve?BST_CHECKED:BST_UNCHECKED);
    for(int slot=0;slot<settings::pageSize;slot++) {
        int i=view.page*settings::pageSize+slot;
        auto button=GetDlgItem(dlg,151+slot),image=GetDlgItem(dlg,161+slot);
        for(HWND child:{button,image}) ShowWindow(child,i<count?SW_SHOWNA:SW_HIDE);
        if(i>=count) continue;
        auto bit=1u<<i;
        bool selected=view.editing?(prefs.enabled&bit)!=0:prefs.style==Art(i);
        auto type=view.editing?BS_AUTOCHECKBOX:BS_AUTORADIOBUTTON;
        SendMessageW(button,BM_SETSTYLE,type,TRUE);
        SetWindowTextW(button,settings::wide(names[i]).c_str());
        CheckDlgButton(dlg,151+slot,selected?BST_CHECKED:BST_UNCHECKED);
        EnableWindow(button,!view.editing || prefs.enabled!=bit);
        // An off-page favorite leaves no checked radio in this group.
        auto style=GetWindowLongPtrW(button,GWL_STYLE);
        SetWindowLongPtrW(button,GWL_STYLE,style|WS_TABSTOP);
        InvalidateRect(image,nullptr,FALSE);
    }
    SendDlgItemMessageW(dlg,170,CB_SETCURSEL,prefs.color,0);
    SendDlgItemMessageW(dlg,171,TBM_SETPOS,TRUE,prefs.chaos);
    SetDlgItemInt(dlg,172,prefs.chaos,FALSE);
}
inline void changePreference(HWND dlg,settings::View &view,Setting setting,int n) {
    auto prefs=favorite();
    if(setting==Setting::Style) prefs.style=styleAt(n);
    if(setting==Setting::Rotation) {
        if(n<0) prefs.shuffle=SendDlgItemMessageW(dlg,175,CB_GETCURSEL,0,0)==1;
        else {
            auto enabled=n==0?allStyles:prefs.enabled^(1u<<(n-1));
            if(!enabled || enabled==prefs.enabled) {displayPreferences(dlg,view,prefs);return;}
            prefs.enabled=enabled;
        }
    }
    if(setting==Setting::Color) {
        if(n<0 || n>=paletteCount)return;
        prefs.color=n;
    }
    if(setting==Setting::Chaos) {
        int snapped=snapChaos(n);
        if(n!=snapped) SendDlgItemMessageW(dlg,171,TBM_SETPOS,TRUE,snapped);
        n=snapped;
        if(n==prefs.chaos)return;
        prefs.chaos=n;
    }
    if(!saveFavorite(prefs)) {
        displayPreferences(dlg,view,favorite());
        MessageBoxW(dlg,L"Could not save Glimlow preferences for this account.",L"Glimlow",MB_ICONERROR);
        return;
    }
    if(view.playback && view.playback->apply) {
        if(setting==Setting::Style) view.playback->playing=prefs.style;
        view.playback->apply(prefs,setting);
    }
    if(setting==Setting::Chaos) SetDlgItemInt(dlg,172,n,FALSE);
    else displayPreferences(dlg,view,prefs);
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
        view->playback=reinterpret_cast<settings::Playback*>(param);
        EnableWindow(GetDlgItem(dlg,189),view->playback && view->playback->preview);
        view->fonts(dlg);
        for(auto name:{L"Sequential",L"Shuffle"}) SendDlgItemMessageW(dlg,175,CB_ADDSTRING,0,(LPARAM)name);
        for(auto name:{L"Off",L"Ambient",L"Visualizer"}) SendDlgItemMessageW(dlg,181,CB_ADDSTRING,0,(LPARAM)name);
        for(auto palette:palettes)
            SendDlgItemMessageW(dlg,170,CB_ADDSTRING,0,(LPARAM)settings::wide(palette.name).c_str());
        SendDlgItemMessageW(dlg,171,TBM_SETRANGE,FALSE,MAKELONG(0,100));
        SendDlgItemMessageW(dlg,171,TBM_SETLINESIZE,0,chaosStep);
        SendDlgItemMessageW(dlg,171,TBM_SETPAGESIZE,0,10);
        auto prefs=favorite();
        view->page=prefs.style==Art::Evolve?0:int(prefs.style)/settings::pageSize;
        displayPreferences(dlg,*view,prefs);
        displayAudio(dlg,*view);
        refresh(dlg,*view);
        return TRUE;
    }
    if(!view) return FALSE;
    if(msg==WM_NCDESTROY) {
        if(view->updateJob) view->updateJob->transfer.cancelled=true;
        SetWindowLongPtrW(dlg,DWLP_USER,0);delete view;return FALSE;
    }
    if(msg==WM_TIMER && w==181) {
        if(!SendDlgItemMessageW(dlg,181,CB_GETDROPPEDSTATE,0,0)) displayAudio(dlg,*view);
        return TRUE;
    }
    if(msg==WM_PAINT) {settings::panel(dlg);return TRUE;}
    if(msg==WM_DRAWITEM) {
        auto &item=*reinterpret_cast<DRAWITEMSTRUCT*>(param);
        if(item.CtlID>=161 && item.CtlID<=166) settings::poster(dlg,item,view->page);
        else settings::icon(item);
        return TRUE;
    }
    if(msg==WM_CTLCOLORBTN && GetDlgCtrlID((HWND)param)>=150) return settings::label((HDC)w,(HWND)param);
    if(msg==WM_CTLCOLORSTATIC) return settings::label(reinterpret_cast<HDC>(w),reinterpret_cast<HWND>(param));
    if(msg==WM_DPICHANGED) PostMessageW(dlg,WM_APP+56,0,0);
    if(msg==WM_APP+56) view->fonts(dlg);
    if((msg==WM_ACTIVATE && LOWORD(w)!=WA_INACTIVE) || msg==WM_SETTINGCHANGE) refresh(dlg,*view);
    if(msg==WM_TIMER && w==winupdate::timer) {winupdate::poll(dlg,view->updateJob);return TRUE;}
    if(msg==WM_COMMAND && view->updateJob && view->updateJob->downloading &&
       (LOWORD(w)==188 || LOWORD(w)==IDCANCEL)) {
        view->updateJob->transfer.cancelled=true;
        winupdate::poll(dlg,view->updateJob);
        return TRUE;
    }
    // A pending update must never prevent turning off system audio.
    if(!IsWindowEnabled(GetDlgItem(dlg,104)) && (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)!=181)))return TRUE;
    if(msg==WM_CLOSE || (msg==WM_COMMAND && (LOWORD(w)==IDCANCEL || LOWORD(w)==IDOK))) {
        if(view->playback && view->playback->apply) {
            auto parent=GetParent(dlg);
            if(parent) EnableWindow(parent,TRUE);
            DestroyWindow(dlg);
        } else EndDialog(dlg,0);
        return TRUE;
    }
    if(msg==WM_HSCROLL && (HWND)param==GetDlgItem(dlg,171)) {
        changePreference(dlg,*view,Setting::Chaos,int(SendDlgItemMessageW(dlg,171,TBM_GETPOS,0,0)));
        return TRUE;
    }
    if(msg==WM_MOUSEHWHEEL) {
        POINT p{GET_X_LPARAM(param),GET_Y_LPARAM(param)};
        auto area=settings::galleryBounds(dlg);
        if(!ScreenToClient(dlg,&p) || !PtInRect(&area,p)) {
            view->swipe.reset();
            return FALSE;
        }
        double dx=GET_WHEEL_DELTA_WPARAM(w)*GalleryScroll::threshold/WHEEL_DELTA;
        int step=view->swipe.move(dx,0,GetTickCount64()/1000.,false);
        if(step) SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(step>0?179:178,BN_CLICKED),0);
        return TRUE;
    }
    if(msg!=WM_COMMAND) return FALSE;
    int id=LOWORD(w);
    if(id==189 && HIWORD(w)==BN_CLICKED) {
        if(view->playback && view->playback->preview)
            view->playback->preview(dlg,previewChoice(favorite(),view->editing));
        return TRUE;
    }
    if(id>=161 && id<=166 && HIWORD(w)==STN_CLICKED) {
        id-=10;
        SetFocus(GetDlgItem(dlg,id));
    }
    if(id>=150 && id<=156 && HIWORD(w)==BN_CLICKED) {
        auto slot=id==150?0:view->page*settings::pageSize+id-150;
        if(slot<=count && IsWindowEnabled(GetDlgItem(dlg,id)))
            changePreference(dlg,*view,view->editing?Setting::Rotation:Setting::Style,slot);
        return TRUE;
    }
    if((id==176 || id==178 || id==179) && HIWORD(w)==BN_CLICKED) {
        auto prefs=favorite();
        if(id==176) {
            view->editing=!view->editing;
            if(!view->editing && prefs.style!=Art::Evolve) view->page=int(prefs.style)/settings::pageSize;
        } else view->page=(view->page+(id==179?1:-1)+settings::pages)%settings::pages;
        displayPreferences(dlg,*view,prefs);
        return TRUE;
    }
    if((id==175 && HIWORD(w)==CBN_SELCHANGE) || (id==177 && HIWORD(w)==BN_CLICKED)) {
        changePreference(dlg,*view,Setting::Rotation,id==175?-1:0);
        return TRUE;
    }
    if(id==181) {
        auto event=HIWORD(w);
        if(event==CBN_SELENDCANCEL || event==CBN_CLOSEUP) {
            displayAudio(dlg,*view);
            return TRUE;
        }
        // Arrows only highlight an item while the list is open. A closed
        // combo commits arrows immediately and may repeat an accepted change.
        if(event==CBN_SELCHANGE && SendDlgItemMessageW(dlg,181,CB_GETDROPPEDSTATE,0,0)) return TRUE;
        if(event!=CBN_SELENDOK && event!=CBN_SELCHANGE) return FALSE;
        int mode=int(SendDlgItemMessageW(dlg,181,CB_GETCURSEL,0,0));
        if(event==CBN_SELCHANGE && mode==int(systemAudio.selected())) return TRUE;
        if(view->playback && view->playback->apply && mode>=0 && mode<=int(AudioMode::Visualizer)) {
            auto prefs=favorite();
            prefs.audio=AudioMode(mode);
            view->playback->apply(prefs,Setting::Audio);
        }
        displayAudio(dlg,*view);
        return TRUE;
    }
    if(id==170 && HIWORD(w)==CBN_SELCHANGE) {
        changePreference(dlg,*view,Setting::Color,int(SendDlgItemMessageW(dlg,170,CB_GETCURSEL,0,0)));
        return TRUE;
    }
    if(id==104){winupdate::start(dlg,view->updateJob);return TRUE;}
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
inline void initSettings() {
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_BAR_CLASSES|ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&controls);
}
}

#pragma once
#include "../src/update.h"
#include <winhttp.h>
#include <bcrypt.h>
#include <thread>
#include <memory>
#include <fstream>
#include <filesystem>
namespace sf::winupdate {
constexpr UINT done=WM_APP+55;
struct Internet {
    HINTERNET h;
    explicit Internet(HINTERNET handle):h(handle){if(!h)throw std::runtime_error("Connection failed");}
    ~Internet(){WinHttpCloseHandle(h);}
};
inline std::string fetch(const std::string& url,size_t limit){
    std::wstring path(url.begin()+std::string("https://github.com").size(),url.end());
    Internet session(WinHttpOpen(L"Glimlow updater",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0));
    WinHttpSetTimeouts(session.h,10000,10000,15000,30000);
    Internet host(WinHttpConnect(session.h,L"github.com",INTERNET_DEFAULT_HTTPS_PORT,0));
    Internet req(WinHttpOpenRequest(host.h,L"GET",path.c_str(),nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH));
    DWORD code=0,n=sizeof(code);
    if(!WinHttpSendRequest(req.h,nullptr,0,nullptr,0,0,0) || !WinHttpReceiveResponse(req.h,nullptr)
        || !WinHttpQueryHeaders(req.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&code,&n,nullptr)
        ) throw std::runtime_error("Download unavailable");
    if(url==update::manifest && code==404)throw std::domain_error("Missing catalog");
    if(code!=200)throw std::runtime_error("Download unavailable");
    std::string data;
    char buf[32768];
    do {
        if(!WinHttpReadData(req.h,buf,sizeof(buf),&n) || data.size()+n>limit)throw std::runtime_error("Download failed");
        data.append(buf,n);
    } while(n);
    return data;
}
struct Result {update::Offer offer;std::wstring msi;bool error=false,missing=false;};
inline void start(HWND dlg,update::Offer offer={}){
    EnableWindow(GetDlgItem(dlg,104),FALSE);
    SetDlgItemTextW(dlg,104,offer.url.empty()?L"Checking...":L"Downloading...");
    std::thread([dlg,offer]{
        auto result=std::make_unique<Result>();
        try {
            if(offer.url.empty()) result->offer=update::check(fetch(update::manifest,65536),"Glimlow-x64.msi",GLIMLOW_VERSION);
            else {
                auto data=fetch(offer.url,update::limit);
                unsigned char digest[32];
                if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,(PUCHAR)data.data(),(ULONG)data.size(),digest,32)<0 ||
                    update::hex(digest)!=offer.sha)throw std::runtime_error("Bad hash");
                GUID id{};wchar_t unique[64]{};
                if(FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id,unique,64))throw std::runtime_error("Cannot create update folder");
                auto dir=std::filesystem::temp_directory_path()/unique;
                if(!std::filesystem::create_directory(dir))throw std::runtime_error("Temp folder exists");
                auto path=dir/L"Glimlow-x64.msi";
                std::ofstream file(path,std::ios::binary);
                file.write(data.data(),data.size());file.close();
                if(!file)throw std::runtime_error("Cannot save update");
                result->msi=path.wstring();
            }
        } catch(const std::domain_error&){result->missing=true;}
        catch(...){result->error=true;}
        if(PostMessageW(dlg,done,0,reinterpret_cast<LPARAM>(result.get()))) result.release();
    }).detach();
}
inline void finish(HWND dlg,LPARAM param){
    std::unique_ptr<Result> result(reinterpret_cast<Result*>(param));
    SetDlgItemTextW(dlg,104,L"Check for Updates...");EnableWindow(GetDlgItem(dlg,104),TRUE);
    if(result->missing) MessageBoxW(dlg,L"The latest release does not include an update catalog yet.",L"Glimlow",MB_OK);
    else if(result->error) MessageBoxW(dlg,L"Cannot download or verify the update. Your installation is unchanged.",L"Glimlow",MB_OK);
    else if(!result->msi.empty()){
        if((INT_PTR)ShellExecuteW(dlg,L"open",result->msi.c_str(),nullptr,nullptr,SW_SHOWNORMAL)<=32)
            MessageBoxW(dlg,L"Windows Installer could not start.",L"Glimlow",MB_OK);
        else {auto parent=GetParent(dlg);SendMessageW(dlg,WM_CLOSE,0,0);DWORD pid=0;GetWindowThreadProcessId(parent,&pid);if(parent && pid==GetCurrentProcessId())PostMessageW(parent,WM_CLOSE,0,0);}
    }else if(result->offer.newer){
        auto &v=result->offer.version;
        auto text=L"Glimlow "+std::wstring(v.begin(),v.end())+L" is available. Download and run the Windows MSI? This installs the app and screen saver, including when launched from a portable copy.";
        if(MessageBoxW(dlg,text.c_str(),L"Glimlow",MB_YESNO|MB_ICONINFORMATION)==IDYES)start(dlg,result->offer);
    }else MessageBoxW(dlg,L"Glimlow is up to date on Windows.",L"Glimlow",MB_OK);
}
}

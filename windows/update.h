#pragma once
#include "../src/update.h"
#include <winhttp.h>
#include <bcrypt.h>
#include <thread>
#include <memory>
#include <fstream>
#include <filesystem>
namespace sf::winupdate {
constexpr UINT_PTR timer=104;
struct Internet {
    HINTERNET h;
    explicit Internet(HINTERNET handle):h(handle){if(!h)throw std::runtime_error("Connection failed");}
    ~Internet(){WinHttpCloseHandle(h);}
};
inline std::string fetch(const std::string& url,size_t limit,update::Transfer *transfer=nullptr){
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
    if(transfer) {
        DWORD total=0,bytes=sizeof(total);
        if(WinHttpQueryHeaders(req.h,WINHTTP_QUERY_CONTENT_LENGTH|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&total,&bytes,nullptr)) {
            if(total>limit) throw std::runtime_error("Installer too large");
            transfer->total=total;
        }
    }
    std::string data;
    char buf[32768];
    do {
        if(transfer && transfer->cancelled) throw std::runtime_error("Cancelled");
        if(!WinHttpReadData(req.h,buf,sizeof(buf),&n) || data.size()+n>limit)throw std::runtime_error("Download failed");
        data.append(buf,n);
        if(transfer) transfer->received=data.size();
    } while(n);
    return data;
}
struct Result {
    update::Transfer transfer;
    update::Offer offer;
    std::wstring msi;
    bool error=false,missing=false,downloading=false;
    std::atomic<bool> done{false};
    ~Result() {
        if(transfer.cancelled && !msi.empty()) {
            std::error_code ignored;
            std::filesystem::remove(msi,ignored);
            std::filesystem::remove(std::filesystem::path(msi).parent_path(),ignored);
        }
    }
};
using Job=std::shared_ptr<Result>;
inline void display(HWND dlg,const update::Progress &p) {
    auto label=p.label();
    SetDlgItemTextW(dlg,186,std::wstring(label.begin(),label.end()).c_str());
    SendDlgItemMessageW(dlg,187,PBM_SETPOS,WPARAM(p.fraction()*1000),0);
    ShowWindow(GetDlgItem(dlg,187),p.known() || p.verifying?SW_SHOWNA:SW_HIDE);
}
inline void showTransfer(HWND dlg,bool active) {
    for(int id:{104,111,112,189}) ShowWindow(GetDlgItem(dlg,id),active?SW_HIDE:SW_SHOWNA);
    for(int id:{186,188}) ShowWindow(GetDlgItem(dlg,id),active?SW_SHOWNA:SW_HIDE);
    if(active) {
        SendDlgItemMessageW(dlg,187,PBM_SETRANGE32,0,1000);
        display(dlg,{});
        SetFocus(GetDlgItem(dlg,188));
    } else ShowWindow(GetDlgItem(dlg,187),SW_HIDE);
}
inline void start(HWND dlg,Job &job,update::Offer offer={}){
    if(job) return;
    if(!SetTimer(dlg,timer,60,nullptr)) {
        MessageBoxW(dlg,L"Cannot start the updater.",L"Glimlow",MB_OK);
        return;
    }
    job=std::make_shared<Result>();
    job->downloading=!offer.url.empty();
    EnableWindow(GetDlgItem(dlg,104),FALSE);
    if(job->downloading) showTransfer(dlg,true);
    else SetDlgItemTextW(dlg,104,L"Checking...");
    std::thread([result=job,offer]{
        try {
            if(offer.url.empty()) result->offer=update::check(fetch(update::manifest,65536),"Glimlow-x64.msi",GLIMLOW_VERSION);
            else {
                auto data=fetch(offer.url,update::limit,&result->transfer);
                result->transfer.verifyDownload();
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
        result->done=true;
    }).detach();
}
inline void poll(HWND dlg,Job &job) {
    if(!job) return;
    if(!job->done && !job->transfer.cancelled) {
        if(job->downloading) display(dlg,job->transfer.progress());
        return;
    }
    KillTimer(dlg,timer);
    auto result=std::move(job);
    if(result->downloading) showTransfer(dlg,false);
    SetDlgItemTextW(dlg,104,L"Check for Updates...");EnableWindow(GetDlgItem(dlg,104),TRUE);
    if(result->downloading) SetFocus(GetDlgItem(dlg,104));
    if(result->transfer.cancelled) return;
    if(result->missing) MessageBoxW(dlg,L"The latest release does not include an update catalog yet.",L"Glimlow",MB_OK);
    else if(result->error) MessageBoxW(dlg,L"Cannot download or verify the update. Your installation is unchanged.",L"Glimlow",MB_OK);
    else if(!result->msi.empty()){
        if((INT_PTR)ShellExecuteW(dlg,L"open",result->msi.c_str(),nullptr,nullptr,SW_SHOWNORMAL)<=32)
            MessageBoxW(dlg,L"Windows Installer could not start.",L"Glimlow",MB_OK);
        else {auto parent=GetParent(dlg);SendMessageW(dlg,WM_CLOSE,0,0);DWORD pid=0;GetWindowThreadProcessId(parent,&pid);if(parent && pid==GetCurrentProcessId())PostMessageW(parent,WM_CLOSE,0,0);}
    }else if(result->offer.newer){
        auto &v=result->offer.version;
        auto text=L"Glimlow "+std::wstring(v.begin(),v.end())+L" is available. Download and run the Windows MSI? This installs the app and screen saver, including when launched from a portable copy.";
        if(MessageBoxW(dlg,text.c_str(),L"Glimlow",MB_YESNO|MB_ICONINFORMATION)==IDYES)start(dlg,job,result->offer);
    }else MessageBoxW(dlg,L"Glimlow is up to date on Windows.",L"Glimlow",MB_OK);
}
}

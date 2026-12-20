#include "update_progress.h"
#include <gtk/gtk.h>
#include <curl/curl.h>
#include <filesystem>
#include <fstream>
#include <thread>
#include <memory>
#include <sys/stat.h>
#include <unistd.h>
namespace {
namespace fs=std::filesystem;
using sf::update::Offer;
struct Result {
    GtkWindow *owner;
    GtkWidget *button;
    Offer offer;
    std::string error;
    fs::path file;
    UpdateProgress progress;
    ~Result(){
        if(!file.empty() && (getenv("APPIMAGE") || progress.transfer.cancelled)){
            std::error_code ignore;
            fs::remove(file,ignore);
            fs::remove(file.parent_path(),ignore);
        }
        g_object_unref(owner);g_object_unref(button);
    }
};
std::string fetch(const std::string& url,size_t limit,sf::update::Transfer *transfer=nullptr){
    struct Sink {std::string data;size_t limit;sf::update::Transfer *transfer;} sink{{},limit,transfer};
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> req(curl_easy_init(),curl_easy_cleanup);
    if(!req)throw std::runtime_error("Cannot start download");
    curl_easy_setopt(req.get(),CURLOPT_URL,url.c_str());
    curl_easy_setopt(req.get(),CURLOPT_FAILONERROR,1L);
    curl_easy_setopt(req.get(),CURLOPT_FOLLOWLOCATION,1L);
    curl_easy_setopt(req.get(),CURLOPT_REDIR_PROTOCOLS_STR,"https");
    curl_easy_setopt(req.get(),CURLOPT_TIMEOUT,90L);
    if(transfer) {
        curl_easy_setopt(req.get(),CURLOPT_NOPROGRESS,0L);
        curl_easy_setopt(req.get(),CURLOPT_XFERINFODATA,&sink);
        curl_easy_setopt(req.get(),CURLOPT_XFERINFOFUNCTION,+[](void *user,curl_off_t total,curl_off_t now,curl_off_t,curl_off_t)->int{
            auto &s=*static_cast<Sink*>(user);
            if(s.transfer->cancelled) return 1;
            // Only accept a length for the response actually being written.
            if(now>0 && now==curl_off_t(s.data.size()) && total>0) {
                if(total>curl_off_t(s.limit)) return 1;
                s.transfer->total=size_t(total);
            }
            return 0;
        });
    }
    curl_easy_setopt(req.get(),CURLOPT_WRITEDATA,&sink);
    curl_easy_setopt(req.get(),CURLOPT_WRITEFUNCTION,+[](char *ptr,size_t size,size_t n,void *arg)->size_t{
        auto &dest=*(Sink*)arg;
        if((dest.transfer && dest.transfer->cancelled) || size*n>dest.limit-dest.data.size())return 0;
        dest.data.append(ptr,size*n);
        if(dest.transfer) dest.transfer->received=dest.data.size();
        return size*n;
    });
    auto result=curl_easy_perform(req.get());
    long status=0;
    curl_easy_getinfo(req.get(),CURLINFO_RESPONSE_CODE,&status);
    if(url==sf::update::manifest && status==404)throw std::domain_error("The latest release does not include an update catalog yet.");
    if(result!=CURLE_OK || status!=200)throw std::runtime_error("Download unavailable");
    return sink.data;
}
void message(GtkWindow *owner,const char *text){
    auto d=gtk_message_dialog_new(owner,GTK_DIALOG_MODAL,GTK_MESSAGE_INFO,GTK_BUTTONS_CLOSE,"%s",text);
    g_signal_connect_swapped(d,"response",G_CALLBACK(gtk_window_destroy),d);gtk_window_present(GTK_WINDOW(d));
}
void download(Result *r);
gboolean finish(gpointer data){
    std::unique_ptr<Result> r((Result*)data);
    r->progress.close();
    gtk_widget_set_sensitive(r->button,TRUE);gtk_button_set_label(GTK_BUTTON(r->button),"Check for Updates…");
    if(!gtk_widget_get_visible(GTK_WIDGET(r->owner))) r->progress.transfer.cancelled=true;
    if(r->progress.transfer.cancelled) return G_SOURCE_REMOVE;
    if(!r->error.empty()) message(r->owner,r->error.c_str());
    else if(!r->file.empty()){
        if(const char *path=getenv("APPIMAGE")){
            if(chmod(r->file.c_str(),0755) || rename(r->file.c_str(),path))
                message(r->owner,"Cannot replace this AppImage. Check folder permissions.");
            else message(r->owner,"Update installed. Quit and reopen Glimlow to use the new version.");
        } else {
            auto uri=g_filename_to_uri(r->file.c_str(),nullptr,nullptr);
            GError *error=nullptr;
            if(!uri || !g_app_info_launch_default_for_uri(uri,nullptr,&error))
                message(r->owner,("Open the verified package with your software installer: "+r->file.string()).c_str());
            else message(r->owner,"Finish the update in your software installer, then restart Glimlow.");
            g_clear_error(&error);g_free(uri);
        }
    } else if(!r->offer.newer)message(r->owner,"Glimlow " GLIMLOW_VERSION " is up to date.");
    else {
        auto msg=gtk_message_dialog_new(r->owner,GTK_DIALOG_MODAL,GTK_MESSAGE_QUESTION,GTK_BUTTONS_YES_NO,
            "Download and install Glimlow %s (%s)?",r->offer.version.c_str(),r->offer.file.c_str());
        g_signal_connect(msg,"response",G_CALLBACK(+[](GtkWindow *d,int response,gpointer data){
            gtk_window_destroy(d);
            if(response==GTK_RESPONSE_YES)download((Result*)data);else delete (Result*)data;
        }),r.release());
        gtk_window_present(GTK_WINDOW(msg));
    }
    return G_SOURCE_REMOVE;
}
void download(Result *r){
    gtk_widget_set_sensitive(r->button,FALSE);gtk_button_set_label(GTK_BUTTON(r->button),r->offer.url.empty()?"Checking…":"Downloading…");
    if(!r->offer.url.empty()) r->progress.show(r->owner);
    std::thread([r]{
        try {
            if(r->offer.url.empty()){
                std::string cpu;
#ifdef __aarch64__
                cpu="arm64";
#else
                cpu="x64";
#endif
                auto ext=getenv("APPIMAGE")?".AppImage":fs::exists("/etc/debian_version")?".deb":".rpm";
                r->offer=sf::update::check(fetch(sf::update::manifest,65536),"Glimlow-linux-"+cpu+ext,GLIMLOW_VERSION);
            }else{
                auto bytes=fetch(r->offer.url,sf::update::limit,&r->progress.transfer);
                r->progress.transfer.verifyDownload();
                gchar *digest=g_compute_checksum_for_data(G_CHECKSUM_SHA256,(guchar*)bytes.data(),bytes.size());
                bool ok=digest && r->offer.sha==digest;g_free(digest);
                if(!ok)throw std::runtime_error("Checksum mismatch");
                auto dir=getenv("APPIMAGE")?fs::path(getenv("APPIMAGE")).parent_path():fs::path(g_get_user_cache_dir());
                fs::create_directories(dir);
                std::string path=(dir/(".glimlow-XXXXXX")).string();
                if(!mkdtemp(path.data()))throw std::runtime_error("Cannot save package");
                r->file=fs::path(path)/r->offer.file;
                if(!g_file_set_contents(r->file.c_str(),bytes.data(),bytes.size(),nullptr))throw std::runtime_error("Cannot save package");
            }
        }catch(const std::domain_error& e){r->error=e.what();}
        catch(...){r->error="Cannot download or verify the update. Your installation is unchanged.";}
        g_idle_add(finish,r);
    }).detach();
}
}
void checkUpdates(GtkWidget *button,gpointer parent){
    download(new Result{GTK_WINDOW(g_object_ref(parent)),GTK_WIDGET(g_object_ref(button))});
}

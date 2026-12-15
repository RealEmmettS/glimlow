#pragma once
#include "scene.h"
#include <windows.h>
#include <string_view>
#include <cwchar>

namespace sf {
enum class Mode { App, Saver, Preview, Settings, Invalid };
struct Options { Mode mode; HWND parent=nullptr; };
inline Options parse(int argc, wchar_t** argv, bool scr) {
    if(argc<2) return {scr?Mode::Settings:Mode::App};
    std::wstring_view arg(argv[1]);
    if(arg.size()<2 || (arg[0]!=L'/' && arg[0]!=L'-')) return {Mode::Invalid};
    auto key=towlower(arg[1]);
    if(key==L's' && arg.size()==2) return {Mode::Saver};
    if(key!=L'p' && key!=L'c') return {Mode::Invalid};
    const wchar_t* value=nullptr;
    if(arg.size()>2 && arg[2]==L':') value=arg.data()+3;
    else if(arg.size()==2 && argc>=3) value=argv[2];
    else if(arg.size()!=2) return {Mode::Invalid};
    HWND parent=nullptr;
    if(value) {
        wchar_t* end=nullptr;
        auto number=std::wcstoull(value,&end,10);
        if(end!=value && !*end && number && number<=UINT32_MAX)
            parent=reinterpret_cast<HWND>(static_cast<UINT_PTR>(number));
    }
    if(key==L'c') return {Mode::Settings,parent};
    return {parent?Mode::Preview:Mode::Invalid,parent};
}

} // namespace sf

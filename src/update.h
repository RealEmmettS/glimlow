#pragma once
#include <array>
#include <charconv>
#include <sstream>
#include <string>
#include <stdexcept>

namespace sf::update {
inline const std::string base="https://github.com/RealEmmettS/glimlow/releases/";
inline const std::string manifest=base+"latest/download/updates.txt";
using Version=std::array<int,3>;
inline Version parse(const std::string& text){
    Version v{};
    const char *start=text.data(),*end=start+text.size();
    for(int i=0;i<3;i++){
        if(start==end || *start<'0' || *start>'9') throw std::runtime_error("Invalid version");
        auto [pos,ec]=std::from_chars(start,end,v[i]);
        if(ec!=std::errc{} || (pos-start>1 && *start=='0') || (i<2 ? pos==end || *pos!='.' : pos!=end))
            throw std::runtime_error("Invalid version");
        start=pos+(i<2);
    }
    return v;
}
struct Offer {
    std::string version,file,sha,url;
    bool newer=false;
};
// The file name is chosen locally. Never execute a URL or path supplied by the manifest.
inline Offer check(const std::string& text,const std::string& filename,const std::string& installed) {
    if(text.size()>65536)throw std::runtime_error("Update list too large");
    std::istringstream lines(text);
    Offer result;
    std::string tag;
    for(std::string line;std::getline(lines,line);) {
        std::istringstream fields(line);
        std::string release,file,version,hash,extra;
        if(!(fields>>release>>file>>version>>hash) || fields>>extra || hash.size()!=64 ||
           hash.find_first_not_of("0123456789abcdef")!=std::string::npos || parse(version)>parse(release))
            throw std::runtime_error("Invalid update list");
        if(tag.empty())tag=release;
        if(tag!=release || release.substr(0,release.rfind('.'))!=version.substr(0,version.rfind('.')))
            throw std::runtime_error("Inconsistent release versions");
        if(file!=filename)continue;
        if(!result.url.empty()) throw std::runtime_error("Ambiguous update list");
        result={version,file,hash,base+"download/v"+release+"/"+file,parse(version)>parse(installed)};
    }
    if(result.url.empty()) throw std::runtime_error("Installer unavailable");
    return result;
}
inline std::string hex(const unsigned char* bytes){
    constexpr auto digits="0123456789abcdef";
    std::string result;
    for(int i=0;i<32;i++){result+=digits[bytes[i]>>4];result+=digits[bytes[i]&15];}
    return result;
}
constexpr size_t limit=128u*1024*1024;
} // namespace sf::update

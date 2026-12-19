#pragma once
#include "preference.h"
#include <fstream>

namespace sf {
// Never parse a prefix of a corrupt or oversized file as a valid preference.
inline Preferences readStyle(const char *path) {
    if(!path) return {};
    std::ifstream file(path,std::ios::binary);
    char data[64];
    file.read(data,sizeof data);
    if(!file.eof() || file.bad()) return {};
    return Preferences::decode({data,static_cast<size_t>(file.gcount())});
}
}

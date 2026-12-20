#pragma once
#include "style_file.h"
#include "journey.h"
#include <glib.h>
#include <string>

namespace glimlow {
inline std::string styleFolder() {
    return std::string(g_get_user_config_dir())+"/glimlow";
}
inline sf::Preferences favorite() {
    return sf::readStyle((styleFolder()+"/playback").c_str());
}
inline sf::Journey startSession(double &elapsed) {
    elapsed=0;
    return sf::Journey(favorite());
}
inline bool saveFavorite(sf::Preferences choice) {
    auto key=choice.encode();
    auto folder=styleFolder();
    return g_mkdir_with_parents(folder.c_str(),0700)==0 &&
        g_file_set_contents_full((folder+"/playback").c_str(),key.data(),key.size(),
            G_FILE_SET_CONTENTS_CONSISTENT,0600,nullptr) && favorite()==choice;
}
}

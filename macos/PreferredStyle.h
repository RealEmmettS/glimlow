#pragma once
#import <Foundation/Foundation.h>
#include <pwd.h>
#include <unistd.h>
#include "style_file.h"

namespace gl {
// The saver host's NSHomeDirectory is its own container. Both processes
// read the same account's Application Support file. Only the app writes it.
inline NSString *styleFile() {
    struct passwd entry{}, *user=nullptr;
    char buffer[16384];
    if(getpwuid_r(getuid(),&entry,buffer,sizeof buffer,&user) || !user || !user->pw_dir) return nil;
    NSString *home=[NSFileManager.defaultManager stringWithFileSystemRepresentation:user->pw_dir
        length:strlen(user->pw_dir)];
    return [home stringByAppendingPathComponent:@"Library/Application Support/Glimlow/playback"];
}
inline sf::Preferences favorite(NSString *path=styleFile()) {
    return sf::readStyle(path.fileSystemRepresentation);
}
inline bool saveFavorite(NSString *path,sf::Preferences style) {
    if(!path || ![NSFileManager.defaultManager createDirectoryAtPath:path.stringByDeletingLastPathComponent
        withIntermediateDirectories:YES attributes:nil error:nil]) return false;
    auto key=style.encode();
    NSData *data=[NSData dataWithBytes:key.data() length:key.size()];
    return [data writeToFile:path options:NSDataWritingAtomic error:nil] && favorite(path)==style;
}
}

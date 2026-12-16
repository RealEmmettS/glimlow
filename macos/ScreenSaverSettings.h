#pragma once
#import <Foundation/Foundation.h>

namespace saver {
inline NSString *pane(NSInteger major, bool timer) {
    if (major >= 26) return @"x-apple.systempreferences:com.apple.Wallpaper-Settings.extension?ScreenSaver";
    return timer ? @"x-apple.systempreferences:com.apple.Lock-Screen-Settings.extension"
                 : @"x-apple.systempreferences:com.apple.ScreenSaver-Settings.extension";
}

enum class Action { activate, restore, alreadySelected, otherSelected, unknown, missingPrevious };

inline Action decide(BOOL activate, NSString *current, NSString *previous) {
    if (!current.length) return Action::unknown;
    bool selected = [current isEqualToString:@"Glimlow"];
    if (activate) return selected ? Action::alreadySelected : Action::activate;
    if (!selected) return Action::otherSelected;
    if (!previous.length || [previous isEqualToString:@"Glimlow"]) return Action::missingPrevious;
    return Action::restore;
}

// System Events can return the old name briefly after accepting a change.
struct Confirmation {
    enum class Result { waiting, confirmed, unconfirmed };
    int checks = 0;
    int matches = 0;
    Result observe(NSString *current, NSString *target) {
        ++checks;
        matches = [current isEqualToString:target] ? matches+1 : 0;
        if (matches >= 2) return Result::confirmed;
        return checks < 15 ? Result::waiting : Result::unconfirmed;
    }
};
}

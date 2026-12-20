#pragma once
#import <Cocoa/Cocoa.h>

#include "preference.h"
typedef void (^GLStyleAction)(sf::Preferences choice,sf::Setting setting);
typedef void (^GLPreviewAction)(NSWindow *settings,sf::Preferences choice);

@interface GLSettingsController : NSWindowController <NSWindowDelegate>
@property(copy) GLStyleAction playStyle;
@property(copy) GLPreviewAction previewStyle;
- (instancetype)initWithStyleFile:(NSString *)path;
- (void)prepareToShow;
- (void)displaySelection:(NSString *)name;
- (void)displayPrevious:(NSString *)name delay:(NSNumber *)seconds;
@end

void showPreferences(sf::Art playing, GLStyleAction play, GLPreviewAction preview);
void updatePlayingStyle(sf::Art playing);

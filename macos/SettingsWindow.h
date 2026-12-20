#pragma once
#import <Cocoa/Cocoa.h>

#include "preference.h"
typedef void (^GLStyleAction)(sf::Preferences choice,sf::Setting setting);

@interface GLSettingsController : NSWindowController <NSWindowDelegate>
@property(copy) GLStyleAction playStyle;
- (instancetype)initWithStyleFile:(NSString *)path;
- (void)prepareToShow;
- (void)displaySelection:(NSString *)name;
- (void)displayPrevious:(NSString *)name delay:(NSNumber *)seconds;
@end

void showPreferences(sf::Art playing, GLStyleAction play);
void updatePlayingStyle(sf::Art playing);

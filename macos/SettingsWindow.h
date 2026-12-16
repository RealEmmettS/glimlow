#pragma once
#import <Cocoa/Cocoa.h>

@interface GLSettingsController : NSWindowController <NSWindowDelegate>
- (void)displaySelection:(NSString *)name;
- (void)displayPrevious:(NSString *)name delay:(NSNumber *)seconds;
@end

void showPreferences();

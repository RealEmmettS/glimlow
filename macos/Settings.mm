#import <Cocoa/Cocoa.h>
#import "ScreenSaverSettings.h"

static NSString *currentSaver() {
    NSAppleScript *read = [[NSAppleScript alloc] initWithSource:
        @"tell application \"System Events\" to return name of current screen saver"];
    return [read executeAndReturnError:nil].stringValue;
}

static void requestSaver(NSString *name) {
    // Pass the saved name as data. Saver titles can contain quotes and other punctuation.
    NSAppleScript *write = [[NSAppleScript alloc] initWithSource:
        @"on run argv\n"
         "set saverName to item 1 of argv\n"
         "tell application \"System Events\" to set current screen saver to screen saver named saverName\n"
         "end run"];
    NSAppleEventDescriptor *args = [NSAppleEventDescriptor listDescriptor];
    [args insertDescriptor:[NSAppleEventDescriptor descriptorWithString:name] atIndex:1];
    NSAppleEventDescriptor *event = [NSAppleEventDescriptor appleEventWithEventClass:kCoreEventClass
        eventID:kAEOpenApplication targetDescriptor:nil returnID:kAutoGenerateReturnID transactionID:kAnyTransactionID];
    [event setParamDescriptor:args forKeyword:keyDirectObject];
    [write executeAppleEvent:event error:nil];
}

static NSInteger systemVersion() { return NSProcessInfo.processInfo.operatingSystemVersion.majorVersion; }

static void openSettings(bool timer) {
    NSURL *url = [NSURL URLWithString:saver::pane(systemVersion(),timer)];
    if (![NSWorkspace.sharedWorkspace openURL:url]) {
        NSAlert *alert = [NSAlert new];
        alert.messageText = @"Couldn’t open System Settings";
        alert.informativeText = systemVersion() >= 26 ? @"Open System Settings → Wallpaper → Screen Saver."
            : timer ? @"Open System Settings → Lock Screen → Start Screen Saver when inactive."
                    : @"Open System Settings → Screen Saver.";
        [alert runModal];
    }
}

static void message(NSString *title, NSString *detail, bool manual = false) {
    NSAlert *alert = [NSAlert new];
    alert.messageText = title;
    alert.informativeText = detail;
    [alert addButtonWithTitle:@"Done"];
    if (manual) [alert addButtonWithTitle:@"Open Screen Saver…"];
    if ([alert runModal] == NSAlertSecondButtonReturn && manual) openSettings(false);
}

static NSString *timerStatus() {
    NSNumber *delay = CFBridgingRelease(CFPreferencesCopyValue(CFSTR("idleTime"),
        CFSTR("com.apple.screensaver"),kCFPreferencesCurrentUser,kCFPreferencesCurrentHost));
    if (![delay isKindOfClass:NSNumber.class]) return @"Choose Configure Timer to set when the screen saver starts.";
    NSInteger seconds = delay.integerValue;
    if (seconds == 0) return @"The timer is set to Never. Choose Configure Timer to turn on automatic playback.";
    if (seconds == 60) return @"The screen saver starts after 1 minute of inactivity.";
    if (seconds % 60 == 0) return [NSString stringWithFormat:@"The screen saver starts after %ld minutes of inactivity.",(long)seconds/60];
    return [NSString stringWithFormat:@"The screen saver starts after %ld seconds of inactivity.",(long)seconds];
}

static void selectSaver(BOOL activate) {
    NSUserDefaults *prefs = NSUserDefaults.standardUserDefaults;
    NSString *previous = [prefs stringForKey:@"previousSaver"];
    NSString *current = currentSaver();
    using Action = saver::Action;
    switch (saver::decide(activate,current,previous)) {
        case Action::unknown:
            message(@"macOS couldn’t report your screen saver",
                @"Allow Glimlow to control System Events in Privacy & Security → Automation, or choose a screen saver manually.",true);
            return;
        case Action::otherSelected:
            message(@"Another screen saver is selected",
                [NSString stringWithFormat:@"Your current selection, %@, was left unchanged.",current]);
            return;
        case Action::alreadySelected:
            message(@"Glimlow is already your screen saver",timerStatus());
            return;
        case Action::missingPrevious:
            message(@"No previous screen saver was saved",
                @"Choose a different screen saver in System Settings. Glimlow will stay installed.",true);
            return;
        case Action::activate:
            if (![NSFileManager.defaultManager fileExistsAtPath:@"/Library/Screen Savers/Glimlow.saver"]) {
                message(@"Screen saver missing",@"Run the Glimlow installer to add the screen saver, then try again.");
                return;
            }
            [prefs setObject:current forKey:@"previousSaver"];
            if (![[prefs stringForKey:@"previousSaver"] isEqualToString:current]) {
                message(@"Couldn’t save your previous screen saver",@"Your selection was left unchanged.");
                return;
            }
            break;
        case Action::restore: break;
    }
    NSString *target = activate ? @"Glimlow" : previous;
    NSWindow *parent = NSApp.mainWindow;
    NSAlert *progress = [NSAlert new];
    progress.messageText = activate ? @"Activating Glimlow…" : @"Restoring your previous screen saver…";
    progress.informativeText = @"Waiting for macOS to confirm the selection.";
    [progress addButtonWithTitle:@"Close"];
    [progress beginSheetModalForWindow:parent completionHandler:nil];
    requestSaver(target);

    __block saver::Confirmation confirmation;
    [NSTimer scheduledTimerWithTimeInterval:0.2 repeats:YES block:^(NSTimer *timer) {
        if (parent.attachedSheet != progress.window) { [timer invalidate]; return; }
        using Result = saver::Confirmation::Result;
        Result result = confirmation.observe(currentSaver(),target);
        if (result == Result::waiting) return;
        [timer invalidate];
        [parent endSheet:progress.window];
        if (result == Result::confirmed) {
            if (!activate) [prefs removeObjectForKey:@"previousSaver"];
            message(activate ? @"Glimlow is now your screen saver" : @"Previous screen saver restored",
                activate ? timerStatus() : [NSString stringWithFormat:@"%@ is selected again. Glimlow is still installed.",target]);
        } else {
            NSString *step = systemVersion() >= 26 ? @"Choose Custom, then select" : @"Select";
            message(@"Couldn’t confirm the change",
                [NSString stringWithFormat:@"Check the selection in Screen Saver. %@ %@ if needed.",step,target],true);
        }
    }];
}

void checkForUpdates();
void showPreferences() {
    NSAlert *panel = [NSAlert new];
    panel.messageText = @"Glimlow " GLIMLOW_VERSION " Settings";
    panel.informativeText = [@"Activate Glimlow as your Mac’s screen saver. You can switch back to your previous saver without uninstalling Glimlow.\n\n"
        stringByAppendingString:timerStatus()];
    for (NSString *name in @[@"Activate Glimlow",@"Configure Timer…",@"Restore Previous Saver",@"Check for Updates…",@"Close"])
        [panel addButtonWithTitle:name];
    panel.buttons.firstObject.keyEquivalent = @"";
    panel.buttons.lastObject.keyEquivalent = @"\r";
    switch ([panel runModal]-NSAlertFirstButtonReturn) {
        case 0: selectSaver(YES); break;
        case 1: openSettings(true); break;
        case 2: selectSaver(NO); break;
        case 3: checkForUpdates(); break;
    }
}

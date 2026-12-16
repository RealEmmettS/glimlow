#import <Cocoa/Cocoa.h>

static NSString *run(NSString *script) {
    NSDictionary *error=nil;
    NSAppleScript *task=[[NSAppleScript alloc] initWithSource:
        [NSString stringWithFormat:@"tell application \"System Events\"\n%@\nend tell",script]];
    NSAppleEventDescriptor *result=[task executeAndReturnError:&error];
    return error?nil:result.stringValue;
}
static NSString *current() { return run(@"return name of current screen saver"); }
static void settings(BOOL timer) {
    NSString *page=timer?@"com.apple.Lock-Screen-Settings.extension":@"com.apple.Wallpaper-Settings.extension";
    if(!timer) {
        if(@available(macOS 26,*)) page=@"com.apple.Wallpaper-Settings.extension?ScreenSaver";
        else page=@"com.apple.ScreenSaver-Settings.extension";
    }
    [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:[@"x-apple.systempreferences:" stringByAppendingString:page]]];
}
static void explain(NSString *message,BOOL timer) {
    NSAlert *a=[NSAlert new];
    a.messageText=@"Glimlow Screen Saver";
    a.informativeText=message;
    [a addButtonWithTitle:@"Open System Settings"]; [a addButtonWithTitle:@"Close"];
    if([a runModal]==NSAlertFirstButtonReturn) settings(timer);
}
static void selectSaver(BOOL enable) {
    NSUserDefaults *prefs=NSUserDefaults.standardUserDefaults;
    NSString *old=current(), *previous=[prefs stringForKey:@"previousSaver"];
    if(!enable && old && ![old isEqual:@"Glimlow"]){
        explain(@"Another screen saver is already selected. No settings were changed.",NO);return;
    }
    NSString *name=enable?@"Glimlow":previous;
    if(!old.length || !name.length || [name rangeOfCharacterFromSet:NSCharacterSet.newlineCharacterSet].location!=NSNotFound) {
        explain(enable?@"Choose Custom, then Glimlow under Screen Saver. Install the Glimlow package first if it’s missing.":@"Choose a replacement under Screen Saver. Your lock settings are unchanged.",NO);
        return;
    }
    if(enable && ![old isEqual:@"Glimlow"]) [prefs setObject:old forKey:@"previousSaver"];
    NSString *safe=[[name stringByReplacingOccurrencesOfString:@"\\" withString:@"\\\\"] stringByReplacingOccurrencesOfString:@"\"" withString:@"\\\""];
    run([NSString stringWithFormat:@"set current screen saver to screen saver named \"%@\"",safe]);
    if(![current() isEqual:name]) {
        explain(enable?@"macOS needs you to select Glimlow under Screen Saver.":@"Select your preferred screen saver in System Settings.",NO);return;
    }
    if(!enable) [prefs removeObjectForKey:@"previousSaver"];
    explain(enable?@"Glimlow is selected. Check “Start Screen Saver when inactive” in Lock Screen to choose when it starts.":@"Your previous screen saver is selected again.",enable);
}

void checkForUpdates();
void showPreferences() {
    NSAlert *panel=[NSAlert new];
    panel.messageText=@"Glimlow " GLIMLOW_VERSION " Settings";
    panel.informativeText=@"Choose Glimlow for automatic playback, set the idle time in Lock Screen, or restore your previous screen saver. This keeps Glimlow installed.";
    for(NSString *name in @[@"Use Glimlow",@"Configure Timer…",@"Restore Previous",@"Check for Updates…",@"Cancel"]) [panel addButtonWithTitle:name];
    panel.buttons.firstObject.keyEquivalent=@"";
    panel.buttons.lastObject.keyEquivalent=@"\r";
    switch([panel runModal]-NSAlertFirstButtonReturn) {
        case 0: selectSaver(YES); break;
        case 1: settings(YES); break;
        case 2: selectSaver(NO); break;
        case 3: checkForUpdates(); break;
    }
}

#import "SettingsWindow.h"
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

static NSNumber *saverDelay() {
    NSNumber *delay = CFBridgingRelease(CFPreferencesCopyValue(CFSTR("idleTime"),
        CFSTR("com.apple.screensaver"),kCFPreferencesCurrentUser,kCFPreferencesCurrentHost));
    return [delay isKindOfClass:NSNumber.class] && delay.integerValue>=0 ? delay : nil;
}

static NSString *delayLabel(NSNumber *delay) {
    if (!delay) return @"Set in System Settings";
    if (delay.integerValue == 0) return @"Never";
    NSDateComponentsFormatter *duration = [NSDateComponentsFormatter new];
    duration.unitsStyle = NSDateComponentsFormatterUnitsStyleFull;
    duration.allowedUnits = NSCalendarUnitHour|NSCalendarUnitMinute|NSCalendarUnitSecond;
    return [duration stringFromTimeInterval:delay.doubleValue];
}

static NSString *timerStatus() {
    NSNumber *delay = saverDelay();
    if (!delay) return @"Choose Configure Timer to set when the screen saver starts.";
    if (delay.integerValue == 0) return @"The timer is set to Never. Choose Configure Timer to turn on automatic playback.";
    return [NSString stringWithFormat:@"The screen saver starts after %@ of inactivity.",delayLabel(delay)];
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

@interface GLSettingsWindow : NSWindow
@end

@implementation GLSettingsWindow
- (void)cancelOperation:(id)sender { [self performClose:sender]; }
- (BOOL)performKeyEquivalent:(NSEvent *)event {
    if ((event.modifierFlags & NSEventModifierFlagDeviceIndependentFlagsMask) == NSEventModifierFlagCommand &&
        [event.charactersIgnoringModifiers isEqual:@"w"]) {
        [self performClose:nil];
        return YES;
    }
    return [super performKeyEquivalent:event];
}
@end

static NSTextField *label(NSString *text, CGFloat size, NSFontWeight weight) {
    NSTextField *field = [NSTextField labelWithString:text];
    field.font = [NSFont systemFontOfSize:size weight:weight];
    field.lineBreakMode = NSLineBreakByTruncatingTail;
    field.maximumNumberOfLines = 1;
    return field;
}

static NSStackView *textColumn(NSString *title, NSTextField *detail, CGFloat size) {
    detail.textColor = NSColor.secondaryLabelColor;
    NSStackView *copy = [NSStackView stackViewWithViews:@[label(title,size,NSFontWeightSemibold),detail]];
    copy.orientation = NSUserInterfaceLayoutOrientationVertical;
    copy.alignment = NSLayoutAttributeLeading;
    copy.spacing = 2;
    [copy setContentCompressionResistancePriority:NSLayoutPriorityDefaultLow forOrientation:NSLayoutConstraintOrientationHorizontal];
    return copy;
}

static NSStackView *row(NSView *icon, NSView *copy, NSView *button) {
    NSView *space = [NSView new];
    [space setContentHuggingPriority:1 forOrientation:NSLayoutConstraintOrientationHorizontal];
    [button setContentCompressionResistancePriority:NSLayoutPriorityRequired forOrientation:NSLayoutConstraintOrientationHorizontal];
    NSStackView *line = [NSStackView stackViewWithViews:@[icon,copy,space,button]];
    line.alignment = NSLayoutAttributeCenterY;
    line.spacing = 12;
    line.detachesHiddenViews = NO;
    return line;
}

static NSView *symbol(NSString *name, NSColor *color) {
    NSImageView *image = [NSImageView imageViewWithImage:[NSImage imageWithSystemSymbolName:name accessibilityDescription:nil]];
    image.symbolConfiguration = [NSImageSymbolConfiguration configurationWithPointSize:16 weight:NSFontWeightMedium];
    image.contentTintColor = NSColor.whiteColor;
    image.imageScaling = NSImageScaleNone;
    [image setAccessibilityElement:NO];
    NSView *tile = [NSView new];
    [tile addSubview:image];
    image.translatesAutoresizingMaskIntoConstraints = NO;
    [image.centerXAnchor constraintEqualToAnchor:tile.centerXAnchor].active = YES;
    [image.centerYAnchor constraintEqualToAnchor:tile.centerYAnchor].active = YES;
    tile.wantsLayer = YES;
    tile.layer.cornerRadius = 7;
    tile.layer.backgroundColor = color.CGColor;
    [tile.widthAnchor constraintEqualToConstant:30].active = YES;
    [tile.heightAnchor constraintEqualToAnchor:tile.widthAnchor].active = YES;
    return tile;
}

@implementation GLSettingsController {
    NSTextField *_selection, *_delay, *_previous;
    NSButton *_activate, *_restore;
    NSStackView *_selected;
}

- (instancetype)init {
    NSWindow *window = [[GLSettingsWindow alloc] initWithContentRect:NSMakeRect(0,0,464,320)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
    if (!(self = [super initWithWindow:window])) return nil;
    window.title = @"Glimlow Settings";
    window.delegate = self;
    window.restorable = NO;
    window.releasedWhenClosed = NO;
    window.collectionBehavior = NSWindowCollectionBehaviorFullScreenNone;
    window.backgroundColor = NSColor.windowBackgroundColor;

    NSImageView *icon = [NSImageView imageViewWithImage:NSApp.applicationIconImage];
    icon.imageScaling = NSImageScaleProportionallyUpOrDown;
    [icon.widthAnchor constraintEqualToConstant:58].active = YES;
    [icon.heightAnchor constraintEqualToAnchor:icon.widthAnchor].active = YES;
    NSStackView *header = row(icon,textColumn(@"Glimlow",label(@"Version " GLIMLOW_VERSION,12,NSFontWeightRegular),21),
        [NSButton buttonWithTitle:@"Check for Updates…" target:self action:@selector(update:)]);
    NSTextField *heading = label(@"Screen Saver",13,NSFontWeightSemibold);
    _activate = [NSButton buttonWithTitle:@"Activate Glimlow" target:self action:@selector(activate:)];
    _activate.bezelColor = NSColor.controlAccentColor;
    NSButton *timer = [NSButton buttonWithTitle:@"Configure Timer…" target:self action:@selector(timer:)];
    _restore = [NSButton buttonWithTitle:@"Restore Previous Saver" target:self action:@selector(restore:)];
    _selection = label(@"Use Glimlow when idle",12,NSFontWeightRegular);
    NSImageView *check = [NSImageView imageViewWithImage:[NSImage imageWithSystemSymbolName:@"checkmark.circle.fill" accessibilityDescription:nil]];
    check.contentTintColor = NSColor.systemGreenColor;
    _selected = [NSStackView stackViewWithViews:@[check,label(@"Selected",13,NSFontWeightMedium)]];
    _selected.spacing = 5;
    _selected.hidden = YES;
    NSStackView *choice = [NSStackView stackViewWithViews:@[_activate,_selected]];
    choice.alignment = NSLayoutAttributeCenterY;
    // Keep the action column aligned even when the restore title changes.
    CGFloat actionWidth = MAX(168,ceil(_restore.intrinsicContentSize.width));
    for (NSButton *button in @[_activate,timer,_restore])
        [button.widthAnchor constraintEqualToConstant:actionWidth].active = YES;
    _delay = label(@"",12,NSFontWeightRegular);
    _previous = label(@"",12,NSFontWeightRegular);

    NSArray<NSStackView *> *lines = @[
        row(symbol(@"display",NSColor.systemBlueColor),
            textColumn(@"Default screen saver",_selection,13),choice),
        row(symbol(@"timer",NSColor.systemIndigoColor),textColumn(@"Start after",_delay,13),timer),
        row(symbol(@"arrow.uturn.backward",NSColor.systemOrangeColor),textColumn(@"Previous saver",_previous,13),_restore)
    ];
    NSBox *group = [NSBox new];
    group.boxType = NSBoxCustom;
    group.titlePosition = NSNoTitle;
    group.borderWidth = 1;
    group.cornerRadius = 14;
    group.fillColor = NSColor.controlBackgroundColor;
    group.borderColor = [NSColor.labelColor colorWithAlphaComponent:0.09];
    group.contentViewMargins = NSZeroSize;
    NSView *body = group.contentView;
    NSLayoutYAxisAnchor *top = body.topAnchor;
    for (NSStackView *line in lines) {
        if (line != lines.firstObject) {
            NSBox *rule = [NSBox new];
            rule.boxType = NSBoxSeparator;
            rule.translatesAutoresizingMaskIntoConstraints = NO;
            [body addSubview:rule];
            [NSLayoutConstraint activateConstraints:@[
                [rule.topAnchor constraintEqualToAnchor:top],
                [rule.leadingAnchor constraintEqualToAnchor:body.leadingAnchor constant:56],
                [rule.trailingAnchor constraintEqualToAnchor:body.trailingAnchor constant:-14]
            ]];
            top = rule.bottomAnchor;
        }
        line.translatesAutoresizingMaskIntoConstraints = NO;
        [body addSubview:line];
        [NSLayoutConstraint activateConstraints:@[
            [line.topAnchor constraintEqualToAnchor:top],
            [line.leadingAnchor constraintEqualToAnchor:body.leadingAnchor constant:14],
            [line.trailingAnchor constraintEqualToAnchor:body.trailingAnchor constant:-14],
            [line.heightAnchor constraintEqualToConstant:62]
        ]];
        top = line.bottomAnchor;
    }
    [top constraintEqualToAnchor:body.bottomAnchor].active = YES;
    NSView *view = window.contentView;
    for (NSView *section in @[header,heading,group]) {
        section.translatesAutoresizingMaskIntoConstraints = NO;
        [view addSubview:section];
        [section.leadingAnchor constraintEqualToAnchor:view.leadingAnchor constant:22].active = YES;
        [section.trailingAnchor constraintEqualToAnchor:view.trailingAnchor constant:-22].active = YES;
    }
    [NSLayoutConstraint activateConstraints:@[
        [header.topAnchor constraintEqualToAnchor:view.topAnchor constant:16],
        [heading.topAnchor constraintEqualToAnchor:header.bottomAnchor constant:18],
        [group.topAnchor constraintEqualToAnchor:heading.bottomAnchor constant:8],
        [group.bottomAnchor constraintEqualToAnchor:view.bottomAnchor constant:-22],
        [view.widthAnchor constraintEqualToConstant:464]
    ]];
    [self refresh];
    [window setContentSize:view.fittingSize];
    return self;
}

- (void)refresh {
    [self displayPrevious:[NSUserDefaults.standardUserDefaults stringForKey:@"previousSaver"] delay:saverDelay()];
}

- (void)displaySelection:(NSString *)name {
    BOOL selected = [name isEqual:@"Glimlow"];
    _selection.stringValue = name.length ? name : @"Use Glimlow when idle";
    _selection.toolTip = name;
    _activate.hidden = selected;
    _selected.hidden = !selected;
}

- (void)displayPrevious:(NSString *)name delay:(NSNumber *)seconds {
    _delay.stringValue = delayLabel(seconds);
    _delay.toolTip = _delay.stringValue;
    BOOL saved = name.length && ![name isEqual:@"Glimlow"];
    _previous.stringValue = saved ? name : @"No saved selection";
    _previous.toolTip = saved ? name : nil;
    _restore.action = saved ? @selector(restore:) : @selector(choose:);
    _restore.title = saved ? @"Restore Previous Saver" : @"Choose Saver…";
    _restore.toolTip = saved ? @"Switch back without uninstalling Glimlow." : @"Choose another screen saver in System Settings.";
}

- (void)windowDidBecomeKey:(NSNotification *)note {
    [self refresh];
    // Display the current choice only when System Events is already authorized.
    // Never put up a permission prompt just for opening Settings.
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
        NSAppleEventDescriptor *target = [NSAppleEventDescriptor descriptorWithBundleIdentifier:@"com.apple.systemevents"];
        BOOL allowed = AEDeterminePermissionToAutomateTarget(target.aeDesc,typeWildCard,typeWildCard,false) == noErr;
        dispatch_async(dispatch_get_main_queue(), ^{
            if (!self.window.isKeyWindow || self.window.attachedSheet) return;
            [self displaySelection:allowed ? currentSaver() : nil];
        });
    });
}
- (void)activate:(id)sender { selectSaver(YES); }
- (void)timer:(id)sender { openSettings(true); }
- (void)restore:(id)sender { selectSaver(NO); }
- (void)choose:(id)sender { openSettings(false); }
- (void)update:(id)sender { checkForUpdates(); }
@end

void showPreferences() {
    static GLSettingsController *controller;
    if (!controller) controller = [GLSettingsController new];
    NSWindow *window = controller.window;
    if (!window.isVisible) {
        NSWindow *parent = NSApp.mainWindow;
        if (parent) {
            NSRect frame = window.frame;
            frame.origin = NSMakePoint(round(NSMidX(parent.frame)-NSWidth(frame)/2), round(NSMidY(parent.frame)-NSHeight(frame)/2));
            [window setFrame:[window constrainFrameRect:frame toScreen:parent.screen] display:NO];
        } else [window center];
    }
    [controller showWindow:nil];
}

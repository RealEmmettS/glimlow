#import "SettingsWindow.h"
#import "ScreenSaverSettings.h"
#import "PreferredStyle.h"
#include "gallery.h"
#include "gallery_controls.h"
#include "system_audio.h"
#include <bit>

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

// Use a real button for focus, keyboard actions and accessibility. The artwork
// stays in the app binary so the gallery works without network access.
@interface GLStyleButton : NSButton
@property BOOL editingRotation;
@end
@implementation GLStyleButton
- (instancetype)initWithIndex:(int)i target:(id)target {
    if (!(self=[super initWithFrame:NSZeroRect])) return nil;
    self.title = @(sf::names[i].data());
    self.tag = i+1;
    self.target = target;
    self.action = @selector(change:);
    self.bordered = NO;
    [self setButtonType:NSButtonTypePushOnPushOff];
    self.focusRingType = NSFocusRingTypeExterior;
    [self setAccessibilityRole:NSAccessibilityRadioButtonRole];
    [self setAccessibilityLabel:self.title];
    using namespace sf::gallery;
    NSBitmapImageRep *rep=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil
        pixelsWide:width pixelsHigh:height bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO isPlanar:NO
        colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:width*3 bitsPerPixel:24];
    memcpy(rep.bitmapData,rgb[i],sizeof rgb[i]);
    NSImage *image=[[NSImage alloc] initWithSize:NSMakeSize(width,height)];
    [image addRepresentation:rep];
    self.image=image;
    self.imagePosition=NSImageAbove;
    return self;
}
- (NSSize)intrinsicContentSize { return NSMakeSize(124,78); }
- (void)drawRect:(NSRect)dirty {
    BOOL chosen=self.state==NSControlStateValueOn;
    NSColor *accent=NSColor.controlAccentColor;
    NSRect frame=NSMakeRect(2,2,self.bounds.size.width-4,54);
    NSBezierPath *outline=[NSBezierPath bezierPathWithRoundedRect:frame xRadius:7 yRadius:7];
    [NSGraphicsContext saveGraphicsState];
    [outline addClip];
    [self.image drawInRect:frame fromRect:NSZeroRect operation:NSCompositingOperationSourceOver
        fraction:self.highlighted?.72:1 respectFlipped:YES hints:nil];
    [NSGraphicsContext restoreGraphicsState];
    if(self.editingRotation && !chosen) {
        NSBezierPath *empty=[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(NSMaxX(frame)-22,6,18,18) xRadius:4 yRadius:4];
        [[NSColor.blackColor colorWithAlphaComponent:.65] setFill]; [empty fill];
        [NSColor.whiteColor setStroke]; [empty stroke];
    }
    if(chosen) {
        [accent setStroke];
        outline.lineWidth=3;
        [outline stroke];
        NSRect marker=NSMakeRect(NSMaxX(frame)-22,6,18,18);
        NSBezierPath *circle=self.editingRotation ? [NSBezierPath bezierPathWithRoundedRect:marker xRadius:4 yRadius:4]
            : [NSBezierPath bezierPathWithOvalInRect:marker];
        [accent setFill]; [circle fill]; [NSColor.whiteColor setStroke]; [circle stroke];
        NSBezierPath *check=[NSBezierPath bezierPath];
        [check moveToPoint:NSMakePoint(NSMinX(marker)+4,15)];
        [check lineToPoint:NSMakePoint(NSMinX(marker)+8,19)];
        [check lineToPoint:NSMakePoint(NSMinX(marker)+14,11)];
        check.lineWidth=2; [check stroke];
    }
    NSDictionary *attrs=@{NSFontAttributeName:[NSFont systemFontOfSize:12 weight:chosen?NSFontWeightBold:NSFontWeightMedium],
        NSForegroundColorAttributeName:chosen?NSColor.controlAccentColor:NSColor.labelColor};
    [self.title drawAtPoint:NSMakePoint(round((NSWidth(self.bounds)-[self.title sizeWithAttributes:attrs].width)/2),60)
        withAttributes:attrs];
}
@end

@interface GLGallery : NSBox
@property(copy) void (^turn)(int);
@end
@implementation GLGallery {
    sf::GalleryScroll _scroll;
}
- (void)scrollWheel:(NSEvent *)event {
    if(event.momentumPhase!=NSEventPhaseNone) return;
    if(event.phase&(NSEventPhaseBegan|NSEventPhaseCancelled)) _scroll.reset();
    if(event.phase&NSEventPhaseCancelled) return;
    // AppKit reports content movement, including the user's natural scroll preference.
    double unit=event.hasPreciseScrollingDeltas ? 1 : sf::GalleryScroll::threshold;
    int step=_scroll.move(-event.scrollingDeltaX*unit,event.scrollingDeltaY*unit,
                          event.timestamp,event.phase!=NSEventPhaseNone);
    if(step) self.turn(step);
    if(!_scroll.horizontal()) [super scrollWheel:event];
    if(event.phase&NSEventPhaseEnded) _scroll.reset();
}
@end

static NSBox *settingsGroup(NSBox *group) {
    group.boxType = NSBoxCustom;
    group.titlePosition = NSNoTitle;
    group.borderWidth = 1;
    group.cornerRadius = 14;
    group.fillColor = NSColor.controlBackgroundColor;
    group.borderColor = [NSColor.labelColor colorWithAlphaComponent:0.09];
    group.contentViewMargins = NSZeroSize;
    return group;
}

@implementation GLSettingsController {
    NSString *_styleFile;
    NSPopUpButton *_color, *_order, *_audio;
    NSTextField *_audioStatus, *_galleryTitle, *_pageNumber, *_hint;
    NSTimer *_audioTimer;
    NSButton *_automatic, *_all, *_edit;
    NSArray<NSStackView *> *_tileRows;
    int _page;
    BOOL _editing;
    NSSlider *_chaos;
    NSTextField *_amount;
    NSTextField *_playing;
    NSArray<GLStyleButton *> *_styles;
    NSTextField *_selection, *_delay, *_previous;
    NSButton *_activate, *_restore;
    NSStackView *_selected;
}

- (void)displayPlaying:(sf::Art)style {
    _playing.stringValue=[NSString stringWithFormat:@"Playing now · %s",sf::styleName(style).data()];
}
- (void)displayAudio {
    BOOL available=self.playStyle!=nil;
    _audio.enabled=available;
    auto mode=available?sf::systemAudio.selected():sf::AudioMode::Off;
    if(_audio.indexOfSelectedItem!=(int)mode) [_audio selectItemAtIndex:(int)mode];
    _audioStatus.stringValue=!available ? @"Desktop app only" :
        sf::systemAudio.failed() ? @"Denied or unavailable" :
        sf::systemAudio.starting() ? @"Starting…" : @"";
    if(mode==sf::AudioMode::Off || !self.window.isVisible) {
        [_audioTimer invalidate];
        _audioTimer=nil;
    } else if(!_audioTimer) {
        __weak GLSettingsController *owner=self;
        _audioTimer=[NSTimer scheduledTimerWithTimeInterval:.5 repeats:YES block:^(NSTimer *timer){
            if(!owner) [timer invalidate];
            else [owner displayAudio];
        }];
    }
}
- (void)windowWillClose:(NSNotification *)note {
    [_audioTimer invalidate];
    _audioTimer=nil;
}
- (void)displayGallery:(sf::Preferences)p {
    _automatic.state=p.style==sf::Art::Evolve?NSControlStateValueOn:NSControlStateValueOff;
    _automatic.hidden=_editing;
    _all.hidden=!_editing;
    _edit.title=_editing?@"Done":@"Edit rotation";
    _galleryTitle.stringValue=_editing?[NSString stringWithFormat:@"Included · %d of %d",std::popcount(p.enabled),sf::count]
        :p.style==sf::Art::Evolve?@"Preferred style":[NSString stringWithFormat:@"Preferred style · %s",sf::styleName(p.style).data()];
    [_order selectItemAtIndex:p.shuffle?1:0];
    for(GLStyleButton *button in _styles) {
        unsigned bit=1u<<(button.tag-1);
        BOOL selected=_editing ? (p.enabled & bit)!=0 : sf::styleAt((int)button.tag)==p.style;
        button.editingRotation=_editing;
        button.enabled=!_editing || p.enabled!=bit;
        button.toolTip=!button.enabled?@"Keep at least one style in Automatic.":nil;
        button.state=selected?NSControlStateValueOn:NSControlStateValueOff;
        [button setAccessibilityRole:_editing?NSAccessibilityCheckBoxRole:NSAccessibilityRadioButtonRole];
        [button setAccessibilityLabel:_editing?[NSString stringWithFormat:@"Include %@ in Automatic",button.title]:button.title];
        [button setAccessibilityValue:@(selected)];
        button.needsDisplay=YES;
    }
    constexpr int pages=(sf::count+5)/6;
    _pageNumber.stringValue=[NSString stringWithFormat:@"%d / %d",_page+1,pages];
    for(int i=0;i<(int)_tileRows.count;i++) _tileRows[i].hidden=i/2!=_page;
    _hint.hidden=_page!=pages-1;
    _hint.stringValue=_editing?@"Sequential and Shuffle share this list. Keep at least one style."
        :@"A favorite pauses rotation. Choose Automatic to resume.";
}
- (void)turnPage:(int)step {
    constexpr int pages=(sf::count+5)/6;
    _page=(_page+step+pages)%pages;
    [self displayGallery:gl::favorite(_styleFile)];
}
- (void)browse:(NSButton *)sender { [self turnPage:(int)sender.tag]; }
- (void)preview:(id)sender {
    if(self.previewStyle) self.previewStyle(self.window,sf::previewChoice(gl::favorite(_styleFile),_editing));
}
- (void)editRotation:(id)sender {
    _editing=!_editing;
    auto p=gl::favorite(_styleFile);
    if(!_editing && p.style!=sf::Art::Evolve) _page=int(p.style)/6;
    [self displayGallery:p];
}
- (void)displayPreferences:(sf::Preferences)p {
    [self displayGallery:p];
    [_color selectItemAtIndex:p.color];
    _chaos.integerValue=p.chaos;
    _amount.stringValue=[NSString stringWithFormat:@"%d",p.chaos];
}
- (void)change:(id)sender {
    auto choice=gl::favorite(_styleFile);
    sf::Setting setting=sf::Setting::Style;
    if(sender==_audio) {
        if(self.playStyle) {
            choice.audio=sf::AudioMode(_audio.indexOfSelectedItem);
            self.playStyle(choice,sf::Setting::Audio);
        }
        [self displayAudio];
        return;
    } else if(sender==_order) {
        setting=sf::Setting::Rotation;
        choice.shuffle=_order.indexOfSelectedItem==1;
    } else if(sender==_all || (_editing && [sender isKindOfClass:GLStyleButton.class])) {
        setting=sf::Setting::Rotation;
        auto enabled=sender==_all?sf::allStyles:choice.enabled^(1u<<([sender tag]-1));
        if(!enabled || enabled==choice.enabled) { [self displayGallery:choice]; return; }
        choice.enabled=enabled;
    } else if(sender==_color) {
        setting=sf::Setting::Color;
        choice.color=(int)_color.indexOfSelectedItem;
    } else if(sender==_chaos) {
        setting=sf::Setting::Chaos;
        int level=sf::snapChaos(_chaos.doubleValue);
        _chaos.integerValue=level;
        if(level==choice.chaos) return;
        choice.chaos=level;
    } else choice.style=sf::styleAt((int)[sender tag]);
    if(!gl::saveFavorite(_styleFile,choice)) {
        [self displayPreferences:gl::favorite(_styleFile)];
        message(@"Couldn’t save your preferences",@"Check access to Glimlow’s Application Support folder and try again.");
        return;
    }
    if(setting==sf::Setting::Chaos) _amount.stringValue=[NSString stringWithFormat:@"%d",choice.chaos];
    else [self displayPreferences:choice];
    if(setting==sf::Setting::Style) [self displayPlaying:choice.style];
    if(self.playStyle) self.playStyle(choice,setting);
}
- (NSStackView *)appearanceControls {
    _color=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
    for(const auto& palette:sf::palettes) {
        [_color addItemWithTitle:@(palette.name)];
        if(_color.numberOfItems==1) continue;
        NSColor *swatch=[NSColor colorWithHue:palette.hue/360. saturation:.8 brightness:.93 alpha:1];
        _color.lastItem.image=[NSImage imageWithSize:NSMakeSize(14,14) flipped:NO drawingHandler:^BOOL(NSRect rect){
            [swatch setFill]; [[NSBezierPath bezierPathWithOvalInRect:NSInsetRect(rect,1,1)] fill];return YES;
        }];
    }
    _color.target=self;_color.action=@selector(change:);
    [_color setAccessibilityLabel:@"Color Preferences"];
    _color.toolTip=@"Center the palette on a color or use each style’s original colors.";
    [_color.widthAnchor constraintEqualToConstant:168].active=YES;
    NSView *space=[NSView new];
    [space setContentHuggingPriority:1 forOrientation:NSLayoutConstraintOrientationHorizontal];
    NSStackView *color=[NSStackView stackViewWithViews:@[label(@"Color Preferences",13,NSFontWeightSemibold),space,_color]];
    color.alignment=NSLayoutAttributeCenterY;
    _chaos=[NSSlider sliderWithValue:50 minValue:0 maxValue:100 target:self action:@selector(change:)];
    _chaos.continuous=YES;
    _chaos.numberOfTickMarks=100/sf::chaosStep+1;
    _chaos.allowsTickMarkValuesOnly=YES;
    _chaos.altIncrementValue=sf::chaosStep;
    [_chaos setAccessibilityLabel:@"Chaos"];
    _chaos.toolTip=@"Change motion and pattern complexity. 50 is the original motion.";
    _amount=label(@"50",12,NSFontWeightMedium);
    _amount.font=[NSFont monospacedDigitSystemFontOfSize:12 weight:NSFontWeightRegular];
    [_amount.widthAnchor constraintEqualToConstant:27].active=YES;
    [_chaos setContentHuggingPriority:1 forOrientation:NSLayoutConstraintOrientationHorizontal];
    NSStackView *motion=[NSStackView stackViewWithViews:@[label(@"Chaos",13,NSFontWeightSemibold),_amount,
        label(@"Calm",11,NSFontWeightRegular),_chaos,label(@"Wild",11,NSFontWeightRegular)]];
    motion.alignment=NSLayoutAttributeCenterY;
    _audio=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
    [_audio addItemsWithTitles:@[@"Off",@"Ambient",@"Visualizer"]];
    _audio.target=self;_audio.action=@selector(change:);
    [_audio setAccessibilityLabel:@"System audio"];
    [_audio.widthAnchor constraintEqualToConstant:168].active=YES;
    _audioStatus=label(@"",11,NSFontWeightRegular);
    _audioStatus.textColor=NSColor.secondaryLabelColor;
    [_audioStatus setContentHuggingPriority:1 forOrientation:NSLayoutConstraintOrientationHorizontal];
    NSStackView *sound=[NSStackView stackViewWithViews:@[label(@"System audio",13,NSFontWeightSemibold),_audioStatus,_audio]];
    sound.alignment=NSLayoutAttributeCenterY;
    NSTextField *notice=label(@"Processed locally this session, including calls and alerts. No microphone.",12,NSFontWeightRegular);
    notice.textColor=NSColor.secondaryLabelColor;
    NSStackView *controls=[NSStackView stackViewWithViews:@[color,motion,sound,notice]];
    controls.orientation=NSUserInterfaceLayoutOrientationVertical;
    controls.alignment=NSLayoutAttributeLeading;
    controls.spacing=4;
    for(NSView *line in controls.arrangedSubviews) [line.widthAnchor constraintEqualToAnchor:controls.widthAnchor].active=YES;
    return controls;
}
- (NSBox *)gallery {
    GLGallery *group=[GLGallery new];
    settingsGroup(group);
    __weak GLSettingsController *owner=self;
    group.turn=^(int step){ [owner turnPage:step]; };
    NSView *body=group.contentView;
    _automatic=[NSButton radioButtonWithTitle:@"Automatic" target:self action:@selector(change:)];
    _automatic.tag=0;
    _all=[NSButton buttonWithTitle:@"Include all" target:self action:@selector(change:)];
    _all.hidden=YES;
    NSStackView *action=[NSStackView stackViewWithViews:@[_automatic,_all]];
    _order=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
    [_order addItemsWithTitles:@[@"Sequential",@"Shuffle"]];
    [_order setAccessibilityLabel:@"Automatic order"];
    _order.target=self;_order.action=@selector(change:);
    _edit=[NSButton buttonWithTitle:@"Edit rotation" target:self action:@selector(editRotation:)];
    [_edit.widthAnchor constraintEqualToConstant:116].active=YES;
    NSView *space=[NSView new];
    [space setContentHuggingPriority:1 forOrientation:NSLayoutConstraintOrientationHorizontal];
    NSStackView *line=[NSStackView stackViewWithViews:@[action,space,_order,_edit]];
    line.alignment=NSLayoutAttributeCenterY;
    NSBox *rule=[NSBox new]; rule.boxType=NSBoxSeparator;
    NSMutableArray *buttons=[NSMutableArray array],*tileRows=[NSMutableArray array];
    for(int i=0;i<sf::count;i++) [buttons addObject:[[GLStyleButton alloc] initWithIndex:i target:self]];
    _styles=buttons;
    NSStackView *rows=[NSStackView stackViewWithViews:@[line,rule]];
    rows.orientation=NSUserInterfaceLayoutOrientationVertical;
    rows.alignment=NSLayoutAttributeLeading;
    rows.spacing=5;
    for(int i=0;i<sf::count;i+=3){
        NSStackView *tiles=[NSStackView stackViewWithViews:[buttons subarrayWithRange:NSMakeRange(i,3)]];
        tiles.spacing=6;
        tiles.distribution=NSStackViewDistributionFillEqually;
        [rows addArrangedSubview:tiles];
        [tileRows addObject:tiles];
        [tiles.heightAnchor constraintEqualToConstant:78].active=YES;
    }
    _tileRows=tileRows;
    _hint=label(@"",12,NSFontWeightRegular);
    _hint.textColor=NSColor.secondaryLabelColor;
    _hint.alignment=NSTextAlignmentCenter;
    [rows addArrangedSubview:_hint];
    [rows setCustomSpacing:29 afterView:tileRows.lastObject];
    // Reserve two rows on the last page as well, so browsing never moves the controls.
    [rows.heightAnchor constraintEqualToConstant:196].active=YES;
    rows.distribution=NSStackViewDistributionGravityAreas;

    [body addSubview:rows];
    rows.translatesAutoresizingMaskIntoConstraints=NO;
    for(NSView *line in rows.arrangedSubviews) [line.widthAnchor constraintEqualToAnchor:rows.widthAnchor].active=YES;
    [NSLayoutConstraint activateConstraints:@[
        [rows.topAnchor constraintEqualToAnchor:body.topAnchor constant:9],
        [rows.bottomAnchor constraintEqualToAnchor:body.bottomAnchor constant:-8],
        [rows.leadingAnchor constraintEqualToAnchor:body.leadingAnchor constant:12],
        [rows.trailingAnchor constraintEqualToAnchor:body.trailingAnchor constant:-12]
    ]];
    return group;
}

- (instancetype)init { return [self initWithStyleFile:gl::styleFile()]; }
- (instancetype)initWithStyleFile:(NSString *)path {
    NSWindow *window = [[GLSettingsWindow alloc] initWithContentRect:NSMakeRect(0,0,464,320)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
    if (!(self = [super initWithWindow:window])) return nil;
    _styleFile=path;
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
    NSButton *preview=[NSButton buttonWithTitle:@"Preview" target:self action:@selector(preview:)];
    preview.toolTip=@"Preview full screen. Click or press Escape to return.";
    NSButton *update=[NSButton buttonWithTitle:@"Check for Updates…" target:self action:@selector(update:)];
    NSStackView *actions=[NSStackView stackViewWithViews:@[preview,update]];
    actions.spacing=8;
    NSStackView *header = row(icon,textColumn(@"Glimlow",label(@"Version " GLIMLOW_VERSION,12,NSFontWeightRegular),21),actions);
    _playing=label(@"",12,NSFontWeightRegular);
    _playing.textColor=NSColor.secondaryLabelColor;
    _playing.alignment=NSTextAlignmentRight;
    [_playing.widthAnchor constraintEqualToConstant:140].active=YES;
    [self displayPlaying:gl::favorite(path).style];
    NSView *space=[NSView new];
    [space setContentHuggingPriority:1 forOrientation:NSLayoutConstraintOrientationHorizontal];
    _galleryTitle=label(@"Preferred style",13,NSFontWeightSemibold);
    _pageNumber=label(@"",12,NSFontWeightMedium);
    auto arrow=^(NSString *title,NSString *icon,int direction){
        NSButton *button=[NSButton buttonWithImage:[NSImage imageWithSystemSymbolName:icon accessibilityDescription:title]
            target:self action:@selector(browse:)];
        button.tag=direction;
        button.toolTip=title;
        [button setAccessibilityLabel:title];
        button.controlSize=NSControlSizeSmall;
        return button;
    };
    NSStackView *styles=[NSStackView stackViewWithViews:@[_galleryTitle,space,
        arrow(@"Previous styles",@"chevron.left",-1),_pageNumber,arrow(@"Next styles",@"chevron.right",1),_playing]];
    styles.alignment=NSLayoutAttributeCenterY;
    NSBox *gallery=[self gallery];
    NSStackView *controls=[self appearanceControls];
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
    NSBox *group = settingsGroup([NSBox new]);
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
            [line.heightAnchor constraintEqualToConstant:56]
        ]];
        top = line.bottomAnchor;
    }
    [top constraintEqualToAnchor:body.bottomAnchor].active = YES;
    NSView *view = window.contentView;
    for (NSView *section in @[header,styles,gallery,controls,heading,group]) {
        section.translatesAutoresizingMaskIntoConstraints = NO;
        [view addSubview:section];
        [section.leadingAnchor constraintEqualToAnchor:view.leadingAnchor constant:22].active = YES;
        [section.trailingAnchor constraintEqualToAnchor:view.trailingAnchor constant:-22].active = YES;
    }
    [NSLayoutConstraint activateConstraints:@[
        [header.topAnchor constraintEqualToAnchor:view.topAnchor constant:12],
        [styles.topAnchor constraintEqualToAnchor:header.bottomAnchor constant:8],
        [gallery.topAnchor constraintEqualToAnchor:styles.bottomAnchor constant:7],
        [controls.topAnchor constraintEqualToAnchor:gallery.bottomAnchor constant:11],
        [heading.topAnchor constraintEqualToAnchor:controls.bottomAnchor constant:12],
        [group.topAnchor constraintEqualToAnchor:heading.bottomAnchor constant:8],
        [group.bottomAnchor constraintEqualToAnchor:view.bottomAnchor constant:-15],
        [view.widthAnchor constraintEqualToConstant:464]
    ]];
    [self prepareToShow];
    [window setContentSize:view.fittingSize];
    return self;
}

- (void)prepareToShow {
    auto style=gl::favorite(_styleFile).style;
    _page=style==sf::Art::Evolve?0:int(style)/6;
    _editing=NO;
    [self refresh];
}
- (void)refresh {
    auto p=gl::favorite(_styleFile);
    [self displayPreferences:p];
    [self displayAudio];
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

static GLSettingsController *controller;
void updatePlayingStyle(sf::Art playing) {
    [controller displayPlaying:playing];
}
void showPreferences(sf::Art playing, GLStyleAction play, GLPreviewAction preview) {
    if (!controller) controller = [GLSettingsController new];
    controller.playStyle=play;
    controller.previewStyle=preview;
    updatePlayingStyle(playing);
    NSWindow *window = controller.window;
    if (!window.isVisible) {
        [controller prepareToShow];
        NSWindow *parent = NSApp.mainWindow;
        if (parent) {
            NSRect frame = window.frame;
            frame.origin = NSMakePoint(round(NSMidX(parent.frame)-NSWidth(frame)/2), round(NSMidY(parent.frame)-NSHeight(frame)/2));
            [window setFrame:[window constrainFrameRect:frame toScreen:parent.screen] display:NO];
        } else [window center];
    }
    [controller showWindow:nil];
}

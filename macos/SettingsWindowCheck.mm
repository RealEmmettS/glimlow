#import "SettingsWindow.h"
#include <cassert>
#include "system_audio.h"
#import "PreferredStyle.h"

// Link the actual settings window without starting an update or touching system settings.
void checkForUpdates() { abort(); }
static std::shared_ptr<sf::AudioFeed> feed;
std::unique_ptr<sf::AudioStream> sf::captureOutput(std::shared_ptr<sf::AudioFeed> source) {
    feed=source;
    return std::make_unique<sf::AudioStream>();
}

static NSButton *button(NSView *view, NSString *title) {
    if (view.hidden) return nil;
    if ([view isKindOfClass:NSButton.class] && ([((NSButton *)view).title isEqual:title] || [view.accessibilityLabel isEqual:title])) return (NSButton *)view;
    for (NSView *child in view.subviews)
        if (NSButton *match = button(child,title)) return match;
    return nil;
}

static NSControl *findControl(NSView *view,Class cls,NSString *name=nil) {
    if ([view isKindOfClass:cls] && (!name || [view.accessibilityLabel isEqual:name])) return (NSControl*)view;
    for (NSView *child in view.subviews)
        if (NSControl *match=findControl(child,cls,name)) return match;
    return nil;
}

static NSRect bounds(NSView *body, NSString *title) {
    NSButton *control = button(body,title);
    assert(control && control.action && control.target);
    NSRect frame = [control convertRect:control.bounds toView:body];
    assert(NSContainsRect(body.bounds,frame));
    assert(frame.size.width >= control.intrinsicContentSize.width-1);
    return frame;
}

static void scroll(NSButton *tile,int dx,int dy,bool momentum=false) {
    assert(tile);
    auto wheel=CGEventCreateScrollWheelEvent(nullptr,kCGScrollEventUnitPixel,2,dy,dx);
    CGEventSetIntegerValueField(wheel,momentum?kCGScrollWheelEventMomentumPhase:kCGScrollWheelEventScrollPhase,
                               momentum?1:kCGScrollPhaseBegan);
    [tile scrollWheel:[NSEvent eventWithCGEvent:wheel]];
    CFRelease(wheel);
}

static void capture(NSView *body,NSString *name) {
    if(!getenv("GLIMLOW_CAPTURE_SETTINGS"))return;
    [body layoutSubtreeIfNeeded];
    NSBitmapImageRep *rep=[body bitmapImageRepForCachingDisplayInRect:body.bounds];
    [body cacheDisplayInRect:body.bounds toBitmapImageRep:rep];
    [body.effectiveAppearance performAsCurrentDrawingAppearance:^{
        [NSGraphicsContext saveGraphicsState];
        NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithBitmapImageRep:rep];
        [NSColor.windowBackgroundColor setFill];
        NSRectFillUsingOperation(NSMakeRect(0,0,rep.pixelsWide,rep.pixelsHigh),NSCompositingOperationDestinationOver);
        [NSGraphicsContext restoreGraphicsState];
    }];
    NSData *png=[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    assert([png writeToFile:[name stringByAppendingPathExtension:@"png"] atomically:YES]);
}
static void selectItem(NSPopUpButton *menu,NSString *title) {
    assert(menu.enabled && [menu itemWithTitle:title]);
    [menu selectItemWithTitle:title];
    [menu sendAction:menu.action to:menu.target];
}

int main() {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSString *root=[@(__FILE__).stringByDeletingLastPathComponent stringByDeletingLastPathComponent];
        NSImage *icon=[[NSImage alloc] initWithContentsOfFile:[root stringByAppendingPathComponent:@"docs/icon-mac.png"]];
        if(icon) NSApp.applicationIconImage=icon;
        NSString *folder=[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
        NSString *path=[folder stringByAppendingPathComponent:@"preferred-style"];
        GLSettingsController *controller = [[GLSettingsController alloc] initWithStyleFile:path];
        __block sf::Art playing=sf::Art::Evolve;
        __block int changes=0;
        __block sf::Setting last=sf::Setting::Style;
        GLStyleAction callback=^(sf::Preferences p,sf::Setting setting){
            changes++;
            last=setting;
            if(setting==sf::Setting::Style) playing=p.style;
            if(setting==sf::Setting::Audio) sf::systemAudio.select(p.audio);
            else assert(p.audio==sf::AudioMode::Off);
        };
        NSWindow *window = controller.window;
        NSView *body = window.contentView;
        auto audio=(NSPopUpButton*)findControl(body,NSPopUpButton.class,@"System audio");
        auto order=(NSPopUpButton*)findControl(body,NSPopUpButton.class,@"Automatic order");
        assert(audio && !audio.enabled && audio.numberOfItems==3);
        controller.playStyle=callback;
        __block int previews=0;
        __block sf::Preferences previewed;
        controller.previewStyle=^(NSWindow *owner,sf::Preferences choice) {
            assert(owner==window);
            ++previews;
            previewed=choice;
        };
        [controller prepareToShow];
        assert(audio.enabled && audio.indexOfSelectedItem==0 && order.numberOfItems==2 && order.indexOfSelectedItem==0);
        assert(!changes && !feed && ![NSFileManager.defaultManager fileExistsAtPath:path]);
        assert(window.styleMask & NSWindowStyleMaskClosable);
        NSLog(@"Settings frame %@",NSStringFromRect(window.frame));
        assert(window.frame.size.width <= 500 && window.frame.size.height <= 680);
        assert(button(body,@"Automatic").state==NSControlStateValueOn);
        scroll(button(body,@"Silk"),-2,60);
        scroll(button(body,@"Silk"),-60,0);
        scroll(button(body,@"Aurora"),-80,0,true);
        scroll(button(body,@"Aurora"),60,0);
        assert(button(body,@"Silk") && !changes && ![NSFileManager.defaultManager fileExistsAtPath:path]);
        for(int i=0;i<sf::count;i++) {
            if(i && i%6==0) [button(body,@"Next styles") performClick:nil];
            [body layoutSubtreeIfNeeded];
            NSButton *tile=button(body,@(sf::names[i].data()));
            assert(tile && tile.image && tile.accessibilityLabel.length);
            [tile performClick:nil];
            assert(tile.state==NSControlStateValueOn && gl::favorite(path).style==sf::Art(i) && playing==sf::Art(i));
            assert(button(body,@"Automatic").state==NSControlStateValueOff);
        }
        [controller prepareToShow];
        assert(button(body,@"Chime").state==NSControlStateValueOn && !button(body,@"Silk"));
        capture(body,@"LastPage");
        selectItem(order,@"Shuffle");
        assert(last==sf::Setting::Rotation && gl::favorite(path).shuffle && playing==sf::Art::Chime);
        [button(body,@"Edit rotation") performClick:nil];
        [button(body,@"Next styles") performClick:nil];
        for(int i=0;i<sf::count-1;i++) {
            if(i && i%6==0) [button(body,@"Next styles") performClick:nil];
            NSButton *tile=button(body,@(sf::names[i].data()));
            assert(tile && tile.state==NSControlStateValueOn);
            [tile performClick:nil];
            assert(last==sf::Setting::Rotation && gl::favorite(path).enabled==(sf::allStyles<< (i+1) & sf::allStyles));
        }
        assert(!button(body,@"Chime").enabled && gl::favorite(path).style==sf::Art::Chime);
        [button(body,@"Preview") performClick:nil];
        assert(previews==1 && previewed.style==sf::Art::Evolve && previewed.shuffle && previewed.enabled==(1u<<14));
        assert(playing==sf::Art::Chime && gl::favorite(path).style==playing && button(body,@"Done"));
        [button(body,@"Include all") performClick:nil];
        assert(gl::favorite(path).enabled==sf::allStyles && gl::favorite(path).shuffle);
        [button(body,@"Chime") performClick:nil];
        [button(body,@"Previous styles") performClick:nil];
        capture(body,@"Rotation");
        [button(body,@"Done") performClick:nil];
        assert(button(body,@"Chime").state==NSControlStateValueOn);
        assert(playing==sf::Art::Chime && gl::favorite(path).enabled==(sf::allStyles^(1u<<int(sf::Art::Chime))));
        [button(body,@"Next styles") performClick:nil];
        [button(body,@"Prism") performClick:nil];
        NSPopUpButton *palette=(NSPopUpButton*)findControl(body,NSPopUpButton.class,@"Color Preferences");
        NSSlider *chaos=(NSSlider*)findControl(body,NSSlider.class);
        assert(palette.numberOfItems==sf::paletteCount && chaos.integerValue==50);
        [palette selectItemWithTitle:@"Teal"];
        [palette sendAction:palette.action to:palette.target];
        assert(chaos.numberOfTickMarks==21 && chaos.allowsTickMarkValuesOnly);
        assert([chaos closestTickMarkValueToValue:72]==70);
        assert([chaos closestTickMarkValueToValue:73]==75);
        chaos.integerValue=73;
        [chaos sendAction:chaos.action to:chaos.target];
        auto saved=gl::favorite(path);
        assert(saved.style==sf::Art::Prism && saved.chaos==75 && chaos.integerValue==75 && saved.color==5);
        [button(body,@"Preview") performClick:nil];
        assert(previews==2 && previewed==saved && !feed);
        selectItem(order,@"Sequential");
        assert(!gl::favorite(path).shuffle && gl::favorite(path).enabled==saved.enabled);
        selectItem(order,@"Shuffle");
        assert(gl::favorite(path)==saved);
        selectItem(audio,@"Ambient");
        assert(last==sf::Setting::Audio && sf::systemAudio.starting() && gl::favorite(path)==saved);
        feed->state=sf::AudioState::Unavailable;
        [controller prepareToShow];
        assert(sf::systemAudio.failed() && audio.indexOfSelectedItem==1);
        capture(body,@"AudioDenied");
        selectItem(audio,@"Visualizer");
        assert(last==sf::Setting::Audio && sf::systemAudio.selected()==sf::AudioMode::Visualizer && gl::favorite(path)==saved);
        GLSettingsController *other=[[GLSettingsController alloc] initWithStyleFile:path];
        assert(button(other.window.contentView,@"Prism").state==NSControlStateValueOn);
        other.playStyle=callback;
        [other prepareToShow];
        assert([(NSPopUpButton*)findControl(other.window.contentView,NSPopUpButton.class,@"System audio") indexOfSelectedItem]==2);
        selectItem(audio,@"Off");
        assert(sf::systemAudio.selected()==sf::AudioMode::Off && gl::favorite(path)==saved);
        assert(!window.defaultButtonCell);
        for (NSString *appearance in @[NSAppearanceNameAqua, NSAppearanceNameDarkAqua]) {
            window.appearance = [NSAppearance appearanceNamed:appearance];
            [controller displaySelection:nil];
            [controller displayPrevious:nil delay:@0];
            [body layoutSubtreeIfNeeded];
            NSRect first=bounds(body,@"Silk"),second=bounds(body,@"Bloom");
            assert(NSMinY(first)>NSMaxY(second) && NSMinY(second)>NSMaxY(bounds(body,@"Activate Glimlow")));
            capture(body,appearance);
            NSRect update = bounds(body,@"Check for Updates…");
            // Older AppKit button frames include the outer shadow. NSStackView
            // lays out the visible controls using their alignment rectangles.
            auto alignment=[&](NSString *title) {
                NSButton *control=button(body,title);
                return [control alignmentRectForFrame:bounds(body,title)];
            };
            NSRect preview=alignment(@"Preview"),check=alignment(@"Check for Updates…");
            assert(fabs(NSMidY(preview)-NSMidY(check))<=1 && NSMinX(check)-NSMaxX(preview)>=6);
            NSRect activate = bounds(body,@"Activate Glimlow");
            NSRect timer = bounds(body,@"Configure Timer…");
            NSRect choose = bounds(body,@"Choose Saver…");
            assert(NSMinY(update)>NSMaxY(activate) && NSMinY(activate)>NSMaxY(timer) && NSMinY(timer)>NSMaxY(choose));
            assert(!button(body,@"Restore Previous Saver"));
            NSString *longName = [@"Long saver name " stringByPaddingToLength:180 withString:@"abc" startingAtIndex:0];
            [controller displaySelection:@"Glimlow"];
            [controller displayPrevious:longName delay:@300];
            [body layoutSubtreeIfNeeded];
            assert(!button(body,@"Activate Glimlow") && !button(body,@"Choose Saver…"));
            NSRect restore = bounds(body,@"Restore Previous Saver");
            assert(NSEqualRects(restore,choose));
            [controller displaySelection:longName];
            [body layoutSubtreeIfNeeded];
            assert(NSEqualRects(bounds(body,@"Activate Glimlow"),activate));
        }
        [button(body,@"Automatic") performClick:nil];
        assert(gl::favorite(path).style==sf::Art::Evolve && playing==sf::Art::Evolve);
        assert(gl::favorite(path).enabled==saved.enabled && gl::favorite(path).shuffle);
        assert([NSFileManager.defaultManager removeItemAtPath:folder error:nil]);
        puts("PASS: paged gallery, rotation, session audio, compact settings, light and dark, saved and missing choices");
    }
}

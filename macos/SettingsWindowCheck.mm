#import "SettingsWindow.h"
#include <cassert>
#import "PreferredStyle.h"

// Link the actual settings window without starting an update or touching system settings.
void checkForUpdates() { abort(); }

static NSButton *button(NSView *view, NSString *title) {
    if (view.hidden) return nil;
    if ([view isKindOfClass:NSButton.class] && [((NSButton *)view).title isEqual:title]) return (NSButton *)view;
    for (NSView *child in view.subviews)
        if (NSButton *match = button(child,title)) return match;
    return nil;
}

static NSControl *findControl(NSView *view,Class cls) {
    if ([view isKindOfClass:cls]) return (NSControl*)view;
    for (NSView *child in view.subviews)
        if (NSControl *match=findControl(child,cls)) return match;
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

int main() {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSString *folder=[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
        NSString *path=[folder stringByAppendingPathComponent:@"preferred-style"];
        GLSettingsController *controller = [[GLSettingsController alloc] initWithStyleFile:path];
        __block sf::Art playing=sf::Art::Evolve;
        controller.playStyle=^(sf::Preferences p,sf::Setting setting){if(setting==sf::Setting::Style)playing=p.style;};
        NSWindow *window = controller.window;
        NSView *body = window.contentView;
        assert(window.styleMask & NSWindowStyleMaskClosable);
        NSLog(@"Settings frame %@",NSStringFromRect(window.frame));
        assert(window.frame.size.width <= 500 && window.frame.size.height <= 680);
        assert(button(body,@"Automatic").state==NSControlStateValueOn);
        for(int i=0;i<sf::count;i++) {
            NSButton *tile=button(body,@(sf::names[i].data()));
            assert(tile && tile.image && tile.accessibilityLabel.length);
            [tile performClick:nil];
            assert(tile.state==NSControlStateValueOn && gl::favorite(path).style==sf::Art(i) && playing==sf::Art(i));
            assert(button(body,@"Automatic").state==NSControlStateValueOff);
        }
        [button(body,@"Prism") performClick:nil];
        NSPopUpButton *palette=(NSPopUpButton*)findControl(body,NSPopUpButton.class);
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
        GLSettingsController *other=[[GLSettingsController alloc] initWithStyleFile:path];
        assert(button(other.window.contentView,@"Prism").state==NSControlStateValueOn);
        assert(!window.defaultButtonCell);
        for (NSString *appearance in @[NSAppearanceNameAqua, NSAppearanceNameDarkAqua]) {
            window.appearance = [NSAppearance appearanceNamed:appearance];
            [controller displaySelection:nil];
            [controller displayPrevious:nil delay:@0];
            [body layoutSubtreeIfNeeded];
            NSRect first=bounds(body,@"Silk"),second=bounds(body,@"Bloom");
            assert(NSMinY(first)>NSMaxY(second) && NSMinY(second)>NSMaxY(bounds(body,@"Activate Glimlow")));
            if(getenv("GLIMLOW_CAPTURE_SETTINGS")){
                NSBitmapImageRep *rep=[body bitmapImageRepForCachingDisplayInRect:body.bounds];
                [body cacheDisplayInRect:body.bounds toBitmapImageRep:rep];
                NSData *png=[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
                assert([png writeToFile:[appearance stringByAppendingPathExtension:@"png"] atomically:YES]);
            }
            NSRect update = bounds(body,@"Check for Updates…");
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
        assert([NSFileManager.defaultManager removeItemAtPath:folder error:nil]);
        puts("PASS: style gallery, compact settings, aligned controls, light and dark, saved and missing choices");
    }
}

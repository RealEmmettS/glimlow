#import "SettingsWindow.h"
#include <cassert>

// Link the actual settings window without starting an update or touching system settings.
void checkForUpdates() { abort(); }

static NSButton *button(NSView *view, NSString *title) {
    if (view.hidden) return nil;
    if ([view isKindOfClass:NSButton.class] && [((NSButton *)view).title isEqual:title]) return (NSButton *)view;
    for (NSView *child in view.subviews)
        if (NSButton *match = button(child,title)) return match;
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
        GLSettingsController *controller = [GLSettingsController new];
        NSWindow *window = controller.window;
        NSView *body = window.contentView;
        assert(window.styleMask & NSWindowStyleMaskClosable);
        assert(window.frame.size.width <= 500 && window.frame.size.height <= 430);
        assert(!window.defaultButtonCell);
        for (NSString *appearance in @[NSAppearanceNameAqua, NSAppearanceNameDarkAqua]) {
            window.appearance = [NSAppearance appearanceNamed:appearance];
            [controller displaySelection:nil];
            [controller displayPrevious:nil delay:@0];
            [body layoutSubtreeIfNeeded];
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
        puts("PASS: compact settings, aligned controls, light and dark, saved and missing choices");
    }
}

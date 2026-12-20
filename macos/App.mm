#import "Canvas.h"
#include "gallery_controls.h"
#include "system_audio.h"
#import "PreferredStyle.h"
#import <IOKit/pwr_mgt/IOPMLib.h>
#import <IOKit/ps/IOPowerSources.h>
#import <IOKit/ps/IOPSKeys.h>
#include <cstdio>
#import "SettingsWindow.h"
void checkForUpdates();
static bool onAC() {
    CFTypeRef info=IOPSCopyPowerSourcesInfo();
    if(!info) return false;
    CFStringRef type=IOPSGetProvidingPowerSourceType(info);
    bool ac=type && CFEqual(type,CFSTR(kIOPSACPowerValue));
    CFRelease(info);return ac;
}
@interface GLWindow : NSWindow
@end
@implementation GLWindow
-(BOOL)canBecomeKeyWindow{return YES;}
-(BOOL)canBecomeMainWindow{return YES;}
@end
@interface Glimlow : NSObject<NSApplicationDelegate,NSWindowDelegate>
@end
@implementation Glimlow {
    GLWindow *_main;
    NSWindow *_previewSettings;
    sf::SettingsPreview _preview;
    NSMutableArray<NSWindow*> *_screens;
    BOOL _sleeping,_locked,_off,_full,_hidden,_ac,_cursor;
    double _start,_last,_elapsed,_input,_powerCheck;
    IOPMAssertionID _assertion;
    NSTimer *_clock;
    NSPoint _mouse;
    int _frames;
}
-(GLWindow*)window:(NSRect)b full:(BOOL)full index:(int)i {
    NSUInteger mask=full?NSWindowStyleMaskBorderless:
        NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable|NSWindowStyleMaskResizable|NSWindowStyleMaskFullSizeContentView;
    GLWindow *w=[[GLWindow alloc] initWithContentRect:b styleMask:mask backing:NSBackingStoreBuffered defer:NO];
    w.title=@"Glimlow";w.releasedWhenClosed=NO;w.delegate=self;
    w.titlebarAppearsTransparent=YES;w.titleVisibility=NSWindowTitleHidden;
    w.acceptsMouseMovedEvents=YES;
    w.backgroundColor=NSColor.blackColor;
    if(full) {w.level=NSMainMenuWindowLevel+1;w.hasShadow=NO;w.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary;}
    else {w.minSize=NSMakeSize(320,200);w.movableByWindowBackground=YES;w.collectionBehavior=NSWindowCollectionBehaviorFullScreenNone;}
    GLCanvas *v=[[GLCanvas alloc] initWithFrame:w.contentView.bounds];
    if(!v){ NSAlert *a=[NSAlert new];a.messageText=@"Glimlow needs a working Metal graphics device.";[a runModal];[NSApp terminate:nil];return nil; }
    v.index=i;v.windowed=!full;w.contentView=v;
    return w;
}
-(void)cursor:(BOOL)hide {
    if(hide==_cursor) return;
    _cursor=hide;
    if(hide) [NSCursor hide];else [NSCursor unhide];
}
-(void)power:(BOOL)active {
    BOOL request=sf::stayAwake(_full && !_preview.active(),active,_ac);
    if(request && !_assertion) IOPMAssertionCreateWithName(kIOPMAssertionTypePreventUserIdleDisplaySleep,
        kIOPMAssertionLevelOn,CFSTR("Glimlow fullscreen on external power"),&_assertion);
    if(!request && _assertion) {IOPMAssertionRelease(_assertion);_assertion=0;}
}
-(void)displayChanged:(NSNotification*)note {
    if(!_full) return;
    for(NSWindow *w in _screens) {w.delegate=nil;[w close];}
    [_screens removeAllObjects];
    int i=0;
    for(NSScreen *s in NSScreen.screens) {
        GLWindow *w=[self window:s.frame full:YES index:i];
        GLCanvas *v=(GLCanvas*)w.contentView;
        v->journey=((GLCanvas*)_main.contentView)->journey;
        if(i) v->journey.started=-sf::duration;
        [_screens addObject:w];[w orderFront:nil];i++;
    }
    [_screens.firstObject makeKeyAndOrderFront:nil];
}
-(void)toggle:(id)sender {
    _full=!_full; _input=CACurrentMediaTime(); _mouse=NSEvent.mouseLocation;
    if(_full) {
        [_main orderOut:nil];
        NSApp.presentationOptions=NSApplicationPresentationHideMenuBar|NSApplicationPresentationHideDock;
        [self displayChanged:nil];
    } else {
        for(NSWindow *w in _screens) {w.delegate=nil;[w close];}
        [_screens removeAllObjects];
        NSApp.presentationOptions=NSApplicationPresentationDefault;
        if(!_main.screen) [_main center];
        [_main makeKeyAndOrderFront:nil];
        if(_preview.active()) {
            _preview.end(((GLCanvas*)_main.contentView)->journey,_elapsed);
            [_previewSettings makeKeyAndOrderFront:nil];
            _previewSettings=nil;
        }
    }
    [self cursor:_full]; [self power:_full && NSApp.isActive];
}
-(void)select:(sf::Art)art {
    if(_preview.active()) return;
    GLCanvas *first=(GLCanvas*)_main.contentView;
    first->journey.select(_elapsed,0,art);
    updatePlayingStyle(art);
    for(GLWindow *w in _screens) {
        GLCanvas *v=(GLCanvas*)w.contentView;
        v->journey.select(_elapsed,(int)v.index,art);
    }
}
-(void)next:(id)sender {[self select:((GLCanvas*)_main.contentView)->journey.next(_elapsed)];}
-(void)choose:(NSMenuItem*)item {[self select:sf::styleAt((int)item.tag)];}
-(void)updateApp:(id)sender {checkForUpdates();}
-(void)preferences:(id)sender {
    if(_preview.active()) { [self toggle:nil]; return; }
    if(_full) [self toggle:nil];
    showPreferences(((GLCanvas*)_main.contentView).playingStyle, ^(sf::Preferences choice,sf::Setting setting){
        if(setting==sf::Setting::Audio) {
            if(!self->_sleeping && !self->_off && !self->_locked) sf::systemAudio.select(choice.audio);
            return;
        }
        if(setting==sf::Setting::Style) { [self select:choice.style]; return; }
        GLCanvas *canvas=(GLCanvas*)self->_main.contentView;
        canvas->journey.apply(self->_elapsed,0,choice,setting);
        for(NSWindow *window in self->_screens){
            GLCanvas *v=(GLCanvas*)window.contentView;
            v->journey.apply(self->_elapsed,(int)v.index,choice,setting);
        }
    }, ^(NSWindow *settings,sf::Preferences choice){
        if(self->_preview.active() || self->_full || self->_locked) return;
        self->_previewSettings=settings;
        self->_preview.begin(((GLCanvas*)self->_main.contentView)->journey,self->_elapsed,choice);
        [settings orderOut:nil];
        [self toggle:nil];
    });
}
-(NSEvent*)event:(NSEvent*)e {
    if(NSApp.modalWindow || _main.attachedSheet || !e.window || (e.window!=_main && ![_screens containsObject:e.window])) return e;
    if(_preview.active()) {
        if(e.type==NSEventTypeLeftMouseDown || e.type==NSEventTypeRightMouseDown ||
           e.type==NSEventTypeOtherMouseDown || (e.type==NSEventTypeKeyDown && e.keyCode==53)) {
            [self toggle:nil];
            return nil;
        }
        return e.type==NSEventTypeKeyDown && !(e.modifierFlags&NSEventModifierFlagCommand) ? nil : e;
    }
    if(e.type==NSEventTypeMouseMoved) {
        NSPoint p=NSEvent.mouseLocation;
        if(fabs(p.x-_mouse.x)>4 || fabs(p.y-_mouse.y)>4) {_mouse=p; _input=CACurrentMediaTime();}
        return e;
    }
    _input=CACurrentMediaTime();
    if(e.type==NSEventTypeLeftMouseDown && !_full) {
        NSPoint p=e.locationInWindow;NSSize s=_main.contentView.bounds.size;
        if(fabs(s.width-34-p.x)<=21 && fabs(s.height-34-p.y)<=21){[self toggle:nil];return nil;}
        if(p.x>80 && p.y>6 && p.x<s.width-6 && p.y<s.height-6){[_main performWindowDragWithEvent:e];return nil;}
    }
    if(e.type!=NSEventTypeKeyDown || e.modifierFlags&(NSEventModifierFlagCommand|NSEventModifierFlagControl|NSEventModifierFlagOption)) return e;
    if(e.isARepeat) return nil;
    NSString *key=e.charactersIgnoringModifiers.lowercaseString;
    if([key isEqual:@"f"]) [self next:nil];
    else if([key isEqual:@"c"]) [self preferences:nil];
    else if(key.length==1 && sf::presetKey([key characterAtIndex:0])) [self select:sf::choiceForKey([key characterAtIndex:0])];
    else if(e.keyCode==103 || (e.keyCode==53 && _full) || (e.keyCode==36 && !_full)) [self toggle:nil];
    else return e;
    return nil;
}
-(void)tick:(NSTimer*)timer {
    double now=CACurrentMediaTime();
    if(now>=_powerCheck){ _ac=onAC();_powerCheck=now+1; }
    BOOL visible=!_sleeping && !_off && !_locked && !_hidden && (_full?NSApp.isActive:(_main.occlusionState&NSWindowOcclusionStateVisible) && !_main.miniaturized);
    [self power:visible];[self cursor:_full && visible];
    double dt=std::clamp(now-_last,0.,.1);_last=now;
    if(_main.miniaturized && !_full) sf::systemAudio.stop();
    if(!visible) return;
    _elapsed+=dt;
    for(NSWindow *w in (_full?_screens:@[_main])) {
        ((GLCanvas*)w.contentView)->sound=sf::systemAudio.sample();
        if([(GLCanvas*)w.contentView render:_elapsed light:sf::idleLight(_full,now,_input)]) _frames++;
    }
}
-(void)session:(NSNotification*)note {
    NSString *n=note.name;
    if([n isEqual:NSWorkspaceWillSleepNotification]) _sleeping=YES;
    if([n isEqual:NSWorkspaceDidWakeNotification]) _sleeping=NO;
    if([n isEqual:NSWorkspaceScreensDidSleepNotification]) _off=YES;
    if([n isEqual:NSWorkspaceScreensDidWakeNotification]) _off=NO;
    if([n isEqual:NSWorkspaceSessionDidResignActiveNotification] || [n hasSuffix:@"screenIsLocked"]) _locked=YES;
    if([n isEqual:NSWorkspaceSessionDidBecomeActiveNotification] || [n hasSuffix:@"screenIsUnlocked"]) _locked=NO;
    if(_off || _sleeping || _locked) {sf::systemAudio.stop();[self power:NO];}
    _powerCheck=0;_last=CACurrentMediaTime();
}
-(void)applicationDidHide:(NSNotification*)note {_hidden=YES;sf::systemAudio.stop();[self power:NO];}
-(void)applicationDidUnhide:(NSNotification*)note {_hidden=NO;}
-(void)applicationDidResignActive:(NSNotification*)note {
    if(_full) [self toggle:nil];
}
-(void)applicationDidChangeScreenParameters:(NSNotification*)note {[self displayChanged:note];}
-(void)applicationWillTerminate:(NSNotification*)note {[_clock invalidate];sf::systemAudio.stop();[self power:NO];[self cursor:NO];}
-(BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)app {return YES;}
-(BOOL)windowShouldClose:(NSWindow*)sender {
    if(_preview.active()) [self toggle:nil];
    else [NSApp terminate:nil];
    return NO;
}
-(void)applicationDidFinishLaunching:(NSNotification*)note {
    _screens=[NSMutableArray new];
    NSMenu *bar=[NSMenu new]; NSApp.mainMenu=bar;
    NSMenu *app=[[NSMenu alloc] initWithTitle:@"Glimlow"];
    [bar addItem:[NSMenuItem new]];bar.itemArray.lastObject.submenu=app;
    [app addItemWithTitle:@"About Glimlow" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
    [app addItemWithTitle:@"Check for Updates…" action:@selector(updateApp:) keyEquivalent:@""].target=self;
    [app addItemWithTitle:@"Settings…" action:@selector(preferences:) keyEquivalent:@","].target=self;
    [app addItem:[NSMenuItem separatorItem]];
    [app addItemWithTitle:@"Hide Glimlow" action:@selector(hide:) keyEquivalent:@"h"];
    [app addItemWithTitle:@"Quit Glimlow" action:@selector(terminate:) keyEquivalent:@"q"];
    NSMenu *art=[[NSMenu alloc] initWithTitle:@"Artwork"];
    [bar addItem:[NSMenuItem new]];bar.itemArray.lastObject.submenu=art;
    NSMenuItem *full=[art addItemWithTitle:@"Toggle Full Screen" action:@selector(toggle:) keyEquivalent:@"f"];
    full.target=self; full.keyEquivalentModifierMask=NSEventModifierFlagCommand|NSEventModifierFlagControl;
    [art addItemWithTitle:@"Next Style    F" action:@selector(next:) keyEquivalent:@""].target=self;
    for(int i=0;i<=sf::count;i++){
        NSString *name=i?[NSString stringWithUTF8String:sf::names[i-1].data()]:@"Automatic";
        NSMenuItem *item=[art addItemWithTitle:(i<10 ? [NSString stringWithFormat:@"%@    %d",name,i] : name) action:@selector(choose:) keyEquivalent:@""];
        item.tag=i;item.target=self;
    }
    _main=[self window:NSMakeRect(0,0,960,540) full:NO index:0];
    ((GLCanvas*)_main.contentView)->journey=sf::Journey(gl::favorite());
    NSButton *zoom=[_main standardWindowButton:NSWindowZoomButton];zoom.target=self;zoom.action=@selector(toggle:);
    [_main center];[_main makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];
    [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown|NSEventMaskMouseMoved|NSEventMaskLeftMouseDown|NSEventMaskRightMouseDown|NSEventMaskOtherMouseDown|NSEventMaskScrollWheel handler:^NSEvent*(NSEvent *e){return [self event:e];}];
    for(NSString *n in @[NSWorkspaceWillSleepNotification,NSWorkspaceDidWakeNotification,NSWorkspaceScreensDidSleepNotification,NSWorkspaceScreensDidWakeNotification,NSWorkspaceSessionDidResignActiveNotification,NSWorkspaceSessionDidBecomeActiveNotification])
        [NSWorkspace.sharedWorkspace.notificationCenter addObserver:self selector:@selector(session:) name:n object:nil];
    for(NSString *n in @[@"com.apple.screenIsLocked",@"com.apple.screenIsUnlocked"])
        [NSDistributedNotificationCenter.defaultCenter addObserver:self selector:@selector(session:) name:n object:nil];
    _start=_last=_input=CACurrentMediaTime();
    _clock=[NSTimer timerWithTimeInterval:1./30 target:self selector:@selector(tick:) userInfo:nil repeats:YES];
    [NSRunLoop.mainRunLoop addTimer:_clock forMode:NSRunLoopCommonModes];
    if([NSProcessInfo.processInfo.arguments containsObject:@"--smoke-test"]) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,NSEC_PER_SEC),dispatch_get_main_queue(),^{
            [self toggle:nil];self->_frames=0;self->_start=CACurrentMediaTime();
            BOOL steady=[NSProcessInfo.processInfo.arguments containsObject:@"--steady"];
            for(int i=1;!steady && i<=sf::count;i++) {
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW,i*350*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
                    [self next:nil];
                });
            }
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW,8*NSEC_PER_SEC),dispatch_get_main_queue(),^{
                NSLog(@"Glimlow verified %lu screens, %d frames in %.3fs, AC %d, assertion %u",self->_screens.count,self->_frames,CACurrentMediaTime()-self->_start,self->_ac,self->_assertion);
                [self toggle:nil];[NSApp terminate:nil];
            });
        });
    }
}
@end
int main(){ @autoreleasepool {
    [NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    Glimlow *app=[Glimlow new];NSApp.delegate=app;[NSApp run];return 0;
}}

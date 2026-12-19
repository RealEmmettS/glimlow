#import <ScreenSaver/ScreenSaver.h>
#import "Canvas.h"
#import "PreferredStyle.h"
int main(int argc,char **argv){ @autoreleasepool {
    if(argc!=2) return 1;
    [NSApplication sharedApplication];
    NSBundle *bundle=[NSBundle bundleWithPath:[NSString stringWithUTF8String:argv[1]]];
    Class cls=bundle.principalClass;
    if(![cls isSubclassOfClass:ScreenSaverView.class]) return 2;
    for(int preview=0;preview<=1;preview++){
        ScreenSaverView *v=[[cls alloc] initWithFrame:NSMakeRect(0,0,320,180) isPreview:preview];
        if(!v || v.isPreview!=preview || fabs(v.animationTimeInterval-1./(preview?15:30))>.0001) return 3;
        for(int j=0;j<2;j++){
            [v startAnimation];
            if(!v.subviews.count) { [v stopAnimation];return 77; }
            GLCanvas *canvas=(GLCanvas*)v.subviews.firstObject;
            if(canvas.playingStyle!=gl::favorite().style) return 5;
            [v animateOneFrame];[v setFrameSize:NSMakeSize(480,270)];[v animateOneFrame];
            [v stopAnimation];
            if(v.isAnimating || v.subviews.count) return 4;
        }
    }
    puts("PASS: saver and preview start, resize, stop and restart");
    return 0;
}}

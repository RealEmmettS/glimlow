#import "Canvas.h"

int main() { @autoreleasepool {
    [NSApplication sharedApplication];
    if(!MTLCreateSystemDefaultDevice()) return 77;
    // Use a real backing scale without bringing a window to the front.
    NSRect rect=NSMakeRect(0,0,640,360);
    NSWindow *window=[[NSWindow alloc] initWithContentRect:rect styleMask:NSWindowStyleMaskBorderless
        backing:NSBackingStoreBuffered defer:NO];
    GLCanvas *canvas=[[GLCanvas alloc] initWithFrame:rect];
    if(!canvas) return 1;
    window.contentView=canvas;
    CGFloat backing=window.backingScaleFactor;
    for(float scale:{1.f,.82f,.36f,1.f}) {
        canvas->quality.scale=scale;
        auto size=sf::resolution(rect.size.width*backing,rect.size.height*backing,scale);
        for(int i=0;i<6;i++) @autoreleasepool {
            [canvas render:i/30. light:1];
            CGSize actual=canvas.drawableSize;
            if(actual.width!=size.w || actual.height!=size.h) {
                fprintf(stderr,"Expected %u x %u at %.2f, got %.0f x %.0f\n",size.w,size.h,scale,actual.width,actual.height);
                return 2;
            }
        }
    }
    puts("PASS: adaptive resolution is independent of prior drawable sizes");
    return 0;
}}

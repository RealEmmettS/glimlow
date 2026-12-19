#import <ScreenSaver/ScreenSaver.h>
#import "Canvas.h"
#import "PreferredStyle.h"
@interface GlimlowSaverView : ScreenSaverView
@end
@implementation GlimlowSaverView {
    GLCanvas *_canvas;
    double _since,_last,_elapsed;
}
-(instancetype)initWithFrame:(NSRect)rect isPreview:(BOOL)preview {
    if((self=[super initWithFrame:rect isPreview:preview])) {
        self.animationTimeInterval=1./(preview?15:30);
    }
    return self;
}
-(void)startAnimation {
    if(self.isAnimating) return;
    _since=_last=CACurrentMediaTime();_elapsed=0;
    _canvas=[[GLCanvas alloc] initWithFrame:self.bounds];
    if(_canvas){
        _canvas->journey=sf::Journey(gl::favorite());
        NSUInteger index=[NSScreen.screens indexOfObject:self.window.screen];
        _canvas.index=index==NSNotFound?0:index;
        [self addSubview:_canvas];
    }
    [super startAnimation];
}
-(void)animateOneFrame {
    if(!self.isAnimating || !_canvas) return;
    double now=CACurrentMediaTime();
    _elapsed+=std::min(.1,now-_last); _last=now;
    [_canvas render:_elapsed light:sf::brightness(!self.isPreview,now-_since)];
}
-(void)stopAnimation {
    [super stopAnimation];
    [_canvas removeFromSuperview]; _canvas=nil;
}
@end

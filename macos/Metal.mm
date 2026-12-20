#import "Canvas.h"
#include <atomic>
static const char *source=
#include "metal.h"
;
@implementation GLRenderer {
    id<MTLCommandQueue> _queue;
    id<MTLRenderPipelineState> _pipeline;
    std::atomic<double> _milliseconds;
}
-(instancetype)initWithDevice:(id<MTLDevice>)device {
    if(!(self=[super init]) || !device) return nil;
    _device=device;
    _queue=[device newCommandQueue];
    NSError *error=nil;
    id<MTLLibrary> lib=[device newLibraryWithSource:[NSString stringWithUTF8String:source] options:nil error:&error];
    if(!lib){ NSLog(@"Glimlow shader: %@",error); return nil; }
    MTLRenderPipelineDescriptor *desc=[MTLRenderPipelineDescriptor new];
    desc.vertexFunction=[lib newFunctionWithName:@"triangle"];
    desc.fragmentFunction=[lib newFunctionWithName:@"paint"];
    desc.colorAttachments[0].pixelFormat=MTLPixelFormatBGRA8Unorm;
    _pipeline=[device newRenderPipelineStateWithDescriptor:desc error:&error];
    if(!_queue || !_pipeline){ NSLog(@"Glimlow pipeline: %@",error);return nil; }
    return self;
}
-(double)lastMilliseconds {return _milliseconds.load();}
-(id<MTLCommandBuffer>)draw:(id<MTLTexture>)target drawable:(id<CAMetalDrawable>)drawable frame:(const sf::Frame&)data {
    MTLRenderPassDescriptor *pass=[MTLRenderPassDescriptor renderPassDescriptor];
    pass.colorAttachments[0].texture=target;
    pass.colorAttachments[0].loadAction=MTLLoadActionDontCare;
    pass.colorAttachments[0].storeAction=MTLStoreActionStore;
    id<MTLCommandBuffer> buffer=[_queue commandBuffer];
    id<MTLRenderCommandEncoder> encoder=[buffer renderCommandEncoderWithDescriptor:pass];
    [encoder setRenderPipelineState:_pipeline];
    [encoder setFragmentBytes:&data length:sizeof(data) atIndex:0];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    [encoder endEncoding];
    if(drawable) [buffer presentDrawable:drawable];
    [buffer addCompletedHandler:^(id<MTLCommandBuffer> b) {
        self->_milliseconds.store((b.GPUEndTime-b.GPUStartTime)*1000);
        if(b.error) NSLog(@"Glimlow Metal: %@",b.error);
    }];
    [buffer commit];
    return buffer;
}
@end

@implementation GLCanvas {
    GLRenderer *_renderer;
}
-(instancetype)initWithFrame:(NSRect)frame {
    id<MTLDevice> device=MTLCreateSystemDefaultDevice();
    for(id<MTLDevice> d in MTLCopyAllDevices()) if(d.lowPower && !d.headless){ device=d; break; }
    if(!(self=[super initWithFrame:frame device:device])) return nil;
    _renderer=[[GLRenderer alloc] initWithDevice:device];
    if(!_renderer) return nil;
    self.paused=YES;
    self.enableSetNeedsDisplay=NO;
    self.autoResizeDrawable=NO;
    self.colorPixelFormat=MTLPixelFormatBGRA8Unorm;
    self.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    return self;
}
-(sf::Art)playingStyle { return journey.target; }
-(BOOL)render:(double)time light:(float)light {
    // MTKView changes its layer scale to match drawableSize. Measuring
    // through that layer compounds every quality reduction on the next tick.
    CGFloat backing=self.window.backingScaleFactor ?: 1;
    NSSize size=NSMakeSize(self.bounds.size.width*backing,self.bounds.size.height*backing);
    if(size.width<1 || size.height<1) return NO;
    sf::Size s=sf::resolution(size.width,size.height,quality.scale);
    CGSize pixels=CGSizeMake(s.w,s.h);
    if(!CGSizeEqualToSize(self.drawableSize,pixels)) self.drawableSize=pixels;
    auto f=journey.appearance.render(time,(int)_index,size.width/size.height,light);
    journey.prepare(f,time,(int)_index);
    f.sound=sound;
    if(_windowed) {
        NSPoint p=[self convertPoint:self.window.mouseLocationOutsideOfEventStream fromView:nil];
        NSSize b=self.bounds.size;
        bool hover=fabs(b.width-34-p.x)<=21 && fabs(b.height-34-p.y)<=21;
        f.ui={(float)b.width,(float)b.height,hover?1.f:0.f,1};
    }
    id<CAMetalDrawable> drawable=[(CAMetalLayer*)self.layer nextDrawable];
    if(!drawable) return NO;
    [_renderer draw:drawable.texture drawable:drawable frame:f];
    quality.sample(_renderer.lastMilliseconds);
    return YES;
}
@end

#import <MetalKit/MetalKit.h>
#include "journey.h"
@interface GLRenderer : NSObject
@property(readonly) id<MTLDevice> device;
@property(readonly) double lastMilliseconds;
-(instancetype)initWithDevice:(id<MTLDevice>)device;
-(id<MTLCommandBuffer>)draw:(id<MTLTexture>)target drawable:(id<CAMetalDrawable>)drawable frame:(const sf::Frame&)data;
@end

@interface GLCanvas : MTKView {
@public
    sf::Journey journey;
    sf::Quality quality;
    sf::Vec4 sound;
}
@property(readonly) sf::Art playingStyle;
@property(nonatomic) NSInteger index;
@property(nonatomic) BOOL windowed;
-(instancetype)initWithFrame:(NSRect)frame;
-(BOOL)render:(double)time light:(float)light;
@end

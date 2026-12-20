#import "Download.h"
#include <cassert>

// Local URL protocol exercises the actual NSURLSession delegate, including
// chunk boundaries. The test never contacts GitHub or opens an installer.
@interface GLFixture : NSURLProtocol
@property NSThread *thread;
-(void)finishResponse;
@end
static GLFixture *fixture;
@implementation GLFixture
+(BOOL)canInitWithRequest:(NSURLRequest *)request {return [request.URL.host isEqual:@"fixture.invalid"];}
+(NSURLRequest *)canonicalRequestForRequest:(NSURLRequest *)request {return request;}
-(void)startLoading {
    fixture=self;
    self.thread=NSThread.currentThread;
    NSString *mode=self.request.URL.lastPathComponent;
    NSDictionary *headers=[mode isEqual:@"unknown"]?@{}:@{@"Content-Length":@"5000000"};
    NSInteger status=[mode isEqual:@"missing"]?404:200;
    NSHTTPURLResponse *response=[[NSHTTPURLResponse alloc] initWithURL:self.request.URL statusCode:status
        HTTPVersion:@"HTTP/1.1" headerFields:headers];
    [self.client URLProtocol:self didReceiveResponse:response cacheStoragePolicy:NSURLCacheStorageNotAllowed];
    [self.client URLProtocol:self didLoadData:[NSMutableData dataWithLength:1250000]];
}
-(void)finishResponse {
    if(![self.request.URL.lastPathComponent isEqual:@"short"])
        [self.client URLProtocol:self didLoadData:[NSMutableData dataWithLength:3750000]];
    [self.client URLProtocolDidFinishLoading:self];
}
-(void)stopLoading {}
@end

@interface GLTestDownload : GLDownload
@property BOOL observed;
@end
@implementation GLTestDownload
-(void)URLSession:(NSURLSession *)session dataTask:(NSURLSessionDataTask *)task didReceiveData:(NSData *)data {
    [super URLSession:session dataTask:task didReceiveData:data];
    if(self.observed) return;
    self.observed=YES;
    assert(self.sheet.window.alphaValue==0 && self.sheet.window.ignoresMouseEvents);
    assert(!self.bar.indeterminate);
    NSString *mode=task.originalRequest.URL.lastPathComponent;
    if([mode isEqual:@"unknown"]) {
        assert(self.bar.hidden && [self.status.stringValue isEqual:@"1.25 MB downloaded"]);
    } else {
        assert(!self.bar.hidden && self.bar.doubleValue==.25);
        assert([self.status.stringValue isEqual:@"25%   1.25 MB of 5.00 MB"]);
    }
    // URLSession can coalesce chunks. Release the rest only after the UI
    // has observed the first part, on the protocol's original loading thread.
    if([mode isEqual:@"cancel"]) [self.sheet.buttons.firstObject performClick:nil];
    else [fixture performSelector:@selector(finishResponse) onThread:fixture.thread withObject:nil waitUntilDone:NO];
    if([mode isEqual:@"known"] && getenv("GLIMLOW_CAPTURE_SETTINGS")) {
        NSView *view=self.sheet.window.contentView;
        [view layoutSubtreeIfNeeded];
        auto rep=[view bitmapImageRepForCachingDisplayInRect:view.bounds];
        [view cacheDisplayInRect:view.bounds toBitmapImageRep:rep];
        [view.effectiveAppearance performAsCurrentDrawingAppearance:^{
            [NSGraphicsContext saveGraphicsState];
            NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithBitmapImageRep:rep];
            [NSColor.windowBackgroundColor setFill];
            NSRectFillUsingOperation(NSMakeRect(0,0,rep.pixelsWide,rep.pixelsHigh),NSCompositingOperationDestinationOver);
            [NSGraphicsContext restoreGraphicsState];
        }];
        NSData *png=[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        assert([png writeToFile:@"Download.png" atomically:YES]);
    }
}
@end
int main() { @autoreleasepool {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
    NSURLSessionConfiguration *config=NSURLSessionConfiguration.ephemeralSessionConfiguration;
    config.protocolClasses=@[GLFixture.class];
    for(NSString *mode in @[@"known",@"unknown",@"short",@"cancel",@"missing",@"oversize"]) @autoreleasepool {
        NSWindow *parent=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,500,430)
            styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
        parent.releasedWhenClosed=NO;
        auto url=[NSURL URLWithString:[@"https://fixture.invalid/" stringByAppendingString:mode]];
        NSUInteger limit=[mode isEqual:@"oversize"]?500:sf::update::limit;
        GLTestDownload *test=[[GLTestDownload alloc] initWithLimit:limit checking:NO];
        // AppKit can order a sheet onscreen even when the parent was never shown.
        // Keep the real controls and sheet lifecycle without flashing each case.
        for(NSWindow *window in @[parent,test.sheet.window]) {
            window.alphaValue=0;
            window.ignoresMouseEvents=YES;
            window.animationBehavior=NSWindowAnimationBehaviorNone;
        }
        __block BOOL finished=NO;
        [test start:[NSURLRequest requestWithURL:url] configuration:config parent:parent completion:^(NSData *data,NSInteger code){
            assert(![mode isEqual:@"cancel"] && !finished);
            finished=YES;
            if([mode isEqual:@"known"] || [mode isEqual:@"unknown"]) assert(data.length==5000000);
            else assert(!data);
            if([mode isEqual:@"missing"]) assert(code==404);
        }];
        NSDate *stop=[NSDate dateWithTimeIntervalSinceNow:5];
        while(parent.attachedSheet && stop.timeIntervalSinceNow>0)
            [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.01]];
        assert(!parent.attachedSheet);
        assert(finished!=[mode isEqual:@"cancel"]);
        if([mode isEqual:@"known"]) assert(test.observed && test.bar.doubleValue==1);
        if([mode isEqual:@"cancel"] || [mode isEqual:@"unknown"]) assert(test.observed);
        fixture=nil;
        [parent close];
    }
    puts("PASS: determinate and unknown sizes, cancellation, HTTP failure and size limits");
}}

#import <Cocoa/Cocoa.h>
#include "update.h"

// Delegate callbacks and sheet dismissal are serialized on the main queue.
@interface GLDownload : NSObject <NSURLSessionDataDelegate>
@property(readonly) NSAlert *sheet;
@property(readonly) NSProgressIndicator *bar;
@property(readonly) NSTextField *status;
-(instancetype)initWithLimit:(NSUInteger)limit checking:(BOOL)checking;
-(void)start:(NSURLRequest *)request configuration:(NSURLSessionConfiguration *)config
      parent:(NSWindow *)parent completion:(void (^)(NSData *,NSInteger))completion;
@end

#import "Download.h"

@implementation GLDownload {
    NSMutableData *_data;
    NSUInteger _limit,_expected;
    BOOL _rejected;
    void (^_completion)(NSData *,NSInteger);
}
-(instancetype)initWithLimit:(NSUInteger)limit checking:(BOOL)checking {
    if(!(self=[super init])) return nil;
    _limit=limit;
    _data=[NSMutableData data];
    _sheet=[NSAlert new];
    _sheet.messageText=checking?@"Checking for updates…":@"Downloading Glimlow…";
    _sheet.informativeText=checking?@"Looking for the latest Mac installer.":@"Glimlow will verify the installer before opening it.";
    [_sheet addButtonWithTitle:@"Cancel"];
    NSView *view=[[NSView alloc] initWithFrame:NSMakeRect(0,0,260,40)];
    _bar=[[NSProgressIndicator alloc] initWithFrame:NSMakeRect(0,25,260,12)];
    _bar.indeterminate=NO;
    _bar.maxValue=1;
    [_bar setAccessibilityLabel:checking?@"Update check":@"Installer download"];
    _status=[NSTextField labelWithString:@""];
    _status.font=[NSFont monospacedDigitSystemFontOfSize:12 weight:NSFontWeightRegular];
    _status.textColor=NSColor.secondaryLabelColor;
    _status.frame=NSMakeRect(0,0,260,19);
    [view addSubview:_bar];[view addSubview:_status];
    _sheet.accessoryView=view;
    [self refresh];
    return self;
}
-(void)refresh {
    sf::update::Progress progress{_data.length,_expected};
    _bar.hidden=!progress.known();
    _bar.doubleValue=progress.fraction();
    _status.stringValue=[NSString stringWithUTF8String:progress.label().c_str()];
}
-(void)start:(NSURLRequest *)request configuration:(NSURLSessionConfiguration *)config
      parent:(NSWindow *)parent completion:(void (^)(NSData *,NSInteger))completion {
    if(!parent || parent.attachedSheet) return;
    _completion=[completion copy];
    NSURLSession *session=[NSURLSession sessionWithConfiguration:config delegate:self delegateQueue:NSOperationQueue.mainQueue];
    NSURLSessionDataTask *task=[session dataTaskWithRequest:request];
    [_sheet beginSheetModalForWindow:parent completionHandler:^(NSModalResponse response){
        if(response!=NSModalResponseOK) [task cancel];
    }];
    [task resume];
    [session finishTasksAndInvalidate];
}
-(void)URLSession:(NSURLSession *)session dataTask:(NSURLSessionDataTask *)task
    didReceiveResponse:(NSURLResponse *)response completionHandler:(void (^)(NSURLSessionResponseDisposition))reply {
    // URLSession follows GitHub redirects before delivering the final response.
    long long size=response.expectedContentLength;
    if(![response.URL.scheme isEqual:@"https"] || [(NSHTTPURLResponse *)response statusCode]!=200 ||
       size>(long long)_limit) {
        _rejected=YES;
        reply(NSURLSessionResponseCancel);
        return;
    }
    _expected=size>0?NSUInteger(size):0;
    [self refresh];
    reply(NSURLSessionResponseAllow);
}
-(void)URLSession:(NSURLSession *)session dataTask:(NSURLSessionDataTask *)task didReceiveData:(NSData *)data {
    if(data.length>(_expected?:_limit)-_data.length) { _rejected=YES;[task cancel];return; }
    [_data appendData:data];
    [self refresh];
}
-(void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task didCompleteWithError:(NSError *)error {
    NSWindow *parent=_sheet.window.sheetParent;
    if(!parent || parent.attachedSheet!=_sheet.window) return;
    [parent endSheet:_sheet.window returnCode:NSModalResponseOK];
    NSInteger code=[(NSHTTPURLResponse *)task.response statusCode];
    BOOL valid=!_rejected && !error && code==200 && _data.length && (!_expected || _data.length==_expected);
    _completion(valid?_data:nil,code);
}
@end

#import <Cocoa/Cocoa.h>
#import <CommonCrypto/CommonDigest.h>
#import "Download.h"

static void message(NSString *description) {
    NSAlert *alert=[NSAlert new];alert.messageText=@"Glimlow Updates";
    alert.informativeText=description;[alert runModal];
}
static void download(const std::string& url,NSUInteger limit,void (^complete)(NSData *)) {
    BOOL checking=url==sf::update::manifest;
    GLDownload *transfer=[[GLDownload alloc] initWithLimit:limit checking:checking];
    NSURL *target=[NSURL URLWithString:[NSString stringWithUTF8String:url.c_str()]];
    NSMutableURLRequest *req=[NSMutableURLRequest requestWithURL:target cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:30];
    [req setValue:@"identity" forHTTPHeaderField:@"Accept-Encoding"];
    [transfer start:req configuration:NSURLSessionConfiguration.ephemeralSessionConfiguration
             parent:NSApp.mainWindow completion:^(NSData *data,NSInteger status){
        if(checking && status==404)
            message(@"The latest release doesn’t include a Mac update catalog yet. Glimlow " GLIMLOW_VERSION " is still installed.");
        else if(!data) message(@"The download is unavailable. Check your connection or try again later.");
        else complete(data);
    }];
}
void checkForUpdates() {
    download(sf::update::manifest,65536,^(NSData *info){
        sf::update::Offer offer;
        try {
            offer=sf::update::check(std::string((const char*)info.bytes,info.length),"Glimlow-macOS-universal.pkg",GLIMLOW_VERSION);
        } catch(...){message(@"No valid macOS update information was found.");return;}
        if(!offer.newer){message(@"Glimlow " GLIMLOW_VERSION " is up to date on this Mac.");return;}
        NSAlert *prompt=[NSAlert new];
        prompt.messageText=[NSString stringWithFormat:@"Update Glimlow to %s?",offer.version.c_str()];
        prompt.informativeText=@"Glimlow will verify the download, open macOS Installer and quit. Your screen saver preferences will be preserved.";
        [prompt addButtonWithTitle:@"Download and Install"];[prompt addButtonWithTitle:@"Cancel"];
        if([prompt runModal]!=NSAlertFirstButtonReturn)return;
        download(offer.url,sf::update::limit,^(NSData *pkg){
            unsigned char digest[CC_SHA256_DIGEST_LENGTH];
            CC_SHA256(pkg.bytes,(CC_LONG)pkg.length,digest);
            if(sf::update::hex(digest)!=offer.sha){message(@"Checksum mismatch. The update was discarded.");return;}
            NSString *dir=[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
            if(![NSFileManager.defaultManager createDirectoryAtPath:dir withIntermediateDirectories:NO attributes:@{NSFilePosixPermissions:@0700} error:nil]){
                message(@"Cannot create a private update folder.");return;
            }
            NSURL *path=[NSURL fileURLWithPath:[dir stringByAppendingPathComponent:@"Glimlow.pkg"]];
            if(![pkg writeToURL:path options:NSDataWritingWithoutOverwriting error:nil]){
                message(@"Cannot save the update.");return;
            }
            NSTask *check=[NSTask new];check.executableURL=[NSURL fileURLWithPath:@"/usr/sbin/spctl"];
            check.arguments=@[@"-a",@"-t",@"install",path.path];
            if(![check launchAndReturnError:nil]) {message(@"Cannot check the installer signature.");return;}
            [check waitUntilExit];
            if(check.terminationStatus || ![NSWorkspace.sharedWorkspace openURL:path]){
                message(@"macOS did not accept the installer. Your existing version is unchanged.");return;
            }
            [NSApp terminate:nil];
        });
    });
}

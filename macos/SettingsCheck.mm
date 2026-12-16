#import "ScreenSaverSettings.h"
#include <cassert>
#include <initializer_list>
using namespace saver;
int main() {
    @autoreleasepool {
        for (int major : {26,27}) {
            for (bool timer : {true,false})
                assert([pane(major,timer) isEqualToString:@"x-apple.systempreferences:com.apple.Wallpaper-Settings.extension?ScreenSaver"]);
        }
        for (int major : {13,14,15}) {
            assert([pane(major,true) containsString:@"Lock-Screen"]);
            assert([pane(major,false) containsString:@"ScreenSaver-Settings"]);
        }
        assert(decide(YES,@"Drift",nil)==Action::activate);
        assert(decide(YES,@"Glimlow",@"Drift")==Action::alreadySelected);
        assert(decide(YES,nil,nil)==Action::unknown);
        assert(decide(NO,@"Glimlow",@"Drift")==Action::restore);
        assert(decide(NO,@"Glimlow",nil)==Action::missingPrevious);
        assert(decide(NO,@"Glimlow",@"Glimlow")==Action::missingPrevious);
        assert(decide(NO,@"Other",@"Drift")==Action::otherSelected);
        Confirmation delayed, timeout;
        using Result = Confirmation::Result;
        for (NSString *value in @[@"Drift",@"Glimlow",@"Drift",@"Glimlow"])
            assert(delayed.observe(value,@"Glimlow")==Result::waiting);
        assert(delayed.observe(@"Glimlow",@"Glimlow")==Result::confirmed);
        for (int i=0;i<14;++i) assert(timeout.observe(nil,@"Drift")==Result::waiting);
        assert(timeout.observe(@"Other",@"Drift")==Result::unconfirmed);
    }
}

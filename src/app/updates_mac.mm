// Sparkle does the work: it looks, asks, checks the signature, replaces the app and starts it again.
#include "app/updates.h"
#include <algorithm>
#import <AppKit/AppKit.h>
#import <Sparkle/Sparkle.h>

@interface RFUpdateDelegate : NSObject <SPUUpdaterDelegate, SPUStandardUserDriverDelegate>
@property BOOL waiting; // a new version was found and not shown yet
@end
@implementation RFUpdateDelegate
- (BOOL)supportsGentleScheduledUpdateReminders { return YES; }
// Left alone, Sparkle may hold its window back until the player next returns to the game: in the middle of a match
- (BOOL)standardUserDriverShouldHandleShowingScheduledUpdate:(SUAppcastItem*)__unused update andInImmediateFocus:(BOOL)__unused focus { return NO; }
- (void)standardUserDriverWillHandleShowingUpdate:(BOOL)shown forUpdate:(SUAppcastItem*)__unused update state:(SPUUserUpdateState*)__unused state { self.waiting = !shown; }
- (void)standardUserDriverWillFinishUpdateSession { self.waiting = NO; }
@end

namespace {
class MacUpdates final : public rf::Updates {
public:
    MacUpdates() {
        delegate_ = [RFUpdateDelegate new];
        control_ = [[SPUStandardUpdaterController alloc] initWithStartingUpdater:YES updaterDelegate:delegate_ userDriverDelegate:delegate_];
        if (NSMenu* menu = [NSApp.mainMenu itemAtIndex:0].submenu) { // where Mac players look for it: below "About"
            NSMenuItem* item = [[NSMenuItem alloc] initWithTitle:@"Check for Updates…" action:@selector(checkForUpdates:) keyEquivalent:@""];
            item.target = control_;
            [menu insertItem:item atIndex:std::min<NSInteger>(1, menu.numberOfItems)];
        }
    }
    void check() override { [control_ checkForUpdates:nil]; }
    bool automatic() const override { return control_.updater.automaticallyChecksForUpdates; }
    void setAutomatic(bool on) override { control_.updater.automaticallyChecksForUpdates = on; }
    void atMenu(bool yes) override {
        if (yes && delegate_.waiting && NSApp.active) { delegate_.waiting = NO; check(); } // shows what was found
    }
private:
    RFUpdateDelegate* delegate_;
    SPUStandardUpdaterController* control_;
};
} // namespace
std::unique_ptr<rf::Updates> rf::makeUpdates() { return std::make_unique<MacUpdates>(); }

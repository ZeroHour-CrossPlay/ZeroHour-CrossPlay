// SetupScreen.mm - see SetupScreen.h

#if !__has_feature(objc_arc)
#error "SetupScreen.mm must be compiled with ARC (-fobjc-arc)"
#endif

#import <UIKit/UIKit.h>
#import <objc/runtime.h>

#include "SetupScreen.h"
#include "PcDownload.h"

#include <atomic>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <thread>

namespace fs = std::filesystem;

// Both belong to the main thread.
static NSString *s_link;
static BOOL s_linkIsNew;

// A link that starts the app arrives before SDL can take events, and SDL would drop it.
@interface GXLinkCatcher : NSObject
@end

@implementation GXLinkCatcher
+ (void)load
{
	Class scene = NSClassFromString(@"SDLUIKitSceneDelegate");
	Method method = scene ? class_getInstanceMethod(scene, NSSelectorFromString(@"handleURL:")) : nullptr;
	if (!method)
	{
		fprintf(stderr, "WARNING: links from the camera do not work with this version of SDL\n");
		return;
	}
	method_setImplementation(method, imp_implementationWithBlock(^(id self, NSURL *url) {
		if ([url.scheme isEqualToString:@"zerohour"])
		{
			s_link = url.absoluteString;
			s_linkIsNew = YES;
		}
	}));
}
@end

@interface GXSetupController : UIViewController
@property(nonatomic, strong) UILabel *label;
@property(nonatomic, strong) UIProgressView *bar;
@property(nonatomic, strong) UIButton *first;
@property(nonatomic, strong) UIButton *second;
@property(nonatomic, copy) void (^onFirst)(void);
@property(nonatomic, copy) void (^onSecond)(void);
@end

@implementation GXSetupController

- (UIButton *)button:(UIButtonConfiguration *)style action:(SEL)action
{
	style.buttonSize = UIButtonConfigurationSizeLarge;
	UIButton *button = [UIButton buttonWithConfiguration:style primaryAction:nil];
	[button addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
	button.hidden = YES;
	return button;
}

- (void)viewDidLoad
{
	[super viewDidLoad];
	self.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
	self.view.backgroundColor = UIColor.blackColor;

	self.label = [UILabel new];
	self.label.numberOfLines = 0;
	self.label.textAlignment = NSTextAlignmentCenter;
	self.label.font = [UIFont systemFontOfSize:18];
	self.label.textColor = UIColor.whiteColor;
	self.label.adjustsFontSizeToFitWidth = YES;
	self.label.minimumScaleFactor = 0.5;
	self.bar = [[UIProgressView alloc] initWithProgressViewStyle:UIProgressViewStyleDefault];
	self.bar.hidden = YES;
	self.first = [self button:UIButtonConfiguration.filledButtonConfiguration action:@selector(tapFirst)];
	self.second = [self button:UIButtonConfiguration.grayButtonConfiguration action:@selector(tapSecond)];

	UIStackView *buttons = [[UIStackView alloc] initWithArrangedSubviews:@[ self.first, self.second ]];
	buttons.spacing = 16;
	UIStackView *stack = [[UIStackView alloc] initWithArrangedSubviews:@[ self.label, self.bar, buttons ]];
	stack.axis = UILayoutConstraintAxisVertical;
	stack.alignment = UIStackViewAlignmentCenter;
	stack.spacing = 20;
	stack.translatesAutoresizingMaskIntoConstraints = NO;
	[self.view addSubview:stack];

	UILayoutGuide *safe = self.view.safeAreaLayoutGuide;
	NSLayoutConstraint *width = [stack.widthAnchor constraintEqualToConstant:640];
	width.priority = UILayoutPriorityDefaultHigh;
	[NSLayoutConstraint activateConstraints:@[
		width,
		[stack.widthAnchor constraintLessThanOrEqualToAnchor:safe.widthAnchor constant:-32],
		[stack.heightAnchor constraintLessThanOrEqualToAnchor:safe.heightAnchor constant:-24],
		[stack.centerXAnchor constraintEqualToAnchor:safe.centerXAnchor],
		[stack.centerYAnchor constraintEqualToAnchor:safe.centerYAnchor],
		[self.bar.widthAnchor constraintEqualToAnchor:stack.widthAnchor],
	]];
}

- (void)tapFirst { if (self.onFirst) self.onFirst(); }
- (void)tapSecond { if (self.onSecond) self.onSecond(); }
- (BOOL)prefersStatusBarHidden { return YES; }
- (BOOL)prefersHomeIndicatorAutoHidden { return YES; }
- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskLandscape; }

- (void)show:(NSString *)text first:(NSString *)first second:(NSString *)second
{
	fprintf(stderr, "SETUP: %s\n", [text componentsSeparatedByString:@"\n"].firstObject.UTF8String);
	self.label.text = text;
	self.bar.hidden = YES;
	self.first.hidden = first == nil;
	self.second.hidden = second == nil;
	[self.first setTitle:first forState:UIControlStateNormal];
	[self.second setTitle:second forState:UIControlStateNormal];
}

@end

namespace
{

NSString *const ASK_TEXT = @"ZeroHour CrossPlay needs the files of your own copy of Command & Conquer Generals Zero Hour.\n\n"
	"Open ZeroHour CrossPlay 1.6.18 or newer on your PC, choose CrossPlay and \"Copy to phone\", and scan the code with this device's camera.\n\n"
	"The PC has to be in the same network.\n\n"
	"Or copy your Zero Hour folder (with the .big files) into the ZeroHour CrossPlay folder in the Files app.";

UIWindow *openWindow(UIViewController *controller)
{
	for (UIScene *scene in UIApplication.sharedApplication.connectedScenes)
	{
		if (![scene isKindOfClass:UIWindowScene.class])
			continue;
		UIWindow *window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
		window.windowLevel = UIWindowLevelNormal + 2;
		window.rootViewController = controller;
		[window makeKeyAndVisible];
		return window;
	}
	return nil;
}

/// The game takes gigabytes that can be copied again at any time.
void leaveOutOfBackup(const fs::path &folder)
{
	NSURL *url = [NSURL fileURLWithPath:@(folder.c_str())];
	[url setResourceValue:@YES forKey:NSURLIsExcludedFromBackupKey error:nil];
}

} // namespace

void GeneralsX::Platform::Mobile::runSetupScreen(const std::string &documents, const std::function<bool()> &hasGame)
{
	if (hasGame() && !s_linkIsNew)
		return;

	@autoreleasepool
	{
		GXSetupController *screen = [GXSetupController new];
		UIWindow *window = openWindow(screen);
		if (!window)
			return;

		const fs::path root(documents);
		__block BOOL copyRequested = NO;
		__block BOOL startRequested = NO;
		screen.onFirst = ^{ copyRequested = YES; };
		screen.onSecond = ^{ startRequested = YES; };

		std::unique_ptr<PcDownload> download;
		std::thread worker;
		// Written by the worker before it sets the flag.
		std::atomic<bool> finished(false);
		PcDownload::Result result = PcDownload::FAILED;
		PcDownload::Result *const resultPointer = &result;
		bool moved = false;
		bool *const movedPointer = &moved;

		if (!s_linkIsNew)
			[screen show:ASK_TEXT first:nil second:nil];

		NSTimeInterval lastLook = 0;
		while (!startRequested)
		{
			@autoreleasepool
			{
				[NSRunLoop.currentRunLoop runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.1]];

				if (download)
				{
					if (!finished)
					{
						const uint64_t total = download->totalBytes();
						const uint64_t done = download->doneBytes();
						if (total > 0)
						{
							screen.label.text = [NSString stringWithFormat:@"Copying the game from your PC: %llu of %llu MB\n\nKeep this screen open.",
								(unsigned long long)(done >> 20), (unsigned long long)(total >> 20)];
							screen.bar.hidden = NO;
							screen.bar.progress = (float)((double)done / (double)total);
						}
						continue;
					}
					worker.join();
					UIApplication.sharedApplication.idleTimerDisabled = NO;
					NSString *problem = nil;
					if (result == PcDownload::NO_SPACE)
						problem = [NSString stringWithFormat:@"Not enough free space: %llu MB needed, %llu MB free.",
							(unsigned long long)(download->neededBytes() >> 20), (unsigned long long)(download->freeBytes() >> 20)];
					else if (result != PcDownload::DONE)
						problem = [NSString stringWithFormat:@"The connection to your PC was lost (%s).\n\nKeep the window with the code open on the PC and stay in the same network. "
							"It goes on where it stopped. If you closed the window, open it again and scan the new code.\n\n"
							"If it never connects, allow ZeroHour CrossPlay in Settings > Privacy & Security > Local Network.", download->error().c_str()];
					else if (!moved)
						problem = [NSString stringWithFormat:@"Copying failed: %s", download->error().c_str()];
					download.reset();
					if (!problem)
					{
						fprintf(stderr, "SETUP: done\n");
						break;
					}
					[screen show:problem first:@"Try again" second:hasGame() ? @"Start the game" : nil];
				}

				if (s_linkIsNew)
				{
					s_linkIsNew = NO;
					if (!PcDownload::isValidLink(s_link.UTF8String))
						[screen show:@"This code does not lead to a PC in your network. Scan the code on the PC again." first:nil second:hasGame() ? @"Start the game" : nil];
					else if (hasGame())
						[screen show:@"The game is already on this device. Do you want to copy it from your PC again? The files on this device are replaced."
							first:@"Copy again" second:@"Start the game"];
					else
						copyRequested = YES;
				}

				if (copyRequested)
				{
					copyRequested = NO;
					[screen show:@"Connecting to your PC…\n\nIf iOS asks, allow access to devices in your local network." first:nil second:nil];
					UIApplication.sharedApplication.idleTimerDisabled = YES;
					finished = false;
					moved = false;
					download = std::make_unique<PcDownload>(s_link.UTF8String, root / "incoming" / "transfer");
					PcDownload *const current = download.get();
					std::atomic<bool> *const finishedPointer = &finished;
					worker = std::thread([current, root, resultPointer, movedPointer, finishedPointer] {
						std::error_code ignored;
						fs::create_directories(root / "incoming" / "transfer", ignored);
						leaveOutOfBackup(root / "incoming");
						*resultPointer = current->run();
						if (*resultPointer == PcDownload::DONE && (*movedPointer = current->finish(root)))
						{
							leaveOutOfBackup(root / "Zero Hour");
							leaveOutOfBackup(root / "Generals");
						}
						*finishedPointer = true;
					});
				}

				// The player may have copied the folder with the Files app in the meantime.
				const NSTimeInterval now = NSProcessInfo.processInfo.systemUptime;
				if (!download && screen.first.hidden && screen.second.hidden && now - lastLook > 2)
				{
					lastLook = now;
					if (hasGame())
						[screen show:@"The game files are here. Start when they are completely copied." first:nil second:@"Start the game"];
				}
			}
		}
		window.hidden = YES;
		window.rootViewController = nil;
	}
}

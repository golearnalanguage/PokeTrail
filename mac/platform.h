#pragma once
// Prefer the system headers on macOS. These declarations are only used to
// cross-compile the two slices when the host has no Apple developer tools.
#ifndef PT_CROSS
#import <Cocoa/Cocoa.h>
#import <QuartzCore/CALayer.h>
#import <ServiceManagement/ServiceManagement.h>
#import <CoreGraphics/CoreGraphics.h>
#import <Security/Security.h>
#import <CommonCrypto/CommonDigest.h>
#include <libproc.h>
#include <zlib.h>
#else
typedef long NSInteger;
typedef unsigned long NSUInteger;
typedef double CGFloat;
#if defined(__arm64__) || defined(__aarch64__)
typedef bool BOOL;
#else
typedef signed char BOOL;
#endif
#define YES ((BOOL)1)
#define NO ((BOOL)0)
#define nil ((id)0)
typedef struct CGPoint{double x,y;} CGPoint,NSPoint;
typedef struct CGSize{double width,height;} CGSize,NSSize;
typedef struct CGRect{CGPoint origin;CGSize size;} CGRect,NSRect;
inline CGRect CGRectMake(double x,double y,double w,double h){return {{x,y},{w,h}};}
inline NSRect NSMakeRect(double x,double y,double w,double h){return {{x,y},{w,h}};}
inline NSSize NSMakeSize(double w,double h){return {w,h};}
typedef struct CGContext* CGContextRef;
typedef struct CGColorSpace* CGColorSpaceRef;
typedef struct CGImage* CGImageRef;
typedef struct CGDataProvider* CGDataProviderRef;
const unsigned kCGImageAlphaPremultipliedFirst=2,kCGBitmapByteOrder32Little=2u<<12;
const int kCGRenderingIntentDefault=0,kCGLineCapRound=1,kCGLineJoinMiter=0,kCGLineJoinRound=1;
const double NSVariableStatusItemLength=-1;
const NSUInteger NSWindowStyleMaskBorderless=0,NSWindowStyleMaskTitled=1,NSWindowStyleMaskClosable=2,NSWindowStyleMaskMiniaturizable=4;
typedef NSUInteger NSWindowSharingType;
const NSWindowSharingType NSWindowSharingNone=0,NSWindowSharingReadOnly=1;
const NSUInteger NSWindowCollectionBehaviorCanJoinAllSpaces=1,NSWindowCollectionBehaviorStationary=16,NSWindowCollectionBehaviorIgnoresCycle=64,NSWindowCollectionBehaviorFullScreenAuxiliary=256;
const NSUInteger NSEventTypeLeftMouseDown=1,NSEventTypeLeftMouseUp=2,NSEventTypeRightMouseDown=3,NSEventTypeRightMouseUp=4,NSEventTypeScrollWheel=22,NSEventTypeOtherMouseDown=25,NSEventTypeOtherMouseUp=26;
const NSInteger NSBackingStoreBuffered=2,NSApplicationActivationPolicyAccessory=1;
const NSInteger NSBezelStyleRegularSquare=2,NSButtonTypePushOnPushOff=1,NSImageAbove=5,NSImageScaleProportionallyUpOrDown=3,NSTextAlignmentCenter=2;
const NSInteger SMAppServiceStatusEnabled=1,SMAppServiceStatusRequiresApproval=2;
const NSInteger NSControlStateValueOn=1,NSControlStateValueOff=0;
const double NSFontWeightSemibold=.3,NSFontWeightBold=.4;
const int kCGOverlayWindowLevelKey=15,kCGCursorWindowLevelKey=19;
typedef unsigned long NSEventMask;
extern "C" {
int uncompress(unsigned char*,unsigned long*,const unsigned char*,unsigned long);
unsigned CGMainDisplayID();
int CGDisplayHideCursor(unsigned),CGDisplayShowCursor(unsigned);
bool CGCursorIsVisible();
int CGWindowLevelForKey(int);
void CGContextSaveGState(CGContextRef),CGContextRestoreGState(CGContextRef);
void CGContextScaleCTM(CGContextRef,double,double),CGContextTranslateCTM(CGContextRef,double,double);
void CGContextSetAlpha(CGContextRef,double);
void CGContextSetRGBFillColor(CGContextRef,double,double,double,double);
void CGContextSetRGBStrokeColor(CGContextRef,double,double,double,double);
void CGContextSetLineWidth(CGContextRef,double),CGContextSetMiterLimit(CGContextRef,double);
void CGContextSetLineCap(CGContextRef,int),CGContextSetLineJoin(CGContextRef,int);
void CGContextFillEllipseInRect(CGContextRef,CGRect),CGContextStrokeEllipseInRect(CGContextRef,CGRect);
void CGContextFillRect(CGContextRef,CGRect),CGContextClearRect(CGContextRef,CGRect);
void CGContextBeginPath(CGContextRef),CGContextClosePath(CGContextRef),CGContextFillPath(CGContextRef),CGContextStrokePath(CGContextRef);
void CGContextMoveToPoint(CGContextRef,double,double),CGContextAddLineToPoint(CGContextRef,double,double);
void CGContextDrawImage(CGContextRef,CGRect,CGImageRef);
CGContextRef CGBitmapContextCreate(void*,size_t,size_t,size_t,size_t,CGColorSpaceRef,unsigned);
void CGContextRelease(CGContextRef);
CGDataProviderRef CGDataProviderCreateWithData(void*,const void*,size_t,void(*)(void*,const void*,size_t));
void CGDataProviderRelease(CGDataProviderRef);
extern const void* const kCGColorSpaceSRGB;
CGColorSpaceRef CGColorSpaceCreateWithName(const void*);
void CGColorSpaceRelease(CGColorSpaceRef);
CGImageRef CGImageCreate(size_t,size_t,size_t,size_t,size_t,CGColorSpaceRef,unsigned,CGDataProviderRef,const double*,bool,int);
void CGImageRelease(CGImageRef);
}
@class NSApplication,NSArray,NSData,NSString,NSBundle,NSButton,NSCursor,NSEvent,NSImage,NSWindow,NSView,NSFont,NSColor,NSMenu,NSMenuItem,NSStatusItem,NSNotification,NSError,NSTimer,NSURL,NSUserDefaults,NSGraphicsContext,NSScreen;
extern "C" {
NSString* NSHomeDirectory(void);
extern NSString* const NSWorkspaceWillSleepNotification;
extern NSString* const NSWorkspaceDidActivateApplicationNotification;
extern NSString* const NSWorkspaceDidWakeNotification;
extern NSString* const NSWorkspaceScreensDidSleepNotification;
extern NSString* const NSWorkspaceScreensDidWakeNotification;
extern NSString* const NSWorkspaceSessionDidResignActiveNotification;
extern NSString* const NSWorkspaceSessionDidBecomeActiveNotification;
extern NSString* const NSRunLoopCommonModes;
}
@protocol NSApplicationDelegate @end
@protocol NSWindowDelegate @end
__attribute__((objc_root_class))
@interface NSObject { Class isa; }
+(BOOL)respondsToSelector:(SEL)selector;
+(instancetype)alloc;
+(instancetype)new;
-(instancetype)init;
-(BOOL)isEqual:(id)other;
-(void)performSelectorOnMainThread:(SEL)selector withObject:(id)obj waitUntilDone:(BOOL)wait;
-(BOOL)respondsToSelector:(SEL)sel;
@end
@interface NSString:NSObject
+(instancetype)stringWithFormat:(NSString*)format,...;
+(instancetype)stringWithUTF8String:(const char*)s;
-(NSString*)stringByAppendingPathComponent:(NSString*)path;
-(NSString*)stringByDeletingLastPathComponent;
-(NSString*)lastPathComponent;
-(const char*)fileSystemRepresentation;
-(BOOL)isEqualToString:(NSString*)other;
-(NSInteger)integerValue;
@end
@interface NSBundle:NSObject
+(NSBundle*)mainBundle;
-(NSString*)resourcePath;
-(NSString*)bundlePath;
-(NSString*)executablePath;
@end
@interface NSData:NSObject
+(instancetype)dataWithContentsOfFile:(NSString*)path;
+(instancetype)dataWithBytes:(const void*)data length:(NSUInteger)len;
-(BOOL)writeToFile:(NSString*)path atomically:(BOOL)atomically;
-(NSUInteger)length;
-(const void*)bytes;
-(BOOL)isEqualToData:(NSData*)other;
@end
@interface NSOperationQueue:NSObject
+(NSOperationQueue*)mainQueue;
-(void)addOperationWithBlock:(void (^)(void))block;
-(void)setMaxConcurrentOperationCount:(NSInteger)n;
@end
@interface NSFileManager:NSObject
-(BOOL)createDirectoryAtPath:(NSString*)path withIntermediateDirectories:(BOOL)parents attributes:(id)attributes error:(NSError**)error;
+(instancetype)defaultManager;
-(BOOL)removeItemAtPath:(NSString*)path error:(NSError**)error;
@end
@interface NSDictionary:NSObject
+(instancetype)dictionaryWithObjects:(const id*)objects forKeys:(const id*)keys count:(NSUInteger)count;
+(instancetype)dictionaryWithContentsOfFile:(NSString*)name;
-(id)objectForKey:(id)key;
@end
@interface NSTask:NSObject
-(void)setExecutableURL:(NSURL*)executable;
-(void)setArguments:(NSArray*)arguments;
-(BOOL)launchAndReturnError:(NSError**)error;
-(void)waitUntilExit;
-(int)terminationStatus;
-(BOOL)isRunning;
@end
typedef const void *CFDataRef,*CFDictionaryRef,*SecKeyRef,*CFStringRef;
extern "C" {
extern CFStringRef const kCGWindowOwnerName,kCGWindowAlpha,kCGWindowBounds;
const void* CGWindowListCopyWindowInfo(unsigned,unsigned);
extern const void *const kCFBooleanTrue,*const kCFBooleanFalse;
extern CFStringRef const kSecAttrKeyType,kSecAttrKeyTypeRSA,kSecAttrKeyClass,kSecAttrKeyClassPublic;
extern CFStringRef const kSecKeyAlgorithmRSASignatureMessagePSSSHA256;
SecKeyRef SecKeyCreateWithData(CFDataRef,CFDictionaryRef,void*);
bool SecKeyVerifySignature(SecKeyRef,CFStringRef,CFDataRef,CFDataRef,void*);
void CFRelease(const void*);
unsigned char* CC_SHA256(const void*,unsigned int,unsigned char*);
int proc_pidpath(int,void*,unsigned int);
}
@interface NSUserDefaults:NSObject
+(NSUserDefaults*)standardUserDefaults;
-(id)objectForKey:(NSString*)key;
-(NSInteger)integerForKey:(NSString*)key;
-(BOOL)boolForKey:(NSString*)key;
-(void)setBool:(BOOL)b forKey:(NSString*)key;
-(void)setInteger:(NSInteger)n forKey:(NSString*)key;
@end
@interface NSNotificationCenter:NSObject
-(void)addObserver:(id)obj selector:(SEL)sel name:(NSString*)name object:(id)from;
-(void)removeObserver:(id)obj;
@end
@class NSRunningApplication;
@interface NSWorkspace:NSObject
+(NSWorkspace*)sharedWorkspace;
-(NSRunningApplication*)frontmostApplication;
-(NSNotificationCenter*)notificationCenter;
-(BOOL)openURL:(NSURL*)url;
@end
@interface NSURL:NSObject
+(instancetype)URLWithString:(NSString*)url;
+(instancetype)fileURLWithPath:(NSString*)path;
-(NSString*)path;
@end
@interface NSURLRequest:NSObject
+(instancetype)requestWithURL:(NSURL*)url cachePolicy:(NSUInteger)policy timeoutInterval:(double)seconds;
@end
const NSUInteger NSURLRequestReloadIgnoringLocalCacheData=1;
const NSUInteger NSImageOnly=1,NSImageLeft=2;
@interface NSURLResponse:NSObject
-(NSURL*)URL;
@end
@interface NSHTTPURLResponse:NSURLResponse
-(NSInteger)statusCode;
@end
@interface NSURLSessionConfiguration:NSObject
+(instancetype)ephemeralSessionConfiguration;
-(void)setTimeoutIntervalForResource:(double)timeout;
@end
@interface NSURLSessionTask:NSObject
-(void)resume;
-(void)cancel;
-(long long)countOfBytesReceived;
@end
@interface NSURLSessionDownloadTask:NSURLSessionTask
@end
@protocol NSURLSessionTaskDelegate
@end
@interface NSURLSession:NSObject
+(instancetype)sessionWithConfiguration:(NSURLSessionConfiguration*)configuration delegate:(id)delegate delegateQueue:(id)queue;
-(NSURLSessionDownloadTask*)downloadTaskWithRequest:(NSURLRequest*)request completionHandler:(void (^)(NSURL*,NSURLResponse*,NSError*))handler;
-(void)finishTasksAndInvalidate;
@end
enum : unsigned {kCGWindowListOptionOnScreenOnly=1,kCGWindowListExcludeDesktopElements=16};
@interface NSRunningApplication:NSObject
+(NSArray*)runningApplicationsWithBundleIdentifier:(NSString*)identifier;
-(NSString*)bundleIdentifier;
-(int)processIdentifier;
-(NSURL*)bundleURL;
@end
@interface NSRunLoop:NSObject
+(NSRunLoop*)mainRunLoop;
-(void)addTimer:(NSTimer*)timer forMode:(NSString*)mode;
@end
@interface NSTimer:NSObject
+(instancetype)timerWithTimeInterval:(double)time target:(id)target selector:(SEL)selector userInfo:(id)info repeats:(BOOL)repeats;
-(void)invalidate;
-(void)setTolerance:(double)value;
@end
@interface NSArray:NSObject
-(BOOL)containsObject:(id)value;
+(instancetype)arrayWithObjects:(const id*)objects count:(NSUInteger)count;
-(NSUInteger)count;
-(id)objectAtIndex:(NSUInteger)index;
@end
@interface NSApplication:NSObject
+(NSApplication*)sharedApplication;
-(BOOL)setActivationPolicy:(NSInteger)p;
-(void)setDelegate:(id)target;
-(void)activateIgnoringOtherApps:(BOOL)ignore;
-(void)run;
-(void)terminate:(id)sender;
-(BOOL)isActive;
@end
@interface NSGraphicsContext:NSObject
+(NSGraphicsContext*)currentContext;
-(CGContextRef)CGContext;
@end
@interface NSColor:NSObject
+(NSColor*)blackColor;
+(NSColor*)clearColor;
+(NSColor*)secondaryLabelColor;
+(NSColor*)labelColor;
+(NSColor*)systemOrangeColor;
@end
@interface NSFont:NSObject
+(NSFont*)systemFontOfSize:(double)s weight:(double)w;
+(NSFont*)systemFontOfSize:(double)s;
@end
@interface NSImage:NSObject
-(instancetype)initWithCGImage:(CGImageRef)image size:(NSSize)size;
-(instancetype)initWithContentsOfFile:(NSString*)path;
+(instancetype)imageWithSystemSymbolName:(NSString*)name accessibilityDescription:(NSString*)label;
-(void)setSize:(NSSize)size;
-(NSSize)size;
-(NSData*)TIFFRepresentation;
-(CGImageRef)CGImageForProposedRect:(NSRect*)rect context:(NSGraphicsContext*)context hints:(id)hints;
@end
@interface CALayer:NSObject
-(void)setMasksToBounds:(BOOL)value;
@end
@interface NSView:NSObject
-(void)setWantsLayer:(BOOL)value;
-(CALayer*)layer;
-(void)setHidden:(BOOL)hidden;
-(instancetype)initWithFrame:(NSRect)rect;
-(void)setNeedsDisplay:(BOOL)redraw;
-(NSRect)bounds;
-(NSRect)frame;
-(NSWindow*)window;
-(void)addSubview:(NSView*)other;
-(void)displayIfNeeded;
-(NSPoint)convertPoint:(NSPoint)p fromView:(NSView*)source;
@end
@interface NSControl:NSView
-(void)setTarget:(id)obj;
-(void)setAction:(SEL)a;
-(void)setFont:(NSFont*)font;
-(void)setAlignment:(NSInteger)value;
-(void)setStringValue:(NSString*)label;
-(void)setTag:(NSInteger)tag;
-(NSInteger)tag;
-(void)setEnabled:(BOOL)enabled;
-(void)setToolTip:(NSString*)tooltip;
-(void)setDoubleValue:(double)v;
-(double)doubleValue;
@end
@interface NSTextField:NSControl
+(instancetype)labelWithString:(NSString*)s;
-(void)setFrame:(NSRect)r;
-(void)setTextColor:(NSColor*)c;
@end
@interface NSButton:NSControl
+(instancetype)buttonWithTitle:(NSString*)s target:(id)t action:(SEL)sel;
+(instancetype)checkboxWithTitle:(NSString*)s target:(id)t action:(SEL)sel;
-(void)setFrame:(NSRect)r;
-(void)setTitle:(NSString*)s;
-(void)setImage:(NSImage*)image;
-(void)setImagePosition:(NSUInteger)where;
-(void)setImageScaling:(NSUInteger)how;
-(void)setButtonType:(NSUInteger)type;
-(void)setBezelStyle:(NSUInteger)style;
-(void)setState:(NSInteger)state;
-(NSInteger)state;
-(void)setKeyEquivalent:(NSString*)key;
@end
@interface NSSlider:NSControl
+(instancetype)sliderWithValue:(double)v minValue:(double)lo maxValue:(double)hi target:(id)t action:(SEL)a;
-(void)setFrame:(NSRect)r;
-(void)setContinuous:(BOOL)b;
@end
@interface NSMenuItem:NSObject
-(void)setHidden:(BOOL)hidden;
-(instancetype)initWithTitle:(NSString*)name action:(SEL)action keyEquivalent:(NSString*)key;
+(NSMenuItem*)separatorItem;
-(void)setTarget:(id)t;
-(void)setState:(NSInteger)state;
-(void)setTag:(NSInteger)tag;
-(NSInteger)tag;
-(void)setImage:(NSImage*)image;
-(void)setTitle:(NSString*)s;
@end
@interface NSMenu:NSObject
-(instancetype)initWithTitle:(NSString*)name;
-(void)addItem:(NSMenuItem*)item;
@end
@interface NSStatusBar:NSObject
+(NSStatusBar*)systemStatusBar;
-(NSStatusItem*)statusItemWithLength:(double)len;
@end
@interface NSStatusItem:NSObject
-(NSButton*)button;
-(void)setMenu:(NSMenu*)menu;
@end
@interface NSCursor:NSObject
+(NSCursor*)currentSystemCursor;
+(NSCursor*)frameResizeCursorFromPosition:(NSUInteger)pos inDirections:(NSUInteger)dirs;
+(NSCursor*)arrowCursor;
+(NSCursor*)IBeamCursor;
+(NSCursor*)pointingHandCursor;
+(NSCursor*)resizeLeftRightCursor;
+(NSCursor*)resizeUpDownCursor;
+(NSCursor*)openHandCursor;
+(NSCursor*)closedHandCursor;
-(NSImage*)image;
-(NSPoint)hotSpot;
@end
@interface NSScreen:NSObject
+(NSArray*)screens;
+(NSScreen*)mainScreen;
-(NSRect)visibleFrame;
-(NSRect)frame;
-(double)backingScaleFactor;
-(NSInteger)maximumFramesPerSecond;
@end
@interface NSEvent:NSObject
+(id)addGlobalMonitorForEventsMatchingMask:(NSEventMask)mask handler:(void(^)(NSEvent*))handler;
+(id)addLocalMonitorForEventsMatchingMask:(NSEventMask)mask handler:(NSEvent*(^)(NSEvent*))handler;
+(void)removeMonitor:(id)token;
+(NSPoint)mouseLocation;
+(NSUInteger)pressedMouseButtons;
+(double)doubleClickInterval;
-(NSUInteger)type;
-(NSInteger)buttonNumber;
-(double)scrollingDeltaX;
-(double)scrollingDeltaY;
-(BOOL)hasPreciseScrollingDeltas;
@end
@interface NSWindow:NSObject
-(instancetype)initWithContentRect:(NSRect)r styleMask:(NSUInteger)style backing:(NSUInteger)backing defer:(BOOL)delay;
-(void)setReleasedWhenClosed:(BOOL)b;
-(void)setTitle:(NSString*)s;
-(void)setDelegate:(id)d;
-(void)setHasShadow:(BOOL)b;
-(void)setBackgroundColor:(NSColor*)color;
-(void)setOpaque:(BOOL)b;
-(void)setIgnoresMouseEvents:(BOOL)b;
-(void)setLevel:(NSInteger)level;
-(void)setSharingType:(NSWindowSharingType)type;
-(void)setCollectionBehavior:(NSUInteger)policy;
-(void)setHidesOnDeactivate:(BOOL)hide;
-(void)setCanHide:(BOOL)hide;
-(void)setContentView:(NSView*)v;
-(NSView*)contentView;
-(void)center;
-(void)setFrame:(NSRect)rect display:(BOOL)d;
-(void)setFrameOrigin:(NSPoint)o;
-(NSRect)frame;
-(void)orderFrontRegardless;
-(void)makeKeyAndOrderFront:(id)sender;
-(void)orderOut:(id)sender;
-(BOOL)isVisible;
-(BOOL)isMiniaturized;
-(void)deminiaturize:(id)sender;
-(double)backingScaleFactor;
-(NSPoint)mouseLocationOutsideOfEventStream;
@end
@interface NSAlert:NSObject
-(void)setMessageText:(NSString*)s;
-(void)setInformativeText:(NSString*)s;
-(void)addButtonWithTitle:(NSString*)s;
-(NSInteger)runModal;
@end
@interface SMAppService:NSObject
+(SMAppService*)mainAppService;
+(void)openSystemSettingsLoginItems;
-(NSInteger)status;
-(BOOL)registerAndReturnError:(NSError**)err;
-(BOOL)unregisterAndReturnError:(NSError**)err;
@end
#endif

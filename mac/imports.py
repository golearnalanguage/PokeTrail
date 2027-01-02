"""Link-time imports of public system APIs when cross-building without an Apple SDK.
On macOS use the real SDK via build-mac.sh. No framework code is bundled."""
from pathlib import Path
out=Path(__file__).resolve().parents[1]/'bin'/'mac-imports'
out.mkdir(exist_ok=True,parents=True)
def dylib(name,path,classes='',functions='',globals=''):
    exports=['_OBJC_'+kind+'_$_'+c for c in classes.split() for kind in ('CLASS','METACLASS')]
    exports+=['_'+c for c in (functions+' '+globals).split()]
    platforms='[ x86_64-macos, arm64-macos ]'
    text=("--- !tapi-tbd\ntbd-version: 4\ntargets: "+platforms+"\ninstall-name: '"+path+"'\n"
          +"exports:\n  - targets: "+platforms+"\n    symbols: [ "+', '.join("'"+x+"'" for x in exports)+" ]\n...\n")
    (out/('lib'+name+'.tbd')).write_text(text,encoding='ascii')
def framework(name,rev,**kw):
    dylib(name,f'/System/Library/Frameworks/{name}.framework/Versions/{rev}/{name}',**kw)
dylib('objc','/usr/lib/libobjc.A.dylib',classes='NSObject',functions="""
_objc_empty_cache objc_msgSend objc_msgSendSuper2 objc_msgSend_stret objc_msgSendSuper2_stret
objc_retain objc_release objc_storeStrong objc_autorelease objc_retainBlock objc_autoreleaseReturnValue
objc_alloc objc_alloc_init objc_opt_new objc_retainAutorelease objc_retainAutoreleaseReturnValue
objc_retainAutoreleasedReturnValue objc_unsafeClaimAutoreleasedReturnValue objc_autoreleasePoolPush
objc_autoreleasePoolPop objc_destroyWeak objc_loadWeakRetained objc_initWeak objc_storeWeak objc_copyWeak
objc_moveWeak objc_opt_self objc_opt_respondsToSelector objc_opt_class objc_opt_isKindOfClass
objc_exception_throw objc_begin_catch objc_end_catch objc_exception_rethrow __objc_personality_v0
""")
dylib('z','/usr/lib/libz.1.dylib',functions='uncompress')
framework('AppKit','C',classes="""NSApplication NSPanel NSWindow NSColor NSView NSImage NSCursor NSGraphicsContext
NSStatusBar NSMenu NSMenuItem NSScreen NSEvent NSButton NSFont NSAlert NSWorkspace NSTextField NSSlider NSRunningApplication""",
 globals="""NSWorkspaceDidActivateApplicationNotification NSWorkspaceWillSleepNotification NSWorkspaceDidWakeNotification NSWorkspaceSessionDidResignActiveNotification
 NSWorkspaceSessionDidBecomeActiveNotification NSWorkspaceScreensDidSleepNotification NSWorkspaceScreensDidWakeNotification""")
framework('Foundation','C',classes="""NSAutoreleasePool NSString NSRunLoop NSNotificationCenter NSProcessInfo NSBundle
 NSArray NSData NSUserDefaults NSDictionary NSNumber NSTimer NSURL NSDate NSFileManager NSTask
 NSURLRequest NSURLSession NSURLSessionConfiguration NSOperationQueue""", functions="NSHomeDirectory", globals='NSRunLoopCommonModes NSDefaultRunLoopMode')
framework('Security','A',functions='SecKeyCreateWithData SecKeyVerifySignature',
 globals='kSecAttrKeyType kSecAttrKeyTypeRSA kSecAttrKeyClass kSecAttrKeyClassPublic kSecKeyAlgorithmRSASignatureMessagePSSSHA256')
framework('CoreFoundation','A',functions='CFRelease',globals='__CFConstantStringClassReference kCFBooleanTrue kCFBooleanFalse')
framework('CoreGraphics','A',functions="""
CGContextSaveGState CGContextRestoreGState CGContextTranslateCTM CGContextScaleCTM CGContextSetAlpha
CGContextSetRGBFillColor CGContextSetRGBStrokeColor CGContextSetLineWidth CGContextSetLineCap CGContextSetLineJoin
CGContextSetMiterLimit CGContextFillEllipseInRect CGContextStrokeEllipseInRect CGContextBeginPath CGContextMoveToPoint
CGContextAddLineToPoint CGContextClosePath CGContextFillPath CGContextStrokePath CGContextDrawImage CGContextClearRect
CGBitmapContextCreate CGContextRelease
CGContextSetInterpolationQuality CGContextFillRect CGDataProviderCreateWithData CGDataProviderRelease
CGColorSpaceCreateDeviceRGB CGColorSpaceCreateWithName CGColorSpaceRelease CGImageCreate CGImageRelease
CGWindowListCopyWindowInfo CGDisplayHideCursor CGDisplayShowCursor CGMainDisplayID CGWindowLevelForKey CGCursorIsVisible
CGImageGetWidth CGImageGetHeight CGImageGetDataProvider CGDataProviderCopyData
""",globals='kCGColorSpaceSRGB kCGWindowOwnerName kCGWindowAlpha kCGWindowBounds')
framework('ServiceManagement','A',classes='SMAppService')

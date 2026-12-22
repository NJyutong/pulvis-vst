#include "editor_view.hpp"
#include "licensing/license.hpp"
#include "runtime_library.hpp"
#include <cstring>
#import <AppKit/AppKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

namespace {
NSString* stringFromWide(const wchar_t* text) {
    return [[NSString alloc] initWithBytes:text length:std::wcslen(text)*sizeof(wchar_t)
                                 encoding:NSUTF32LittleEndianStringEncoding];
}
std::wstring wideString(NSString* text) {
    NSData* bytes=[text dataUsingEncoding:NSUTF32LittleEndianStringEncoding];
    if(!bytes.length || bytes.length%sizeof(wchar_t)) return {};
    std::wstring result(bytes.length/sizeof(wchar_t),0);
    std::memcpy(result.data(),bytes.bytes,bytes.length);
    return result;
}
NSURL* singleWave(NSPasteboard* board) {
    NSArray* files=[board readObjectsForClasses:@[[NSURL class]]
                                        options:@{NSPasteboardURLReadingFileURLsOnlyKey:@YES}];
    if(files.count!=1) return nil;
    NSURL* file=files.firstObject;
    return [file.pathExtension.lowercaseString isEqualToString:@"wav"]?file:nil;
}
}

// Each product has its own Objective-C class name, even when a host loads
// several VST3s and their AU wrappers together.
@interface PULVIS_PANEL : NSView <NSTextFieldDelegate> {
    pulvis::EditorEvents* owner;
    NSTimer* timer;
    NSTrackingArea* tracking;
    NSTextField* entry;
    int entryParam;
    double wheelRemainder;
    NSPoint wheelPosition;
    NSTimeInterval lastRefresh;
}
- (void)start:(pulvis::EditorEvents*)events acceptsFiles:(BOOL)files;
- (void)detach;
- (void)openEntry:(int)parameter x:(int)x y:(int)y value:(NSString*)value;
@end

@implementation PULVIS_PANEL
- (BOOL)isFlipped { return YES; }
- (BOOL)isOpaque { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent*)event { return YES; }
- (void)start:(pulvis::EditorEvents*)events acceptsFiles:(BOOL)files {
    owner=events;
    owner->preferences();
    if(files) [self registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
    [NSWorkspace.sharedWorkspace.notificationCenter addObserver:self selector:@selector(preferencesChanged:)
        name:NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification object:nil];
    timer=[NSTimer timerWithTimeInterval:1./60 target:self selector:@selector(tick:) userInfo:nil repeats:YES];
    [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
}
- (void)preferencesChanged:(NSNotification*)notification {
    if(owner) owner->preferences();
    self.needsDisplay=YES;
}
- (void)tick:(NSTimer*)current {
    if(!owner) return;
    const auto now=NSProcessInfo.processInfo.systemUptime;
    if(now-lastRefresh>=.03) {
        lastRefresh=now;
        owner->refresh();
    }
    if(owner && owner->animating()) self.needsDisplay=YES;
}
- (void)drawRect:(NSRect)dirty {
    if(!owner) return;
    const auto size=self.bounds.size;
    owner->paint(NSGraphicsContext.currentContext.CGContext,int(std::lround(size.width)),int(std::lround(size.height)));
}
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if(tracking) [self removeTrackingArea:tracking];
    tracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingMouseEnteredAndExited|
        NSTrackingMouseMoved|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect owner:self userInfo:nil];
    [self addTrackingArea:tracking];
}
- (NSPoint)logicalPoint:(NSPoint)location {
    NSPoint pt=[self convertPoint:location fromView:nil];
    const auto size=self.bounds.size;
    return NSMakePoint(std::round(pt.x*800/std::max(1.,size.width)),std::round(pt.y*480/std::max(1.,size.height)));
}
- (void)closeEntry:(BOOL)commit {
    if(!entry) return;
    NSTextField* field=entry;
    entry=nil;
    field.delegate=nil;
    NSString* value=field.stringValue;
    [field removeFromSuperview];
    if(commit && owner && value.length<128) owner->commitEntry(entryParam,wideString(value));
    self.needsDisplay=YES;
}
- (void)openEntry:(int)parameter x:(int)x y:(int)y value:(NSString*)value {
    [self closeEntry:NO];
    const double sx=self.bounds.size.width/800.,sy=self.bounds.size.height/480.;
    entryParam=parameter;
    entry=[[NSTextField alloc] initWithFrame:NSMakeRect((x-45)*sx,(y-12)*sy,90*sx,24*sy)];
    entry.font=[NSFont monospacedSystemFontOfSize:std::max(10.,13*sy) weight:NSFontWeightRegular];
    entry.alignment=NSTextAlignmentCenter;
    entry.stringValue=value;
    entry.delegate=self;
    [self addSubview:entry];
    [self.window makeFirstResponder:entry];
    [entry selectText:self];
}
- (BOOL)control:(NSControl*)control textView:(NSTextView*)field doCommandBySelector:(SEL)command {
    if(command!=@selector(insertNewline:) && command!=@selector(cancelOperation:)) return NO;
    entry.stringValue=field.string;
    [self closeEntry:command==@selector(insertNewline:)];
    [self.window makeFirstResponder:self];
    return YES;
}
- (void)controlTextDidEndEditing:(NSNotification*)notification {
    if(notification.object==entry) [self closeEntry:NO];
}
- (void)mouseDown:(NSEvent*)event {
    if(!owner) return;
    [self closeEntry:NO];
    [self.window makeFirstResponder:self];
    const auto p=[self logicalPoint:event.locationInWindow];
    if(event.modifierFlags & NSEventModifierFlagControl) owner->rightClick(p.x,p.y);
    else if(event.clickCount==2) owner->resetAt(p.x,p.y);
    else owner->down(p.x,p.y,(event.modifierFlags & NSEventModifierFlagOption)!=0);
    self.needsDisplay=YES;
}
- (void)rightMouseDown:(NSEvent*)event {
    [self closeEntry:NO];
    const auto p=[self logicalPoint:event.locationInWindow];
    if(owner) owner->rightClick(p.x,p.y);
    self.needsDisplay=YES;
}
- (void)mouseMoved:(NSEvent*)event {
    const auto p=[self logicalPoint:event.locationInWindow];
    if(owner) owner->movePointer(p.x,p.y,(event.modifierFlags & NSEventModifierFlagShift)!=0);
    self.needsDisplay=YES;
}
- (void)mouseDragged:(NSEvent*)event { [self mouseMoved:event]; }
- (void)mouseExited:(NSEvent*)event {
    if(owner) owner->leavePointer();
    self.needsDisplay=YES;
}
- (void)mouseUp:(NSEvent*)event {
    const auto p=[self logicalPoint:event.locationInWindow];
    if(owner) owner->releasePointer(p.x,p.y);
    self.needsDisplay=YES;
}
- (void)scrollWheel:(NSEvent*)event {
    if(!owner || event.momentumPhase!=NSEventPhaseNone) return;
    const auto p=[self logicalPoint:event.locationInWindow];
    if(event.phase==NSEventPhaseBegan || !NSEqualPoints(p,wheelPosition)) wheelRemainder=0;
    wheelPosition=p;
    wheelRemainder+=event.scrollingDeltaY/(event.hasPreciseScrollingDeltas?10.:1.);
    const double steps=std::trunc(wheelRemainder);
    if(steps==0) return;
    wheelRemainder-=steps;
    owner->wheel(p.x,p.y,steps,(event.modifierFlags & NSEventModifierFlagShift)!=0);
    self.needsDisplay=YES;
}
- (void)keyDown:(NSEvent*)event {
    if(event.keyCode==53 && owner && owner->escape()) { self.needsDisplay=YES; return; }
    [super keyDown:event];
}
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
    return owner && singleWave(sender.draggingPasteboard)?NSDragOperationCopy:NSDragOperationNone;
}
- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    NSURL* file=singleWave(sender.draggingPasteboard);
    if(!owner || !file) return NO;
    const auto p=[self logicalPoint:sender.draggingLocation];
    owner->dropFile(p.x,p.y,wideString(file.path));
    self.needsDisplay=YES;
    return YES;
}
- (void)detach {
    [timer invalidate]; timer=nil;
    [NSWorkspace.sharedWorkspace.notificationCenter removeObserver:self];
    [self unregisterDraggedTypes];
    [self closeEntry:NO];
    owner=nullptr;
    [self removeFromSuperview];
}
@end

namespace pulvis {
using namespace Steinberg;
EditorView::EditorView(double& width,const wchar_t*,bool files):logicalWidth(width),acceptsFiles(files) {
    const int w=std::clamp(int(std::lround(width)),panel::metric::minWidth,panel::metric::maxWidth);
    rect=ViewRect(0,0,w,w*3/5);
}
tresult PLUGIN_API EditorView::isPlatformTypeSupported(FIDString name) {
    return name && !std::strcmp(name,kPlatformTypeNSView)?kResultTrue:kResultFalse;
}
tresult PLUGIN_API EditorView::attached(void* parent,FIDString name) {
    if(!parent || native || isPlatformTypeSupported(name)!=kResultTrue) return kResultFalse;
    auto view=[[PULVIS_PANEL alloc] initWithFrame:NSMakeRect(0,0,rect.getWidth(),rect.getHeight())];
    if(!view) return kResultFalse;
    native=(__bridge_retained void*)view;
    [view start:this acceptsFiles:acceptsFiles];
    [(__bridge NSView*)parent addSubview:view];
    const auto result=CPluginView::attached(parent,name);
    if(result!=kResultTrue) removedFromParent();
    return result;
}
void EditorView::removedFromParent() {
    if(!native) return;
    PULVIS_PANEL* view=(__bridge_transfer PULVIS_PANEL*)native;
    native=nullptr;
    [view detach];
    finish();
}
tresult PLUGIN_API EditorView::onSize(ViewRect* area) {
    if(!area || area->getWidth()<=0 || area->getHeight()<=0) return kInvalidArgument;
    const int w=area->getWidth(),h=area->getHeight();
    if(w>=panel::metric::minWidth && w<=panel::metric::maxWidth && std::abs(h-w*3/5)<=1)
        logicalWidth=w;
    [(__bridge PULVIS_PANEL*)native setFrameSize:NSMakeSize(w,h)];
    redraw();
    return CPluginView::onSize(area);
}
void EditorView::redraw() { [(__bridge PULVIS_PANEL*)native setNeedsDisplay:YES]; }
void EditorView::openNumeric(int id,int x,int y,const std::wstring& value) {
    [(__bridge PULVIS_PANEL*)native openEntry:id x:x y:y value:stringFromWide(value.c_str())];
}
std::wstring chooseMacWave(int language) {
    NSOpenPanel* picker=[NSOpenPanel openPanel];
    picker.title=stringFromWide(panel::localized(language,L"Load or relink sample",L"载入或重新定位采样",L"Загрузить или найти сэмпл"));
    picker.canChooseDirectories=NO;
    picker.allowsMultipleSelection=NO;
    picker.allowedContentTypes=@[UTTypeWAV];
    return [picker runModal]==NSModalResponseOK?wideString(picker.URL.path):std::wstring{};
}
namespace licensing {
std::string clipboardCode(){
    NSString* text=[[NSPasteboard generalPasteboard] stringForType:NSPasteboardTypeString];
    if(!text||text.length>64)return {};
    const char* value=[text UTF8String];
    return value?value:"";
}
bool copyBinding(const std::string& value) {
    auto board=[NSPasteboard generalPasteboard];
    [board clearContents];
    return [board setString:[NSString stringWithUTF8String:value.c_str()] forType:NSPasteboardTypeString];
}
std::filesystem::path pickCertificate(int language) {
    NSOpenPanel* picker=[NSOpenPanel openPanel];
    picker.title=stringFromWide(panel::localized(language,L"Import license",L"导入授权证书",L"Импорт лицензии"));
    picker.canChooseDirectories=NO;
    picker.allowsMultipleSelection=NO;
    return [picker runModal]==NSModalResponseOK ? std::filesystem::path(picker.URL.fileSystemRepresentation) : std::filesystem::path{};
}
void openTerms(int language) {
    auto file=runtime::resources()/"licenses"/(language==1?"LICENSE.zh-CN.txt":language==2?"LICENSE.ru.txt":"Pulvis-PSAL-1.0.txt");
    [[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:file.c_str()]]];
}
void contact(){[[NSWorkspace sharedWorkspace] openURL:[NSURL URLWithString:[NSString stringWithUTF8String:contactURL]]];}
}
}

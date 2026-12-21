// Run on the main thread of the macOS CI runner, once per installed VST3.
// The AU wrapper embeds a byte-for-byte copy checked by verify-macos.sh.
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/plugprovider.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include <iostream>
#include <stdexcept>
#import <AppKit/AppKit.h>
#import <AudioUnit/AUCocoaUIView.h>
#import <AudioToolbox/AudioToolbox.h>

namespace {
using namespace Steinberg;
using namespace Steinberg::Vst;
void expect(bool pass,const char* why) {
    if(!pass) throw std::runtime_error(why);
}

void click(NSView* panel,double x,double y) {
    auto point=[panel convertPoint:NSMakePoint(x*panel.bounds.size.width/800.,
        y*panel.bounds.size.height/480.) toView:nil];
    for(auto type:{NSEventTypeLeftMouseDown,NSEventTypeLeftMouseUp}) {
        auto event=[NSEvent mouseEventWithType:type location:point modifierFlags:0
            timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:panel.window.windowNumber
            context:nil eventNumber:1 clickCount:1 pressure:1];
        if(type==NSEventTypeLeftMouseDown) [panel mouseDown:event];
        else [panel mouseUp:event];
    }
}

void snapshot(NSView* panel,NSString* prefix,int index) {
    [panel displayIfNeeded];
    auto bitmap=[panel bitmapImageRepForCachingDisplayInRect:panel.bounds];
    [panel cacheDisplayInRect:panel.bounds toBitmapImageRep:bitmap];
    NSData* png=[bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    NSString* path=[NSString stringWithFormat:@"%@-%d.png",prefix,index];
    expect(png.length>4096 && [png writeToFile:path atomically:YES],"editor snapshot");
}

void exercise(IEditController& controller,const std::string& product,NSString* prefix) {
    auto editor=owned(controller.createView(ViewType::kEditor));
    expect(editor && editor->canResize()==kResultTrue,"missing resizable editor");
    NSWindow* window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,800,480)
        styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
    window.releasedWhenClosed=NO;
    NSView* parent=window.contentView;
    expect(editor->attached((__bridge void*)parent,kPlatformTypeNSView)==kResultTrue,"attach");
    NSView* panel=parent.subviews.firstObject;
    expect(panel && panel.isFlipped,"native view");
    const bool fx=product.find("Freeze")!=std::string::npos;
    const bool sample=product.find("Sample")!=std::string::npos;
    // Freeze, Sample slot 2 or Osc Hold use the same IDs and hit areas on Windows.
    const ParamID id=fx?9:sample?5:14;
    const double initial=controller.getParamNormalized(id);
    click(panel,fx?75:sample?100:180,245);
    expect(controller.getParamNormalized(id)!=initial,"mouse gesture did not edit parameter");
    int index=0;
    for(int w:{800,680,1400}) {
        ViewRect size(0,0,w,w*3/5);
        expect(editor->checkSizeConstraint(&size)==kResultTrue && size.getWidth()==w,"size constraint");
        [window setContentSize:NSMakeSize(w,w*3/5)];
        expect(editor->onSize(&size)==kResultTrue && panel.bounds.size.width==w &&
               panel.bounds.size.height==w*3/5,"resize");
        click(panel,460+index*50,64);
        snapshot(panel,prefix,index++);
        click(panel,fx?690:725,18);
    }
    click(panel,770,20);
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.25]];
    snapshot(panel,prefix,index);
    click(panel,610,65);
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.25]];
    snapshot(panel,prefix,index+1);
    expect(editor->removed()==kResultTrue && !panel.superview,"detach");
    [window close];
}
// Load each AU in its own process to test the wrapper, its Cocoa factory
// and its private VST3 without relying on a previously loaded VST3 class.
UInt32 code(const std::string& value) {
    expect(value.size()==4,"expected four-character AU code");
    UInt32 result=0;
    for(unsigned char c:value) result=(result<<8)|c;
    return result;
}
int runAU(const char* type,const char* subtype,const char* prefix) {
    AudioComponentDescription spec{code(type),code(subtype),code("Plvs"),0,0};
    auto component=AudioComponentFindNext(nullptr,&spec);
    AudioUnit unit=nullptr;
    expect(component && AudioComponentInstanceNew(component,&unit)==noErr,"AU instantiation");
    @autoreleasepool {
        AudioUnitCocoaViewInfo info{};
        UInt32 size=sizeof(info);
        expect(AudioUnitGetProperty(unit,kAudioUnitProperty_CocoaUI,kAudioUnitScope_Global,0,
                                    &info,&size)==noErr,"AU Cocoa information");
        NSURL* url=CFBridgingRelease(info.mCocoaAUViewBundleLocation);
        NSString* className=CFBridgingRelease(info.mCocoaAUViewClass[0]);
        NSBundle* bundle=[NSBundle bundleWithURL:url];
        Class factoryClass=NSClassFromString(className);
        if(!factoryClass) factoryClass=[bundle classNamed:className];
        id<AUCocoaUIBase> factory=[[factoryClass alloc] init];
        NSView* wrapper=[factory uiViewForAudioUnit:unit withSize:NSMakeSize(800,480)];
        expect(wrapper!=nil,"AU Cocoa editor");
        NSWindow* window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,1000,600)
            styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
        window.releasedWhenClosed=NO;
        [window.contentView addSubview:wrapper];
        wrapper.frame=NSMakeRect(0,0,1000,600);
        NSView* panel=wrapper.subviews.firstObject;
        expect(panel && panel.isFlipped && panel.bounds.size.width==1000 &&
               panel.bounds.size.height==600,"AU embedded view resize");
        NSString* path=[NSString stringWithUTF8String:prefix];
        snapshot(panel,path,0);
        click(panel,770,20);
        [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.25]];
        snapshot(panel,path,1);
        click(panel,610,65);
        [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.25]];
        snapshot(panel,path,2);
        [wrapper removeFromSuperview];
        [window close];
    }
    expect(AudioComponentInstanceDispose(unit)==noErr,"AU disposal");
    std::cout<<"PASS AU Cocoa "<<subtype<<"\n";
    return 0;
}
int run(const char* path,const char* prefix) {
    HostApplication host;
    PluginContextFactory::instance().setPluginContext(&host);
    std::string error;
    auto module=VST3::Hosting::Module::create(path,error);
    expect(bool(module),error.c_str());
    for(const auto& info:module->getFactory().classInfos()) {
        if(info.category()!=kVstAudioEffectClass) continue;
        PlugProvider provider(module->getFactory(),info,true);
        expect(provider.initialize() && provider.getControllerPtr(),"controller init");
        exercise(*provider.getControllerPtr(),info.name(),[NSString stringWithUTF8String:prefix]);
        std::cout<<"PASS AppKit "<<info.name()<<"\n";
        return 0;
    }
    throw std::runtime_error("missing audio class");
}
}
int main(int argc,char** argv) {
    @autoreleasepool {
        if(argc!=3 && argc!=4) return 2;
        [NSApplication sharedApplication];
        try { return argc==4?runAU(argv[1],argv[2],argv[3]):run(argv[1],argv[2]); }
        catch(const std::exception& e) { std::cerr<<e.what()<<"\n"; return 1; }
    }
}

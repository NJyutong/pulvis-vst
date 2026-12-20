#include "canvas.hpp"
#import <AppKit/AppKit.h>

namespace pulvis::panel {
bool reduceMotion() {
    return NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
}

static CGRect rectangle(Bounds b) {
    return CGRectMake(b.left,b.top,b.right-b.left,b.bottom-b.top);
}
static CGRect ellipseRect(Oval o) {
    return CGRectMake(o.center.x-o.rx,o.center.y-o.ry,2*o.rx,2*o.ry);
}
bool Canvas::begin(void* target,int width,int height) {
    if(!target || width<=0 || height<=0) return false;
    context=static_cast<CGContextRef>(target);
    CGContextSaveGState(context);
    CGContextScaleCTM(context,width/800.,height/480.);
    CGContextSetShouldAntialias(context,true);
    CGContextSetLineJoin(context,kCGLineJoinRound);
    CGContextBeginPath(context);
    return true;
}
void Canvas::end() {
    CGContextRestoreGState(context);
    context=nullptr;
}
void Canvas::pushClip(Bounds bounds) {
    CGContextSaveGState(context);
    CGContextClipToRect(context,rectangle(bounds));
}
void Canvas::popClip() { CGContextRestoreGState(context); }
void Canvas::pushOffset(float y) {
    CGContextSaveGState(context);
    CGContextTranslateCTM(context,0,y);
}
void Canvas::popOffset() { CGContextRestoreGState(context); }
bool Canvas::beginSheet(float opacity) {
    if(opacity>=1) return false;
    CGContextSaveGState(context);
    CGContextSetAlpha(context,opacity);
    CGContextBeginTransparencyLayer(context,nullptr);
    return true;
}
void Canvas::endSheet() {
    CGContextEndTransparencyLayer(context);
    CGContextRestoreGState(context);
}
void Canvas::paintPath(Paint p,float width,int style) {
    if(width>0) {
        CGContextSetLineWidth(context,width);
        CGContextSetLineCap(context,style==1 || style==2?kCGLineCapRound:kCGLineCapButt);
        const CGFloat pattern[]={style==2?1.2*width:5.*width,style==2?width:4.*width};
        CGContextSetLineDash(context,0,pattern,style>=2?2:0);
    }
    if(p.height>0) {
        const CGFloat stops[]={0,.52,1};
        CGFloat rgba[12]{};
        int i=0;
        for(auto c:{p.top,p.color,p.bottom}) {
            rgba[i++]=GetRValue(c)/255.;
            rgba[i++]=GetGValue(c)/255.;
            rgba[i++]=GetBValue(c)/255.;
            rgba[i++]=p.alpha;
        }
        auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        auto gradient=CGGradientCreateWithColorComponents(space,rgba,stops,3);
        CGColorSpaceRelease(space);
        if(gradient) {
            CGContextSaveGState(context);
            if(width>0) CGContextReplacePathWithStrokedPath(context);
            CGContextClip(context);
            CGContextDrawLinearGradient(context,gradient,CGPointMake(0,p.y),CGPointMake(0,p.y+p.height),
                kCGGradientDrawsBeforeStartLocation|kCGGradientDrawsAfterEndLocation);
            CGContextRestoreGState(context);
            CGGradientRelease(gradient);
            return;
        }
    }
    const CGFloat r=GetRValue(p.color)/255.,g=GetGValue(p.color)/255.,b=GetBValue(p.color)/255.;
    if(width>0) {
        CGContextSetRGBStrokeColor(context,r,g,b,p.alpha);
        CGContextStrokePath(context);
    } else {
        CGContextSetRGBFillColor(context,r,g,b,p.alpha);
        CGContextFillPath(context);
    }
}
void Canvas::FillRectangle(Bounds bounds,Paint paint) {
    CGContextAddRect(context,rectangle(bounds));
    paintPath(paint);
}
void Canvas::FillRoundedRectangle(RoundedBox box,Paint paint) {
    DrawRoundedRectangle(box,paint,0);
}
void Canvas::DrawRoundedRectangle(RoundedBox box,Paint paint,float width,int style) {
    const auto r=rectangle(box.rect);
    if(r.size.width<=0 || r.size.height<=0) return;
    auto shape=CGPathCreateWithRoundedRect(r,std::clamp<double>(box.rx,0,r.size.width/2),
                                           std::clamp<double>(box.ry,0,r.size.height/2),nullptr);
    CGContextAddPath(context,shape);
    CGPathRelease(shape);
    paintPath(paint,width,style);
}
void Canvas::FillEllipse(Oval oval,Paint paint) { DrawEllipse(oval,paint,0); }
void Canvas::DrawEllipse(Oval oval,Paint paint,float width) {
    CGContextAddEllipseInRect(context,ellipseRect(oval));
    paintPath(paint,width);
}
void Canvas::DrawLine(Point a,Point b,Paint paint,float width,int style) {
    CGContextMoveToPoint(context,a.x,a.y);
    CGContextAddLineToPoint(context,b.x,b.y);
    paintPath(paint,width,style);
}
void Canvas::path(const Point* points,int count,Paint paint,float width,int style) {
    if(count<2) return;
    CGContextMoveToPoint(context,points[0].x,points[0].y);
    for(int i=1;i<count;++i) CGContextAddLineToPoint(context,points[i].x,points[i].y);
    if(width<=0) CGContextClosePath(context);
    paintPath(paint,width,style);
}

static NSString* label(const wchar_t* text) {
    return [[NSString alloc] initWithBytes:text length:std::wcslen(text)*sizeof(wchar_t)
                                 encoding:NSUTF32LittleEndianStringEncoding];
}
static NSFont* font(Face face) {
    constexpr CGFloat sizes[]={20,14,13,12,12,13,12,28,16,12,13,14};
    const auto size=sizes[size_t(face)];
    if(face==Face::readout || face==Face::readoutLarge)
        return [NSFont monospacedSystemFontOfSize:size weight:NSFontWeightRegular];
    const bool bold=face==Face::brand || face==Face::wordmark || face==Face::bold12 || face==Face::bold13;
    const bool regular=face==Face::help || face==Face::regular16 || face==Face::regular14;
    return [NSFont systemFontOfSize:size weight:bold?NSFontWeightBold:regular?NSFontWeightRegular:NSFontWeightSemibold];
}
float Canvas::measure(Face face,const wchar_t* value) {
    if(!value || !*value) return 0;
    return [label(value) sizeWithAttributes:@{NSFontAttributeName:font(face)}].width;
}
void Canvas::drawText(Face face,float x,float y,const wchar_t* value,COLORREF c,UINT align) {
    if(!value || !*value) return;
    NSString* str=label(value);
    NSColor* inkColor=[NSColor colorWithSRGBRed:GetRValue(c)/255. green:GetGValue(c)/255.
                                            blue:GetBValue(c)/255. alpha:1];
    NSDictionary* attributes=@{NSFontAttributeName:font(face),NSForegroundColorAttributeName:inkColor};
    const auto size=[str sizeWithAttributes:attributes];
    if(align==TA_CENTER) x-=size.width*.5;
    else if(align==TA_RIGHT) x-=size.width;
    const float offset=face==Face::brand||face==Face::wordmark?2.f:
        face==Face::readout?0.f:face==Face::smallLabel||face==Face::bold12?1.5f:1.f;
    [str drawAtPoint:NSMakePoint(x,y-size.height*.5-offset) withAttributes:attributes];
}
}

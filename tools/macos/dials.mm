// SPDX-License-Identifier: MPL-2.0
#import "cluster.hpp"
#include "nbt/navigation/glyph.hpp"
#include <algorithm>
#include <cmath>

namespace preview {
namespace {
using namespace nbt::navigation;
// Instrument coordinates in the 1600-wide reference, cropped above the binnacle.
constexpr CGFloat hub=612;
constexpr unsigned white=0xfffcf6, lcd=0xf5fbff;
NSColor *ink(unsigned rgb, CGFloat a=1) {
    return [NSColor colorWithSRGBRed:((rgb>>16)&255)/255.0 green:((rgb>>8)&255)/255.0
                                 blue:(rgb&255)/255.0 alpha:a];
}
NSPoint polar(CGFloat cx,CGFloat cy,CGFloat r,CGFloat deg){
    const CGFloat a=deg*M_PI/180;
    return NSMakePoint(cx+r*cos(a),cy+r*sin(a));
}
void line(NSPoint a, NSPoint b, CGFloat w, NSColor *c) {
    auto path=[NSBezierPath bezierPath];
    [path moveToPoint:a];[path lineToPoint:b];path.lineWidth=w;[c setStroke];[path stroke];
}
void arc(CGFloat x,CGFloat y,CGFloat r,CGFloat a,CGFloat b,CGFloat w,NSColor *c) {
    auto p=[NSBezierPath bezierPath];
    [p appendBezierPathWithArcWithCenter:NSMakePoint(x,y) radius:r startAngle:a endAngle:b clockwise:NO];
    p.lineWidth=w;[c setStroke];[p stroke];
}
void fill(std::initializer_list<NSPoint> points,NSColor *c){
    auto p=[NSBezierPath bezierPath];
    for(auto pt:points){
        if(p.isEmpty)[p moveToPoint:pt];else [p lineToPoint:pt];
    }
    [p closePath];[c setFill];[p fill];
}
void disc(CGFloat x,CGFloat y,CGFloat r,unsigned top,unsigned base) {
    auto path=[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(x-r,y-r,2*r,2*r)];
    NSGradient *g=[[NSGradient alloc] initWithStartingColor:ink(top) endingColor:ink(base)];
    [g drawInBezierPath:path angle:90];
}
void glow(CGFloat x,CGFloat y,CGFloat r,unsigned color,CGFloat alpha) {
    NSGradient *g=[[NSGradient alloc] initWithStartingColor:ink(color,alpha) endingColor:ink(color,0)];
    [g drawFromCenter:{x,y} radius:0 toCenter:{x,y} radius:r options:0];
}
void text(NSString *s, CGFloat x, CGFloat y, CGFloat pt, unsigned col=white, CGFloat limit=220) {
    auto font=[NSFont systemFontOfSize:pt weight:NSFontWeightSemibold];
    auto attrs=@{NSFontAttributeName:font,NSForegroundColorAttributeName:ink(col)};
    constexpr CGFloat condensed=.81;
    if([s sizeWithAttributes:attrs].width*condensed>limit){
        auto end=s.length;
        NSString *base=s;
        while(end && [s sizeWithAttributes:attrs].width*condensed>limit){
            end=[base rangeOfComposedCharacterSequenceAtIndex:end-1].location;
            s=[[base substringToIndex:end] stringByAppendingString:@"…"];
        }
    }
    const NSSize size=[s sizeWithAttributes:attrs];
    [NSGraphicsContext saveGraphicsState];
    auto tr=[NSAffineTransform transform];
    [tr translateXBy:x yBy:y];[tr scaleXBy:condensed yBy:1];[tr concat];
    [s drawAtPoint:{-size.width/2,-size.height/2} withAttributes:attrs];
    [NSGraphicsContext restoreGraphicsState];
}
void rim(CGFloat x,CGFloat y,CGFloat r,bool small){
    CGFloat a=small?0:137,b=small?360:403;
    disc(x,y,r+6,0x030204,0x050405);
    disc(x,y,r-5,0x121114,0x303036);
    glow(x-56,y-80,r,0x575360,.18);
    arc(x,y,r-14,a,b,16,ink(0x040307,.56));
    arc(x,y,r,a,b,10,ink(0x09080a));
    arc(x,y,r+4,a,b,2,ink(0x65626a));
    arc(x,y,r-4,a,b,1.5,ink(0x878491));
    for(auto start:{149.,278.,351.}){
        for(int i=0;i<8;i++){
            arc(x,y,r+2,start+i*2,start+43-i*3,4,ink(0xdbe5ff,.12));
            arc(x,y,r-2,start+i*2+10,start+47-i*3,2,ink(0xc8cbde,.08));
        }
    }
    if(!small){
        disc(x,y,123,0x242128,0x0c0b10);
        disc(x,y,120,0x101014,0x232128);
        fill({{x-61,y+80},{x+61,y+80},{x+192,y+157},{x+170,y+278},
              {x-170,y+278},{x-192,y+157}},ink(0x040405));
    }
}
void needle(CGFloat x,CGFloat y,CGFloat length,CGFloat angle){
    CGFloat k=length>100?1:.76;
    glow(x,y,75*k,0xc0adcc,.48);
    disc(x,y,39*k,0x555159,0x252327);
    disc(x,y,37*k,0x040307,0x111016);
    auto point=[&](CGFloat along,CGFloat across){
        NSPoint p=polar(x,y,along,angle);
        return polar(p.x,p.y,across*k,angle+90);
    };
    line(point(-56*k,0),point(42*k,0),13*k,ink(0x070609));
    [NSGraphicsContext saveGraphicsState];
    NSShadow *shadow=[NSShadow new];
    shadow.shadowColor=ink(0xff1a00,.82);shadow.shadowBlurRadius=12*k;shadow.shadowOffset=NSZeroSize;
    [shadow set];
    fill({point(-34*k,-4.5),point(length,-2),point(length,2),point(-34*k,4.5)},ink(0xff1922));
    line(point(-32*k,-2),point(length,-1),2*k,ink(0xff684e));
    [NSGraphicsContext restoreGraphicsState];
}
void notch(CGFloat x,CGFloat y,CGFloat r,CGFloat a,CGFloat depth,CGFloat w=3){
    line(polar(x,y,r,a),polar(x,y,r-depth,a),w,ink(white));
}
void dial(CGFloat x,bool tach,unsigned value,bool known){
    rim(x,hub,250,false);
    constexpr CGFloat r=216;
    const unsigned divisions=tach?9:11,per=tach?2:3;
    auto angle=[&](unsigned i){return tach?168.+i*26.:150.+i*240./divisions;};
    CGFloat end=tach?389:390;
    if(tach){
        for(int i=0;i<3;i++)
            arc(x,hub,230,351+i*13,361+i*13,10,ink(i?0xff3926:0xffca09));
        text(@"OFF",x-145,699,21);text(@"READY",x-156,647,20);
        notch(x,hub,r,150,22);arc(x,hub,r,150,167,2.4,ink(white));
    }
    for(unsigned i=0;i<=divisions;i++){
        const CGFloat a=i==divisions?end:angle(i);
        fill({polar(x,hub,r+1,a-1),polar(x,hub,r+1,a+1),
              polar(x,hub,r-21,a+.55),polar(x,hub,r-21,a-.55)},ink(white));
        line(polar(x,hub,r+2,a),polar(x,hub,r-18,a),2.6,ink(0x19181d));
        if(!tach || (i && i<divisions)){
            NSPoint p=polar(x,hub,tach?172:166,a);
            text([NSString stringWithFormat:@"%u",i*(tach?1:30)],p.x,p.y,tach?41:34);
        }
        if(i==divisions)break;
        const CGFloat next=i+1==divisions?end:angle(i+1);
        arc(x,hub,r,a+.9,next-.9,2.5,ink(white));
        if(tach && (!i || i==8))continue;
        for(unsigned j=1;j<per;j++)notch(x,hub,r-6,a+(next-a)*j/per,9,2.3);
    }
    text(tach?@"1/min x 1000":@"km/h",x,542,21);
    const CGFloat direction=tach?(known?168+26*fmin(8.5,value/1000.):150):
                                    150+240*fmin(1.,(known?value:0)/330.);
    needle(x,hub,tach?202:207,direction);
}
void auxiliary(CGFloat x,bool oil){
    rim(x,754,103,true);
    arc(x,754,91,205,335,2.4,ink(white));
    for(int i=0;i<=6;i++)notch(x,754,91,205+i*130./6,i%3?7:17,2.5);
    text(oil?@"70":@"0",x-55,734,25);
    text(oil?@"120":@"1/2",x,699,25);
    text(oil?@"170":@"1",x+55,734,25);
    if(oil){
        text(@"°C",x,730,20);
        line({x+58,755},{x+58,772},3,ink(white));
        for(int i=0;i<3;i++)line({x+58,757.+i*5},{x+64,757.+i*5},2,ink(white));
        fill({{x+38,774},{x+46,778},{x+60,778},{x+73,772},{x+63,786},{x+45,786}},ink(white));
    }else{
        [ink(white) setFill];NSRectFill(NSMakeRect(x-61,767,15,23));
        [ink(0x121116) setFill];NSRectFill(NSMakeRect(x-59,769,11,8));
        arc(x-44,785,4,0,180,2,ink(white));
        line({x-40,786},{x-40,775},2,ink(white));line({x-40,775},{x-44,771},2,ink(white));
    }
    needle(x,793,97,oil?252:254);
}
void arcLabel(NSString *label,CGFloat x,CGFloat y,CGFloat angle,unsigned color){
    [NSGraphicsContext saveGraphicsState];
    auto tr=[NSAffineTransform transform];
    [tr translateXBy:x yBy:y];[tr rotateByDegrees:angle];[tr concat];
    text(label,0,0,16,color);
    [NSGraphicsContext restoreGraphicsState];
}
void lowerDials(NSString *gear){
    const unsigned colors[]={0x90d6ff,0x0480ce,0xff3f27};
    for(int i=0;i<3;i++){
        CGFloat x=461+i*12;
        fill({{x,794},{x+11,794},{x+28,766},{x+17,766}},ink(colors[i]));
    }
    fill({{497,794},{514,766},{525,766},{525,777},{532,766},{543,766},
          {543,794},{531,794},{531,785},{525,794},{514,794},{514,785},{508,794}},ink(white));
    constexpr CGFloat x=1122;
    glow(x,764,128,0x858698,.28);
    arc(x,hub,237,53,114,10,ink(0x5d5e59));
    arc(x,hub,241,53,131,3,ink(lcd));
    arc(x,hub,236,115,131,7,ink(0x63bfff));
    for(int i=0;i<=6;i++)notch(x,hub,242,54+10*i,i%2?10:17);
    text(@"0",1019,851,17,lcd);text(@"10",1105,870,18,lcd);
    text(@"20",1191,855,18,lcd);arcLabel(@"l/100 km",1258,832,-32,lcd);
    arcLabel(@"EfficientDynamics",957,813,40,0x8acfff);
    if(gear.length==2){
        text([gear substringFromIndex:1],1067,794,39,lcd);
        gear=[gear substringToIndex:1];
    }
    text(gear,1109,782,68,lcd);
    for(int i=0;i<3;i++){
        CGFloat y=803-i*16;
        fill({{1146,y},{1172,y},{1176,y-11},{1150,y-11}},ink(i<2?lcd:0x555750));
    }
    arc(1208,778,17,0,360,2,ink(0xb7b8ac));
    text(@"M",1208,778,22,0xdcdcce);text(@"1",1233,781,15,lcd);
}
void display(const Result &result,const nbt::gui::Telemetry &v,bool live){
    const auto &f=result.shown;
    const Glyph g=glyph(f.detail);
    if(result.state==State::Guiding && f.kind==NBT_HUD_TURN && g.count){
        // The only navigation field is the LCD that otherwise shows digital speed.
        [NSGraphicsContext saveGraphicsState];
        // Fit the whole maneuver in the speed row, including round line caps.
        const NSRect slot=NSMakeRect(720,752,72,56);
        constexpr CGFloat stroke=8, padding=4;
        const NSRect fit=NSInsetRect(slot,padding+stroke/2,padding+stroke/2);
        int left=160,right=0,top=96,bottom=0;
        for(unsigned i=0;i<g.count;i++){
            const auto &p=g.parts[i];
            left=std::min<int>(left,std::min(p[0],p[2]));
            right=std::max<int>(right,std::max(p[0],p[2]));
            top=std::min<int>(top,std::min(p[1],p[3]));
            bottom=std::max<int>(bottom,std::max(p[1],p[3]));
        }
        const CGFloat scale=std::min(NSWidth(fit)/std::max(1,right-left),
                                     NSHeight(fit)/std::max(1,bottom-top));
        NSRectClip(slot);
        auto transform=[NSAffineTransform transform];
        [transform translateXBy:NSMidX(slot) yBy:NSMidY(slot)];
        [transform scaleBy:scale];
        [transform translateXBy:-.5*(left+right) yBy:-.5*(top+bottom)];
        [transform concat];
        [ink(lcd) set];
        for(unsigned i=0;i<g.count;i++){
            const auto &p=g.parts[i];
            if(p[5]){
                NSRectFill(NSMakeRect(p[0],p[1],p[2]-p[0],p[3]-p[1]));
            }else{
                auto path=[NSBezierPath bezierPath];
                [path moveToPoint:{CGFloat(p[0]),CGFloat(p[1])}];
                [path lineToPoint:{CGFloat(p[2]),CGFloat(p[3])}];
                path.lineWidth=stroke/scale;path.lineCapStyle=NSLineCapStyleRound;
                [path stroke];
            }
        }
        [NSGraphicsContext restoreGraphicsState];
        const unsigned m=nbt_hud_number(f);
        NSString *distance=m>=1000?[NSString stringWithFormat:@"%.1f км",m/1000.]:
                                     [NSString stringWithFormat:@"%u м",m];
        text(distance,852,779,m>=10000?30:37,lcd,116);
        text([NSString stringWithUTF8String:f.label]?:@"",807,842,30,lcd,225);
    }else{
        NSString *s=@"02.05.14";
        if(live && result.state==State::Idle){
            auto date=[NSDateFormatter new];date.dateFormat=@"dd.MM.yy";
            s=[date stringFromDate:[NSDate date]];
        }
        switch(result.state){
        case State::Factory:s=@"Навигация BMW";break;
        case State::Rerouting:s=@"Пересчёт…";break;
        case State::Stale:s=@"Нет сигнала";break;
        case State::External:s=@"Приборка занята";break;
        case State::Arrived:s=@"Финиш";break;
        case State::Unknown:s=@"Нет манёвра";break;
        default:break;
        }
        text(v.hasSpeed?[NSString stringWithFormat:@"%u",v.speed]:@"—",v.speed>=100?797:812,779,54,lcd);
        text(@"km/h",874,790,21,lcd);text(s,807,842,30,lcd);
    }
    text(@"km",710,879,20,lcd);line({726,885},{918,885},2.4,ink(lcd));
    text(@"03230",734,907,30,lcd);text(@"525.3",885,907,30,lcd);
}
} // namespace
void drawCluster(const Session &s,NSRect bounds){
    [NSGraphicsContext saveGraphicsState];
    [ink(0x030304) setFill];NSRectFill(bounds);
    auto tr=[NSAffineTransform transform];
    [tr scaleXBy:bounds.size.width/clusterWidth yBy:bounds.size.height/clusterHeight];
    [tr translateXBy:0 yBy:-310];[tr concat];
    auto surround=[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(32,320,1536,793)];
    NSGradient *shine=[[NSGradient alloc] initWithStartingColor:ink(0x151417) endingColor:ink(0x030304)];
    [shine drawInBezierPath:surround angle:90];
    glow(1220,436,330,0x464658,.25);
    // Simulated lane markings in the upper telltale area, separate from guidance.
    for(int dir:{-1,1}){
        for(int i=0;i<3;i++){
            CGFloat x=807+dir*(30+13*i),y=433+20*i;
            line({x,y},{x+dir*(10.+2*i),y+16+3*i},3+2*i,ink(0xffc312));
        }
    }
    const auto &v=s.instruments;
    dial(497,false,v.speed,v.hasSpeed);dial(1122,true,s.drive.rpm,s.drive.connected);
    auxiliary(150,false);auxiliary(1460,true);
    lowerDials([NSString stringWithUTF8String:nbt::gui::gearLabel(v.gear)]);
    display(s.navigation.result,v,s.liveClock);
    [NSGraphicsContext restoreGraphicsState];
}
} // namespace preview

// SPDX-License-Identifier: MPL-2.0
#import "cluster.hpp"

@interface F82View : NSView
@property(nonatomic,assign) preview::Session *session;
@end

@implementation F82View
- (BOOL)isFlipped { return YES; }
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    preview::drawCluster(*self.session,self.bounds);
}
@end

@implementation ClusterPanel {
    F82View *_dial;
    NSSegmentedControl *_source;
    NSButton *_play, *_link, *_route, *_reroute;
    nbt::gui::Telemetry _last;
    unsigned _rpm;
    nbt::navigation::Result _result;
    bool _connected;
}
- (BOOL)canBecomeKeyWindow {return NO;}
- (BOOL)canBecomeMainWindow {return NO;}
- (NSButton *)button:(NSString *)name key:(char)key x:(CGFloat)x width:(CGFloat)w {
    NSButton *btn=[NSButton buttonWithTitle:name target:self action:@selector(action:)];
    btn.frame=NSMakeRect(x,8,w,29);
    btn.tag=key;
    btn.font=[NSFont systemFontOfSize:12 weight:NSFontWeightMedium];
    [self.contentView addSubview:btn];
    return btn;
}
- (instancetype)initWithSession:(preview::Session &)session {
    const CGFloat height=800*preview::clusterHeight/preview::clusterWidth;
    self=[super initWithContentRect:NSMakeRect(0,0,800,45+height)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskNonactivatingPanel
        backing:NSBackingStoreBuffered defer:NO];
    if(self){
        self.title=@"BMW M4   /   F82     ·     Симулятор приборки";
        self.tabbingMode=NSWindowTabbingModeDisallowed;
        self.releasedWhenClosed=NO;
        self.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        self.backgroundColor=[NSColor colorWithWhite:0.065 alpha:1];
        _dial=[[F82View alloc] initWithFrame:NSMakeRect(0,45,800,height)];
        _dial.session=&session;
        [self.contentView addSubview:_dial];
        _source=[NSSegmentedControl segmentedControlWithLabels:@[@"CarPlay",@"Android Auto",@"BMW"]
             trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(source:)];
        _source.frame=NSMakeRect(10,9,248,27);
        _source.toolTip=@"C  Сменить источник    F  Приоритет BMW";
        [self.contentView addSubview:_source];
        [self button:@"‹" key:'[' x:270 width:38].toolTip=@"[  Предыдущий манёвр";
        _play=[self button:@"Пауза" key:'y' x:307 width:78];
        _play.toolTip=@"Y  Пауза или возобновление маршрута";
        [self button:@"›" key:']' x:384 width:38].toolTip=@"]  Следующий манёвр";
        _reroute=[self button:@"Пересчёт" key:'i' x:433 width:102];
        _link=[self button:@"Нет сигнала" key:'l' x:537 width:118];
        _route=[self button:@"Завершить" key:'z' x:658 width:131];
    }
    return self;
}
- (void)source:(NSSegmentedControl *)sender {
    auto &nav=_dial.session->navigation;
    if((sender.selectedSegment==2)!=nav.factory)nav.key('f',true,false);
    if(sender.selectedSegment!=2 && (sender.selectedSegment==1)!=nav.android)
        nav.key('c',true,false);
}
- (void)action:(NSButton *)button {
    _dial.session->navigation.key(static_cast<unsigned>(button.tag),true,false);
}
- (void)refresh {
    if(!self.isVisible)return;
    const auto &s=*_dial.session;
    const auto &n=s.navigation;
    if(n.result.source!=_result.source || n.result.state!=_result.state ||
       n.result.shown.kind!=_result.shown.kind || n.result.shown.detail!=_result.shown.detail ||
       nbt_hud_number(n.result.shown)!=nbt_hud_number(_result.shown) ||
       strcmp(n.result.shown.label,_result.shown.label) || !(s.instruments==_last) ||
       _rpm!=s.drive.rpm || _connected!=s.drive.connected){
        _result=n.result;
        _rpm=s.drive.rpm;
        _last=s.instruments;
        _connected=s.drive.connected;
        [_dial setNeedsDisplay:YES];
        if(getenv("MRH_TRACE"))fprintf(stderr,"F82 visible: turn %u, %u m\n",
            n.result.shown.detail,nbt_hud_number(n.result.shown));
    }
    const NSInteger selected=n.factory?2:n.android?1:0;
    if(_source.selectedSegment!=selected)_source.selectedSegment=selected;
    _play.title=n.playing?@"Пауза":@"Пуск";
    _link.title=n.loss?@"Вернуть связь":@"Нет сигнала";
    _route.title=n.cancel?@"Начать":@"Завершить";
    _reroute.title=n.recalculating?@"Продолжить":@"Пересчёт";
}
- (void)showBeside:(NSWindow *)main help:(NSWindow *)help {
    NSRect screen=(main.screen?:NSScreen.mainScreen).visibleFrame;
    if(NSIsEmptyRect(screen))screen=NSMakeRect(0,0,1440,900);
    const CGFloat gap=10;
    NSSize cluster=self.frame.size;
    const CGFloat side=help.frame.size.width+gap;
    const CGFloat extra=main.frame.size.height-main.contentView.frame.size.height;
    const CGFloat ratio=main.contentAspectRatio.width/main.contentAspectRatio.height;
    const CGFloat maxHeight=screen.size.height-cluster.height-3*gap-extra;
    CGFloat w=fmin(main.contentView.frame.size.width,
        fmin(screen.size.width-side-2*gap,maxHeight*ratio));
    w=fmax(w,main.contentMinSize.width);
    [main setContentSize:NSMakeSize(w,w/ratio)];
    const CGFloat block=fmax(cluster.width,w);
    const CGFloat left=fmax(NSMinX(screen),NSMidX(screen)-(block+side)/2);
    const CGFloat top=fmin(NSMaxY(screen),NSMidY(screen)+(main.frame.size.height+cluster.height+gap)/2);
    [main setFrameTopLeftPoint:NSMakePoint(left+(block-w)/2,top)];
    [help setFrameTopLeftPoint:NSMakePoint(NSMaxX(screen)-help.frame.size.width-gap,top)];
    [self setFrameTopLeftPoint:NSMakePoint(left+(block-cluster.width)/2,
                                            fmax(NSMinY(screen)+cluster.height,NSMinY(main.frame)-gap))];
    [self orderFront:nil];
}
@end

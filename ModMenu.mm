// Lightweight, discreet overlay: no icon, no network, no files.
// Toggle: 3-finger tap. Panel is draggable, translucent, auto-hides.
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#include "Config.h"
#include "Hooks.h"
#include <cstring>
struct ELEntity{ float x,y,z,hp,hpMax; int kind; };
struct ELVec3{ float x,y,z; };
extern "C" int EL_CollectEntities(ELEntity* out,int max,ELVec3* localPos);
extern "C" bool EL_ProjectToScreen(ELVec3 world,float* sx,float* sy,float* depth);
extern "C" bool EL_ScreenSize(int* w,int* h);

@interface ELMenu : UIView
@property (nonatomic,strong) UISegmentedControl* tabs;
@property (nonatomic,strong) UIScrollView* body;
@property (nonatomic,strong) CAShapeLayer* espLayer;
@property (nonatomic,strong) CADisplayLink* link;
@end

static ELMenu* g_menu=nil;
static UILabel* RowLabel(NSString* t, CGFloat y, UIView* parent){
    UILabel* l=[[UILabel alloc]initWithFrame:CGRectMake(12,y,140,26)];
    l.text=t; l.textColor=UIColor.whiteColor; l.font=[UIFont systemFontOfSize:12.5 weight:UIFontWeightMedium];
    [parent addSubview:l]; return l;
}
static UISwitch* RowSwitch(CGFloat y, UIView* parent, id target, SEL sel, BOOL on){
    UISwitch* s=[[UISwitch alloc]initWithFrame:CGRectMake(188,y,51,26)];
    s.on=on; s.transform=CGAffineTransformMakeScale(0.72,0.72); s.onTintColor=[UIColor colorWithRed:0.16 green:0.62 blue:0.32 alpha:1];
    [s addTarget:target action:sel forControlEvents:UIControlEventValueChanged];
    [parent addSubview:s]; return s;
}
static UISlider* RowSlider(CGFloat y, UIView* parent, id target, SEL sel, float mn, float mx, float v){
    UISlider* s=[[UISlider alloc]initWithFrame:CGRectMake(112,y,126,26)];
    s.minimumValue=mn; s.maximumValue=mx; s.value=v;
    [s addTarget:target action:sel forControlEvents:UIControlEventValueChanged];
    [parent addSubview:s]; return s;
}

@implementation ELMenu
- (instancetype)initWithFrame:(CGRect)f{
    if((self=[super initWithFrame:f])){
        self.backgroundColor=[UIColor colorWithRed:0.07 green:0.16 blue:0.10 alpha:0.88];
        self.layer.cornerRadius=18; self.layer.borderWidth=1; self.layer.borderColor=[UIColor colorWithRed:0.85 green:0.65 blue:0.25 alpha:0.8].CGColor; self.clipsToBounds=YES; self.hidden=YES;
        _tabs=[[UISegmentedControl alloc]initWithItems:@[@"Player",@"Fight",@"ESP",@"Warp",@"Cmd"]];
        _tabs.frame=CGRectMake(8,34,234,28); _tabs.selectedSegmentTintColor=[UIColor colorWithRed:0.72 green:0.12 blue:0.16 alpha:1]; [_tabs setTitleTextAttributes:@{NSForegroundColorAttributeName:UIColor.whiteColor,NSFontAttributeName:[UIFont systemFontOfSize:11 weight:UIFontWeightSemibold]} forState:UIControlStateNormal]; _tabs.selectedSegmentIndex=0;
        [_tabs addTarget:self action:@selector(rebuild) forControlEvents:UIControlEventValueChanged];
        [self addSubview:_tabs];
        _body=[[UIScrollView alloc]initWithFrame:CGRectMake(0,66,250,218)];
        [self addSubview:_body];
        UILabel* credit=[[UILabel alloc]initWithFrame:CGRectMake(0,322,280,22)];
        credit.text=@"🎄 © mbinhle7979 🎄";
        credit.textAlignment=NSTextAlignmentCenter;
        credit.textColor=[UIColor colorWithWhite:1 alpha:0.55];
        credit.font=[UIFont systemFontOfSize:11 weight:UIFontWeightSemibold];
        [self addSubview:credit];
        UILabel* header=[[UILabel alloc]initWithFrame:CGRectMake(0,6,250,24)];
        header.text=@"🎅 Merry Christmas VIP 🎁";
        header.textAlignment=NSTextAlignmentCenter;
        header.textColor=[UIColor colorWithRed:1 green:0.85 blue:0.45 alpha:1];
        header.font=[UIFont systemFontOfSize:15 weight:UIFontWeightBold];
        [self addSubview:header];
        // Lightweight falling snow inside the panel.
        CAEmitterLayer* snow=[CAEmitterLayer layer];
        snow.frame=CGRectMake(0,0,250,310);
        snow.emitterPosition=CGPointMake(125,-10);
        snow.emitterSize=CGSizeMake(250,1);
        snow.emitterShape=kCAEmitterLayerLine;
        CAEmitterCell* flake=[CAEmitterCell emitterCell];
        flake.birthRate=6; flake.lifetime=7;
        flake.velocity=28; flake.velocityRange=14;
        flake.yAcceleration=8; flake.xAcceleration=4;
        flake.scale=0.035; flake.scaleRange=0.025;
        flake.alphaRange=0.5; flake.spin=0.6; flake.spinRange=1.2;
        UIGraphicsBeginImageContextWithOptions(CGSizeMake(10,10),NO,0);
        [[UIColor whiteColor] setFill];
        [[UIBezierPath bezierPathWithOvalInRect:CGRectMake(0,0,10,10)] fill];
        flake.contents=(id)UIGraphicsGetImageFromCurrentImageContext().CGImage;
        UIGraphicsEndImageContext();
        snow.emitterCells=@[flake];
        snow.opacity=0.75;
        [self.layer insertSublayer:snow atIndex:0];
        UIPanGestureRecognizer* pan=[[UIPanGestureRecognizer alloc]initWithTarget:self action:@selector(drag:)];
        [self addGestureRecognizer:pan];
        _espLayer=[CAShapeLayer layer];
        _espLayer.strokeColor=UIColor.greenColor.CGColor;
        _espLayer.fillColor=UIColor.clearColor.CGColor; _espLayer.lineWidth=1;
        _link=[CADisplayLink displayLinkWithTarget:self selector:@selector(tick)];
        _link.preferredFramesPerSecond=10; // light: 15 fps tick, not 60
        [_link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
        NSData* saved=[NSUserDefaults.standardUserDefaults dataForKey:@"elmenu_cfg_v1"];
        if(saved && saved.length==sizeof(ModConfig))
            std::memcpy(&g_cfg,saved.bytes,sizeof(ModConfig));
        [self rebuild];
    } return self;
}
- (void)drag:(UIPanGestureRecognizer*)g{
    CGPoint t=[g translationInView:self.superview];
    self.center=CGPointMake(self.center.x+t.x,self.center.y+t.y);
    [g setTranslation:CGPointZero inView:self.superview];
}
- (void)tick{
    hooks::Tick(); [self drawESP];
    static ModConfig last{}; static bool first=true;
    if(first || std::memcmp(&last,&g_cfg,sizeof(ModConfig))!=0){
        first=false; last=g_cfg;
        NSData* data=[NSData dataWithBytes:&g_cfg length:sizeof(ModConfig)];
        [NSUserDefaults.standardUserDefaults setObject:data forKey:@"elmenu_cfg_v1"];
    }
}
- (void)drawESP{
    if(!g_cfg.espPlayer && !g_cfg.espMob && !g_cfg.radar){ _espLayer.path=nil; return; }
    ELVec3 local{0,0,0};
    ELEntity ents[128];
    int n=EL_CollectEntities(ents,128,&local);
    if(n<=0){ _espLayer.path=nil; return; }
    CGSize bounds=self.superview?self.superview.bounds.size:UIScreen.mainScreen.bounds.size;
    int sw=0,sh=0; EL_ScreenSize(&sw,&sh);
    // Game is landscape; UIKit window bounds may report portrait.
    if(sw>sh && bounds.width<bounds.height){
        CGFloat tmp=bounds.width; bounds.width=bounds.height; bounds.height=tmp;
    }
    CGFloat kx=sw>0?bounds.width/sw:1.0/UIScreen.mainScreen.scale;
    CGFloat ky=sh>0?bounds.height/sh:1.0/UIScreen.mainScreen.scale;
    UIBezierPath* path=[UIBezierPath bezierPath];
    for(int i=0;i<n;i++){
        if(ents[i].kind==0 && !g_cfg.espPlayer) continue;
        if(ents[i].kind==1 && !g_cfg.espMob) continue;
        float dx=ents[i].x-local.x, dz=ents[i].z-local.z;
        float dist=sqrtf(dx*dx+dz*dz);
        if(dist>g_cfg.espRange) continue;
        float fx,fy,fd,hx,hy,hd;
        ELVec3 f{ents[i].x,ents[i].y,ents[i].z};
        ELVec3 h{ents[i].x,ents[i].y+1.8f,ents[i].z};
        if(!EL_ProjectToScreen(f,&fx,&fy,&fd)) continue;
        if(!EL_ProjectToScreen(h,&hx,&hy,&hd)) continue;
        CGFloat x1=fx*kx, y1=bounds.height-fy*ky;
        if(x1<-60||x1>bounds.width+60||y1<-60||y1>bounds.height+60) continue;
        CGFloat y2=bounds.height-hy*ky;
        CGFloat height=fabs(y1-y2); if(height<8) height=8;
        CGFloat width=height*0.45;
        [path appendPath:[UIBezierPath bezierPathWithRect:
            CGRectMake(x1-width/2,y2,width,height)]];
        [path moveToPoint:CGPointMake(bounds.width/2,bounds.height)];
        [path addLineToPoint:CGPointMake(x1,y1)];
        if(g_cfg.radar){
            CGFloat r=55, cx=r+14, cy=r+70;
            CGFloat rx=cx+dx/g_cfg.espRange*r, ry=cy+dz/g_cfg.espRange*r;
            [path appendPath:[UIBezierPath bezierPathWithOvalInRect:
                CGRectMake(rx-2,ry-2,4,4)]];
        }
    }
    if(g_cfg.radar){
        [path appendPath:[UIBezierPath bezierPathWithOvalInRect:
            CGRectMake(14,70,110,110)]];
    }
    _espLayer.frame=CGRectMake(0,0,bounds.width,bounds.height);
    _espLayer.path=path.CGPath;
}
- (void)rebuild{
    for(UIView* v in _body.subviews) [v removeFromSuperview];
    CGFloat y=4; NSInteger tab=_tabs.selectedSegmentIndex;
    if(tab==0){ // Player
        RowLabel(@"God Mode",y,_body); RowSwitch(y,_body,self,@selector(swGod:),g_cfg.godMode); y+=36;
        RowLabel(@"Unlimited Stamina",y,_body); RowSwitch(y,_body,self,@selector(swStam:),g_cfg.unlimitedStamina); y+=36;
        RowLabel(@"Fly",y,_body); RowSwitch(y,_body,self,@selector(swFly:),g_cfg.fly); y+=36;
        RowLabel(@"Noclip",y,_body); RowSwitch(y,_body,self,@selector(swClip:),g_cfg.noclip); y+=36;
        RowLabel(@"Move Speed",y,_body); RowSlider(y,_body,self,@selector(slMove:),0.5,3,g_cfg.moveSpeed); y+=36;
        RowLabel(@"Attack Speed",y,_body); RowSlider(y,_body,self,@selector(slAtk:),0.5,3,g_cfg.attackSpeed); y+=36;
        RowLabel(@"Jump Height",y,_body); RowSlider(y,_body,self,@selector(slJump:),0.5,3,g_cfg.jumpHeight); y+=36;
    } else if(tab==1){ // Combat
        RowLabel(@"Damage x",y,_body); RowSlider(y,_body,self,@selector(slDmg:),1,10,g_cfg.damageMul); y+=36;
        RowLabel(@"No Cooldown",y,_body); RowSwitch(y,_body,self,@selector(swCd:),g_cfg.noCooldown); y+=36;
        RowLabel(@"Aim Assist",y,_body); RowSwitch(y,_body,self,@selector(swAim:),g_cfg.aimAssist); y+=36;
        RowLabel(@"Show Hitbox",y,_body); RowSwitch(y,_body,self,@selector(swHit:),g_cfg.showHitbox); y+=36;
        RowLabel(@"DPS Meter",y,_body); RowSwitch(y,_body,self,@selector(swDps:),g_cfg.dpsMeter); y+=36;
    } else if(tab==2){ // ESP / Radar
        RowLabel(@"ESP Player",y,_body); RowSwitch(y,_body,self,@selector(swEspP:),g_cfg.espPlayer); y+=36;
        RowLabel(@"ESP Mob/Boss",y,_body); RowSwitch(y,_body,self,@selector(swEspM:),g_cfg.espMob); y+=36;
        RowLabel(@"ESP Chest/Item",y,_body); RowSwitch(y,_body,self,@selector(swEspC:),g_cfg.espChest); y+=36;
        RowLabel(@"Radar",y,_body); RowSwitch(y,_body,self,@selector(swRadar:),g_cfg.radar); y+=36;
        RowLabel(@"Range",y,_body); RowSlider(y,_body,self,@selector(slRange:),20,200,g_cfg.espRange); y+=36;
    } else if(tab==3){ // Teleport
        NSArray* names=@[@"X",@"Y",@"Z"];
        for(int i=0;i<3;i++){
            RowLabel(names[i],y,_body);
            UITextField* tf=[[UITextField alloc]initWithFrame:CGRectMake(60,y,120,28)];
            tf.keyboardType=UIKeyboardTypeNumbersAndPunctuation;
            tf.backgroundColor=[UIColor colorWithWhite:1 alpha:0.12];
            tf.textColor=UIColor.whiteColor; tf.tag=100+i;
            [_body addSubview:tf]; y+=36;
        }
        UIButton* go=[UIButton buttonWithType:UIButtonTypeSystem];
        go.frame=CGRectMake(12,y,120,32); [go setTitle:@"Teleport" forState:UIControlStateNormal];
        [go addTarget:self action:@selector(doTeleport) forControlEvents:UIControlEventTouchUpInside];
        [_body addSubview:go];
        UIButton* save=[UIButton buttonWithType:UIButtonTypeSystem];
        save.frame=CGRectMake(140,y,60,32); [save setTitle:@"Save" forState:UIControlStateNormal];
        [save addTarget:self action:@selector(doSave) forControlEvents:UIControlEventTouchUpInside];
        [_body addSubview:save];
        UIButton* load=[UIButton buttonWithType:UIButtonTypeSystem];
        load.frame=CGRectMake(196,y,46,32); [load setTitle:@"Load" forState:UIControlStateNormal];
        [load addTarget:self action:@selector(doLoad) forControlEvents:UIControlEventTouchUpInside];
        [_body addSubview:load]; y+=40;
    } else { // Console
        UITextField* tf=[[UITextField alloc]initWithFrame:CGRectMake(12,y,170,30)];
        tf.placeholder=@"tp 0 0 0 / speed 2 / god";
        tf.backgroundColor=[UIColor colorWithWhite:1 alpha:0.12];
        tf.textColor=UIColor.whiteColor; tf.tag=200; [_body addSubview:tf];
        UIButton* run=[UIButton buttonWithType:UIButtonTypeSystem];
        run.frame=CGRectMake(188,y,54,30); [run setTitle:@"Run" forState:UIControlStateNormal];
        [run addTarget:self action:@selector(doConsole) forControlEvents:UIControlEventTouchUpInside];
        [_body addSubview:run]; y+=38;
        UILabel* out=[[UILabel alloc]initWithFrame:CGRectMake(12,y,226,120)];
        out.numberOfLines=0; out.textColor=UIColor.greenColor;
        out.font=[UIFont fontWithName:@"Menlo" size:11]; out.tag=201;
        out.text=@"cmds: tp x y z | speed n | dmg n | god | esp | pos";
        [_body addSubview:out]; y+=124;
    }
    _body.contentSize=CGSizeMake(250,y+8);
}
- (void)swGod:(UISwitch*)s{g_cfg.godMode=s.on;}
- (void)swStam:(UISwitch*)s{g_cfg.unlimitedStamina=s.on;}
- (void)swFly:(UISwitch*)s{g_cfg.fly=s.on;}
- (void)swClip:(UISwitch*)s{g_cfg.noclip=s.on;}
- (void)slMove:(UISlider*)s{g_cfg.moveSpeed=s.value;}
- (void)slAtk:(UISlider*)s{g_cfg.attackSpeed=s.value;}
- (void)slJump:(UISlider*)s{g_cfg.jumpHeight=s.value;}
- (void)slDmg:(UISlider*)s{g_cfg.damageMul=s.value;}
- (void)swCd:(UISwitch*)s{g_cfg.noCooldown=s.on;}
- (void)swAim:(UISwitch*)s{g_cfg.aimAssist=s.on;}
- (void)swHit:(UISwitch*)s{g_cfg.showHitbox=s.on;}
- (void)swDps:(UISwitch*)s{g_cfg.dpsMeter=s.on;}
- (void)swEspP:(UISwitch*)s{g_cfg.espPlayer=s.on;}
- (void)swEspM:(UISwitch*)s{g_cfg.espMob=s.on;}
- (void)swEspC:(UISwitch*)s{g_cfg.espChest=s.on;}
- (void)swRadar:(UISwitch*)s{g_cfg.radar=s.on;}
- (void)slRange:(UISlider*)s{g_cfg.espRange=s.value;}
- (void)doTeleport{
    float v[3]={0,0,0};
    for(int i=0;i<3;i++) v[i]=[(UITextField*)[_body viewWithTag:100+i] text].floatValue;
    hooks::Teleport(v[0],v[1],v[2]);
}
- (void)doSave{hooks::SavePosition();}
- (void)doLoad{hooks::LoadPosition();}
- (void)doConsole{
    UITextField* tf=(UITextField*)[_body viewWithTag:200];
    UILabel* out=(UILabel*)[_body viewWithTag:201];
    out.text=[NSString stringWithUTF8String:hooks::ConsoleExec(tf.text.UTF8String?:"")];
}
@end

static void ELAttach(int attempt){
    UIWindow* win=nil;
    for(UIScene* scene in UIApplication.sharedApplication.connectedScenes){
        if(![scene isKindOfClass:UIWindowScene.class]) continue;
        for(UIWindow* w in ((UIWindowScene*)scene).windows){
            if(w.isKeyWindow){ win=w; break; }
            if(!win) win=w;
        }
        if(win && win.isKeyWindow) break;
    }
    if(!win || g_menu){
        if(!g_menu && attempt<30)
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(2*NSEC_PER_SEC)),
                           dispatch_get_main_queue(), ^{ ELAttach(attempt+1); });
        return;
    }
    hooks::Install();
    g_menu=[[ELMenu alloc]initWithFrame:CGRectMake(16,90,250,310)];
    [win addSubview:g_menu];
    [win.layer addSublayer:g_menu.espLayer];
    UITapGestureRecognizer* tap=[[UITapGestureRecognizer alloc]
        initWithTarget:g_menu action:@selector(toggle)];
    tap.numberOfTouchesRequired=3; // discreet: 3-finger tap
    [win addGestureRecognizer:tap];
    // One-time discreet confirmation, fades out by itself.
    UILabel* toast=[[UILabel alloc]initWithFrame:CGRectMake(0,60,win.bounds.size.width,24)];
    toast.text=@"🎄 © mbinhle7979 🎄";
    toast.textAlignment=NSTextAlignmentCenter;
    toast.textColor=[UIColor colorWithWhite:1 alpha:0.85];
    toast.font=[UIFont systemFontOfSize:13 weight:UIFontWeightSemibold];
    toast.userInteractionEnabled=NO;
    [win addSubview:toast];
    [UIView animateWithDuration:1.0 delay:1.5 options:0
                     animations:^{ toast.alpha=0; }
                     completion:^(BOOL done){ [toast removeFromSuperview]; }];
}
__attribute__((constructor)) static void ELInit(){
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(1*NSEC_PER_SEC)),
                   dispatch_get_main_queue(), ^{ ELAttach(0); });
}
@interface ELMenu (Toggle) @end
@implementation ELMenu (Toggle)
- (void)toggle{ self.hidden=!self.hidden; if(!self.hidden)[self.superview bringSubviewToFront:self]; }
@end

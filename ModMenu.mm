// Lightweight, discreet overlay: no icon, no network, no files.
// Toggle: 3-finger tap. Panel is draggable, translucent, auto-hides.
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#include "Config.h"
#include "Hooks.h"

@interface ELMenu : UIView
@property (nonatomic,strong) UISegmentedControl* tabs;
@property (nonatomic,strong) UIScrollView* body;
@property (nonatomic,strong) CAShapeLayer* espLayer;
@property (nonatomic,strong) CADisplayLink* link;
@end

static ELMenu* g_menu=nil;
static UILabel* RowLabel(NSString* t, CGFloat y, UIView* parent){
    UILabel* l=[[UILabel alloc]initWithFrame:CGRectMake(12,y,170,28)];
    l.text=t; l.textColor=UIColor.whiteColor; l.font=[UIFont systemFontOfSize:13];
    [parent addSubview:l]; return l;
}
static UISwitch* RowSwitch(CGFloat y, UIView* parent, id target, SEL sel, BOOL on){
    UISwitch* s=[[UISwitch alloc]initWithFrame:CGRectMake(196,y,51,28)];
    s.on=on; s.transform=CGAffineTransformMakeScale(0.8,0.8);
    [s addTarget:target action:sel forControlEvents:UIControlEventValueChanged];
    [parent addSubview:s]; return s;
}
static UISlider* RowSlider(CGFloat y, UIView* parent, id target, SEL sel, float mn, float mx, float v){
    UISlider* s=[[UISlider alloc]initWithFrame:CGRectMake(120,y,130,28)];
    s.minimumValue=mn; s.maximumValue=mx; s.value=v;
    [s addTarget:target action:sel forControlEvents:UIControlEventValueChanged];
    [parent addSubview:s]; return s;
}

@implementation ELMenu
- (instancetype)initWithFrame:(CGRect)f{
    if((self=[super initWithFrame:f])){
        self.backgroundColor=[UIColor colorWithWhite:0.05 alpha:0.82];
        self.layer.cornerRadius=14; self.clipsToBounds=YES; self.hidden=YES;
        _tabs=[[UISegmentedControl alloc]initWithItems:@[@"Player",@"Combat",@"ESP",@"Teleport",@"Console"]];
        _tabs.frame=CGRectMake(8,8,264,30); _tabs.selectedSegmentIndex=0;
        [_tabs addTarget:self action:@selector(rebuild) forControlEvents:UIControlEventValueChanged];
        [self addSubview:_tabs];
        _body=[[UIScrollView alloc]initWithFrame:CGRectMake(0,44,280,276)];
        [self addSubview:_body];
        UILabel* credit=[[UILabel alloc]initWithFrame:CGRectMake(0,322,280,22)];
        credit.text=@"© mbinhle7979";
        credit.textAlignment=NSTextAlignmentCenter;
        credit.textColor=[UIColor colorWithWhite:1 alpha:0.55];
        credit.font=[UIFont systemFontOfSize:11 weight:UIFontWeightSemibold];
        [self addSubview:credit];
        UIPanGestureRecognizer* pan=[[UIPanGestureRecognizer alloc]initWithTarget:self action:@selector(drag:)];
        [self addGestureRecognizer:pan];
        _espLayer=[CAShapeLayer layer];
        _espLayer.strokeColor=UIColor.greenColor.CGColor;
        _espLayer.fillColor=UIColor.clearColor.CGColor; _espLayer.lineWidth=1;
        _link=[CADisplayLink displayLinkWithTarget:self selector:@selector(tick)];
        _link.preferredFramesPerSecond=15; // light: 15 fps tick, not 60
        [_link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
        [self rebuild];
    } return self;
}
- (void)drag:(UIPanGestureRecognizer*)g{
    CGPoint t=[g translationInView:self.superview];
    self.center=CGPointMake(self.center.x+t.x,self.center.y+t.y);
    [g setTranslation:CGPointZero inView:self.superview];
}
- (void)tick{ hooks::Tick(); [self drawESP]; }
- (void)drawESP{
    if(!g_cfg.espPlayer && !g_cfg.espMob && !g_cfg.radar){ _espLayer.path=nil; return; }
    // Entity projection is provided by the game provider (README);
    // this layer only renders the resulting screen-space boxes/dots.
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
        load.frame=CGRectMake(204,y,60,32); [load setTitle:@"Load" forState:UIControlStateNormal];
        [load addTarget:self action:@selector(doLoad) forControlEvents:UIControlEventTouchUpInside];
        [_body addSubview:load]; y+=40;
    } else { // Console
        UITextField* tf=[[UITextField alloc]initWithFrame:CGRectMake(12,y,180,30)];
        tf.placeholder=@"tp 0 0 0 / speed 2 / god";
        tf.backgroundColor=[UIColor colorWithWhite:1 alpha:0.12];
        tf.textColor=UIColor.whiteColor; tf.tag=200; [_body addSubview:tf];
        UIButton* run=[UIButton buttonWithType:UIButtonTypeSystem];
        run.frame=CGRectMake(198,y,64,30); [run setTitle:@"Run" forState:UIControlStateNormal];
        [run addTarget:self action:@selector(doConsole) forControlEvents:UIControlEventTouchUpInside];
        [_body addSubview:run]; y+=38;
        UILabel* out=[[UILabel alloc]initWithFrame:CGRectMake(12,y,256,120)];
        out.numberOfLines=0; out.textColor=UIColor.greenColor;
        out.font=[UIFont fontWithName:@"Menlo" size:11]; out.tag=201;
        out.text=@"cmds: tp x y z | speed n | dmg n | god | esp | pos";
        [_body addSubview:out]; y+=124;
    }
    _body.contentSize=CGSizeMake(280,y+8);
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

__attribute__((constructor)) static void ELInit(){
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(3*NSEC_PER_SEC)),
                   dispatch_get_main_queue(), ^{
        hooks::Install();
        UIWindow* win=nil;
        for(UIWindow* w in UIApplication.sharedApplication.windows)
            if(w.isKeyWindow){ win=w; break; }
        if(!win) win=UIApplication.sharedApplication.windows.firstObject;
        if(!win) return;
        g_menu=[[ELMenu alloc]initWithFrame:CGRectMake(20,120,280,352)];
        [win addSubview:g_menu];
        [win.layer addSublayer:g_menu.espLayer];
        UITapGestureRecognizer* tap=[[UITapGestureRecognizer alloc]
            initWithTarget:g_menu action:@selector(toggle)];
        tap.numberOfTouchesRequired=3; // discreet: 3-finger tap
        [win addGestureRecognizer:tap];
    });
}
@interface ELMenu (Toggle) @end
@implementation ELMenu (Toggle)
- (void)toggle{ self.hidden=!self.hidden; if(!self.hidden)[self.superview bringSubviewToFront:self]; }
@end

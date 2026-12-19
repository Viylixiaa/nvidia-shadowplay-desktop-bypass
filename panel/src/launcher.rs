// Visible controls are the single source for drawing, hit tests and tab order.
const T_PAGE: usize=4;
const NAV:[Button;4]=[Button::Home,Button::Capture,Button::Videos,Button::Settings];
const CAP:[Button;5]=[Button::Ready,Button::Filters,Button::Replay,Button::Border,Button::Gaming];
const PREF:[Button;5]=[Button::Startup,Button::AutoPause,Button::Clipboard,Button::Notifications,Button::Stop];
const HERO:[Button;3]=[Button::Detect,Button::Preview,Button::Pause];
fn buttons(page:u8)->impl Iterator<Item=Button>{
    let list:&[Button]=match page{1=>&CAP,2=>&PREF,_=>&HERO};
    list.iter().copied().chain(NAV).chain([Button::GitHub,Button::Hide,Button::Close])
}
fn button_rect(b:Button)->RECT{
    use Button::*;
    match b{
        Hide=>rect(1002,12,30,34),Close=>rect(1032,12,30,34),
        GitHub=>rect(21,12,160,40),
        Detect=>rect(94,388,220,58),Preview=>rect(328,388,58,58),Pause=>rect(398,388,58,58),
        Home|Capture|Videos|Settings=>rect(390+NAV.iter().position(|v|*v==b).unwrap() as i32*80,552,60,54),
        _=>rect(210,133+CAP.iter().position(|v|*v==b).or_else(||PREF.iter().position(|v|*v==b)).unwrap() as i32*76,660,67)
    }
}
fn hit(page:u8,x:i32,y:i32)->Option<Button>{buttons(page).find(|b|inside(button_rect(*b),x,y))}
fn hot(a:&App,b:Button)->bool{
    a.hover==Some(b)||a.key_focus.and_then(|i|buttons(a.page).nth(i))==Some(b)
}
unsafe fn lettering(dc:HDC,face:&str,s:&str,r:RECT,size:i32,color:u32,outline:bool){
    let font=CreateFontW(-size,0,0,0,400,0,0,0,1,0,0,4,0,wide(face).as_ptr());
    let old=SelectObject(dc,font);
    SetBkMode(dc,TRANSPARENT as i32);
    SetTextColor(dc,color);
    let chars=wide(s);
    let mut bounds=r;
    let flags=DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|if face=="Impact"{DT_LEFT}else{DT_CENTER};
    if outline{BeginPath(dc);}
    DrawTextW(dc,chars.as_ptr(),(chars.len()-1) as i32,&mut bounds,flags);
    if outline{
        EndPath(dc);
        let pen=CreatePen(PS_SOLID,1,color);
        let prev=SelectObject(dc,pen);
        StrokePath(dc);SelectObject(dc,prev);DeleteObject(pen);
    }
    SelectObject(dc,old);DeleteObject(font);
}
unsafe fn glyph(dc:HDC,ch:char,r:RECT,size:i32,color:u32){
    let mut buf=[0;4];lettering(dc,"Segoe Fluent Icons",ch.encode_utf8(&mut buf),r,size,color,false);
}
unsafe fn night(dc:HDC){
    static SKY:&[u8;1080*620*3]=include_bytes!("night.bgr");
    let mut info:BITMAPINFO=zeroed();
    info.bmiHeader.biSize=size_of::<BITMAPINFOHEADER>() as u32;
    info.bmiHeader.biWidth=W;info.bmiHeader.biHeight=-H;
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=24;
    SetStretchBltMode(dc,HALFTONE);
    StretchDIBits(dc,0,0,W,H,0,0,W,H,SKY.as_ptr().cast(),&info,DIB_RGB_COLORS,SRCCOPY);
}
unsafe fn shade(dc:HDC,r:RECT,color:u32,alpha:u8,radius:i32){
    let src=CreateCompatibleDC(dc);
    let bmp=CreateCompatibleBitmap(dc,1,1);
    let old=SelectObject(src,bmp);
    SetPixel(src,0,0,color);
    let saved=SaveDC(dc);
    if radius>0{
        let mut pts=[POINT{x:r.left,y:r.top},POINT{x:r.right,y:r.bottom}];
        LPtoDP(dc,pts.as_mut_ptr(),2);
        let rad=radius*(pts[1].x-pts[0].x)/(r.right-r.left);
        let reg=CreateRoundRectRgn(pts[0].x,pts[0].y,pts[1].x,pts[1].y,rad,rad);
        SelectClipRgn(dc,reg);DeleteObject(reg);
    }
    AlphaBlend(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,src,0,0,1,1,
        BLENDFUNCTION{BlendOp:0,BlendFlags:0,SourceConstantAlpha:alpha,AlphaFormat:0});
    RestoreDC(dc,saved);SelectObject(src,old);DeleteObject(bmp);DeleteDC(src);
}
unsafe fn frame(dc:HDC,r:RECT,col:u32,rad:i32){
    let pen=CreatePen(PS_SOLID,1,col);
    let p=SelectObject(dc,pen);let b=SelectObject(dc,GetStockObject(NULL_BRUSH));
    RoundRect(dc,r.left,r.top,r.right,r.bottom,rad,rad);
    SelectObject(dc,b);SelectObject(dc,p);DeleteObject(pen);
}
const ENTRANCE_MS:u64=460;
#[derive(Clone,Copy)]
struct Entrance { start:Instant, bounds:RECT, style:isize }
fn entrance_frame(bounds:RECT,t:f32)->(RECT,u8){
    let t=t.clamp(0.0,1.0);
    let scale=1.0-0.09*(1.0-t).powi(3);
    let (w,h)=(bounds.right-bounds.left,bounds.bottom-bounds.top);
    let (dx,dy)=(((w as f32)*(1.0-scale)*0.5).round() as i32,((h as f32)*(1.0-scale)*0.5).round() as i32);
    let fade=(t*1.35).min(1.0);
    (rect(bounds.left+dx,bounds.top+dy,w-2*dx,h-2*dy),(255.0*fade*fade*(3.0-2.0*fade)).round() as u8)
}
unsafe fn step_entrance(app:&mut App,finish:bool){
    let Some(anim)=app.intro else{return};
    let t=if finish{1.0}else{anim.start.elapsed().as_secs_f32()*1000.0/ENTRANCE_MS as f32};
    let (r,alpha)=entrance_frame(anim.bounds,t);
    let hwnd=app.hwnd;
    SetWindowPos(hwnd,null_mut(),r.left,r.top,r.right-r.left,r.bottom-r.top,
        SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOCOPYBITS);
    SetLayeredWindowAttributes(hwnd,0,alpha,LWA_ALPHA);
    if t>=1.0{
        KillTimer(hwnd,T_INTRO);
        app.intro=None;
        SetWindowLongPtrW(hwnd,GWL_EXSTYLE,anim.style);
    }
    InvalidateRect(hwnd,null(),0);
}
unsafe fn open_animated(app:&mut App){
    let hwnd=app.hwnd;
    let mut enabled:BOOL=1;
    let mut bounds:RECT=zeroed();
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,(&mut enabled as *mut BOOL).cast(),0);
    if enabled!=0 && IsWindowVisible(hwnd)==0 && GetWindowRect(hwnd,&mut bounds)!=0{
        let style=GetWindowLongPtrW(hwnd,GWL_EXSTYLE);
        SetWindowLongPtrW(hwnd,GWL_EXSTYLE,style|WS_EX_LAYERED as isize);
        if SetLayeredWindowAttributes(hwnd,0,0,LWA_ALPHA)!=0 && SetTimer(hwnd,T_INTRO,16,None)!=0{
            app.intro=Some(Entrance{start:Instant::now(),bounds,style});
            step_entrance(app,false);
        }else{SetWindowLongPtrW(hwnd,GWL_EXSTYLE,style);}
    }
    ShowWindow(hwnd,SW_SHOW);
    SetForegroundWindow(hwnd);
    if app.tray && app.intro.is_none(){SetTimer(hwnd,T_HIDE,8000,None);}
}
#[test]
fn entrance_eases_to_exact_bounds(){
    let r=rect(-1567,114,1079,619);
    let mut last=(0,0);
    for n in 0..=100{
        let (p,a)=entrance_frame(r,n as f32/100.0);
        assert_eq!((p.left+p.right,p.top+p.bottom),(r.left+r.right,r.top+r.bottom));
        assert!(p.right-p.left>=last.0 && a>=last.1);
        last=(p.right-p.left,a);
    }
    assert_eq!(last,(1079,255));
    assert_eq!(entrance_frame(r,0.0).1,0);
}

unsafe fn dashboard(dc:HDC,app:&App){
    use Button::*;
    night(dc);
    let e=app.engine;
    let bits=if let Engine::Active(v)=e{v}else{0};
    let active=e.active();let paused=e.bit(PAUSED);
    let pink=rgb(255,175,205);
    let soft=rgb(225,213,225);
    if app.page!=0{shade(dc,rect(0,0,W,H),BASE,132,0);}
    DrawIconEx(dc,24,16,app.icon,32,32,0,null_mut(),DI_NORMAL);
    text(dc,"viylixia.lol",rect(65,11,115,23),15,700,if hot(app,GitHub){pink}else{WHITE},DT_LEFT);
    text(dc,"v2.8.1",rect(65,32,110,16),12,500,soft,DT_LEFT);
    let label=if !active{if app.launching.is_some(){"Starting renderer"}else{"Renderer offline"}}else if paused{"Capture paused"}else if e.bit(512){"Warming up"}else if e.bit(16){"Check capture"}else{"Renderer active"};
    shade(dc,rect(458,16,164,32),BASE,155,32);
    circle(dc,479,32,4,if active&&!paused&&!e.bit(16){GREEN}else{pink});
    text(dc,label,rect(491,15,129,33),14,600,WHITE,DT_LEFT);
    for (b,x,c,ic) in [(Hide,1017,rgb(255,211,118),'\u{e921}'),(Close,1047,rgb(255,104,133),'\u{e8bb}')]{
        circle(dc,x,29,if hot(app,b){10}else{7},c);
        if hot(app,b){glyph(dc,ic,button_rect(b),10,BASE);}
    }
    let saved=SaveDC(dc);
    if let Some(t)=app.slide{
        let f=(1.0-t.elapsed().as_secs_f32()/0.22).max(0.0);
        let mut p=POINT{x:0,y:(22.0*f*f) as i32};
        LPtoDP(dc,&mut p,1);SetViewportOrgEx(dc,0,p.y,null_mut());
    }
    let backend=if !active{"Renderer offline"}else if paused{"Capture paused"}else if e.bit(WINDOWS_GPU_CAPTURE){"GPU direct (Windows)"}else if e.bit(32768){"Direct memory"}else if e.bit(64){"GPU direct (DXGI)"}else if e.bit(128){"GPU async"}else{"Compatible GDI"};
    let res=["1080p","1440p","4K","Custom"][(bits>>27)&3];
    let detail=if active{format!("{backend}    ·    {res}    ·    60 FPS target")}else{"Start the renderer to enable desktop capture.".to_string()};
    if app.page==0{
        text(dc,"S H A D O W P L A Y    /    C O N T R O L   P A N E L",rect(96,112,455,24),13,700,pink,DT_LEFT);
        lettering(dc,"Impact","QXNDELLE",rect(91,138,590,96),94,WHITE,false);
        lettering(dc,"Impact","DESKTOP",rect(91,224,586,91),88,pink,true);
        text(dc,&detail,rect(96,324,530,26),18,600,WHITE,DT_LEFT);
        text(dc,if paused{"Resume to make the preview available."}else if e.bit(2){"Click-through preview is active."}else if e.bit(32){"The preview window is visible."}else{"Desktop preview for NVIDIA ShadowPlay."},rect(96,351,550,22),15,400,soft,DT_LEFT);
        let primary=if app.launching.is_some(){"STARTING…"}else if !active{"START RENDERER"}else if paused{"RESUME CAPTURE"}else{"DETECT NVIDIA"};
        let r=button_rect(Detect);
        round(dc,r,if hot(app,Detect){WHITE}else{pink},pink,14);
        lettering(dc,"Impact",primary,rect(116,388,186,58),26,BASE,false);
        glyph(dc,'\u{e72a}',rect(268,388,33,58),18,BASE);
        for (b,icon) in [(Preview,'\u{e7f4}'),(Pause,if paused{'\u{e768}'}else{'\u{e769}'})]{
            let r=button_rect(b);
            let enabled=active&&(b!=Preview||!paused);
            shade(dc,r,if hot(app,b){DARK_PINK}else{PANEL},185,14);
            frame(dc,r,if hot(app,b){pink}else{MUTED},14);
            glyph(dc,icon,r,23,if enabled{WHITE}else{MUTED});
        }
        let hint=if hot(app,Preview){"Show the desktop preview"}else if hot(app,Pause){if paused{"Resume capture"}else{"Pause capture"}}else if hot(app,Detect)&&active&&!paused{"Focus the preview for four seconds to help NVIDIA detect it."}else if hot(app,GitHub){"Open the project on GitHub"}else{""};
        text(dc,hint,rect(96,453,610,24),14,500,pink,DT_LEFT);
    }else{
        let capture=app.page==1;
        text(dc,if capture{"Capture"}else{"Settings"},rect(210,64,420,53),36,700,WHITE,DT_LEFT);
        text(dc,if capture{&detail}else{"Qxndelle Desktop"},rect(500,78,368,32),15,500,soft,DT_RIGHT);
        let preset=PRESETS.get((bits>>30)&15).copied().unwrap_or("Original SDR");
        let replay=["Off","Alt + F10","Alt + Shift + F10","Off"][(bits>>34)&3];
        let border=if e.bit(BORDER_PENDING){"Waiting for Windows"}else if e.bit(BORDER_OPTION)&&!e.bit(WINDOWS_GPU_CAPTURE){"Clear saved preference"}else if e.bit(BORDER_APPLIED){"Restore border"}else if e.bit(BORDER_OPTION){"Retry permission"}else{"Hide border"};
        let rows=if capture{[
            (Ready,'\u{e7f4}',"Click-through preview","Let clicks pass through the invisible preview.",if e.bit(2){"Active"}else{"Enable"},0),
            (Filters,'\u{e790}',"Color preset","Choose a look for the preview.",preset,0),
            (Replay,'\u{e777}',"F3 Instant Replay","Choose the shortcut sent to NVIDIA.",replay,0),
            (Border,'\u{e740}',"Capture border","Windows controls permission for GPU-direct capture.",border,0),
            (Gaming,'\u{e945}',"Adaptive gaming priority","Adjust scheduling while keeping the frame target.","",1024)
        ]}else{[
            (Startup,'\u{e7e8}',"Start with Windows","Launch at sign-in without an added delay.","",8),
            (AutoPause,'\u{e7fc}',"Auto-pause for games","Release capture resources for selected games.","",AUTO_PAUSE),
            (Clipboard,'\u{e8c8}',"Copy to clipboard","Copy new screenshots and recordings automatically.","",4),
            (Notifications,'\u{e7ed}',"Notifications","Show Qxndelle’s purple notifications.","",NOTIFICATIONS_ON),
            (Stop,'\u{e71a}',"Desktop renderer","Finish any active recording before stopping.","Stop renderer",0)
        ]};
        for (b,ic,title,sub,value,flag) in rows{
            let r=button_rect(b);let y=r.top;
            let focus=hot(app,b);let on=e.bit(flag);
            shade(dc,r,if focus{DARK_PINK}else{rgb(37,30,46)},if focus{225}else{190},18);
            frame(dc,r,if focus{pink}else{rgb(89,72,93)},18);
            glyph(dc,ic,rect(222,y,52,67),23,pink);
            text(dc,title,rect(284,y+8,335,26),18,600,WHITE,DT_LEFT);
            text(dc,sub,rect(284,y+34,369,23),14,400,soft,DT_LEFT);
            if flag!=0{
                let c=if !active{EDGE}else if on{pink}else{rgb(100,91,107)};
                round(dc,rect(794,y+21,50,26),c,c,26);
                circle(dc,if on{831}else{807},y+34,9,if on{BASE}else{WHITE});
            }else{
                let c=if b==Stop{pink}else{WHITE};
                text(dc,if active{value}else{"Offline"},rect(652,y,173,67),14,600,c,DT_RIGHT);
                glyph(dc,if b==Filters||b==Replay{'\u{e70d}'}else{'\u{e76c}'},rect(831,y,24,67),13,c);
            }
        }
    }
    RestoreDC(dc,saved);
        let status = if app.engine.active() && !app.engine.bit(STUDIO) { "Older renderer running. Exit it from the tray and reopen this version." } else if app.engine.bit(RESUME_FAILED) {
        "Could not resume capture. Click Resume to retry."
    } else if app.engine.bit(PAUSED) && app.engine.bit(MANUAL_PAUSE) {
        "Desktop capture paused. Resume when you need it."
    } else if app.engine.bit(PAUSED) {
        "Game detected. Resume overrides auto-pause until games close."
    } else if app.engine.bit(WGC_FALLBACK) {
        "Windows capture failed. Fallback active. Select GPU-direct in the tray to retry."
    } else if app.engine.bit(BORDER_PENDING) {
        "Waiting for Windows to confirm border permission."
    } else if app.engine.bit(WINDOWS_GPU_CAPTURE) && app.engine.bit(PORTABLE) && !app.engine.bit(BORDER_APPLIED) {
        "Portable mode. For border permission, exit, run Register.cmd and launch from Start."
    } else if app.engine.bit(WINDOWS_GPU_CAPTURE) && app.engine.bit(BORDER_OPTION) && !app.engine.bit(BORDER_APPLIED) {
        "Windows did not apply the saved border setting. Open Capture to retry."
    } else if app.engine.bit(PAUSE_OVERRIDE) && app.engine.bit(GAME_PRESENT) {
        "Auto-pause overridden until all detected games close."
    } else if app.engine.bit(GAME_SCAN_ERROR) {
        "Game scan unavailable. Use Pause manually or reload the list."
    } else if app.engine.active() && app.engine.bit(16) {
        "Capture unavailable. Restore preview and check NVIDIA."
    } else {
        &app.status
    };

    let x=if app.page==0{96}else{210};
    text(dc,status,rect(x,514,815,24),14,500,soft,DT_LEFT);
    for (i,(b,ic,name)) in [(Home,'\u{e80f}',"Home"),(Capture,'\u{e9d9}',"Capture"),(Videos,'\u{e8b7}',"Videos"),(Settings,'\u{e713}',"Settings")].into_iter().enumerate(){
        let r=button_rect(b);let x=r.left;
        let selected=[0,1,3][app.page as usize]==i;
        let color=if hot(app,b){pink}else if selected{WHITE}else{rgb(194,180,200)};
        glyph(dc,ic,rect(x,550,60,31),21,color);
        text(dc,name,rect(x,581,60,18),12,600,color,DT_CENTER);
        if selected{round(dc,rect(x+20,604,20,3),pink,pink,3);}
    }
}

#[cfg(test)]
mod tests{
    use super::*;
    #[test]
    fn launcher_pages(){
        unsafe{
            let dc=GetDC(null_mut());
            let mem=CreateCompatibleDC(dc);
            let mut bi:BITMAPINFO=zeroed();
            bi.bmiHeader.biSize=size_of::<BITMAPINFOHEADER>() as u32;
            bi.bmiHeader.biWidth=W;bi.bmiHeader.biHeight=-H;
            bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
            let mut data=null_mut();
            let bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&mut data,null_mut(),0);
            assert!(!data.is_null());
            let old=SelectObject(mem,bmp);
            for page in 0..3{
                let app=App{hwnd:null_mut(),icon:LoadIconW(GetModuleHandleW(null()),101usize as *const u16),
                    control_msg:0,taskbar_msg:0,tray:false,intro:None,
                    engine:Engine::Active(WINDOWS_GPU_CAPTURE|BORDER_APPLIED|BORDER_OPTION|STUDIO|NOTIFICATIONS_ON|AUTO_PAUSE|1024|8|2|1|(1<<34)),
                    launching:None,hover:None,key_focus:None,page,slide:None,
                    status:"Use Alt+Z / Alt+F9 to control NVIDIA recording.".into()};
                {
                    dashboard(mem,&app);
                    for b in buttons(page){
                        let r=button_rect(b);
                        assert!(r.left>=0&&r.right<=W&&r.top>=0&&r.bottom<=H);
                        assert!(hit(page,(r.left+r.right)/2,(r.top+r.bottom)/2)==Some(b));
                    }
                }
                GdiFlush();
                std::fs::write(format!("page{page}.bgra"),std::slice::from_raw_parts(data.cast::<u8>(),(W*H*4) as usize)).unwrap();
            }
            SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);ReleaseDC(null_mut(),dc);
        }
    }
}

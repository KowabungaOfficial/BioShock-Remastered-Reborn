#!/usr/bin/env python3
# Makes src/menu_swf.h: the pages the mod adds to the game's own menu film (pausePC.swf). Only what is new is in here; at the
# player's the mod puts it into the game's file as it is on his disk (menu.cpp). Needs JPEXS (ffdec) for the ActionScript.
# build_menu.py <ffdec.jar>
import struct, subprocess, sys, os, tempfile
FF=sys.argv[1] if len(sys.argv)>1 else os.environ.get('FFDEC','ffdec.jar')
# ---------------- bits
class W:
    def __init__(s): s.b=[]
    def u(s,v,n):
        for i in range(n-1,-1,-1): s.b.append(v>>i&1)
    def s(s,v,n): s.u(v&((1<<n)-1),n)
    def out(s):
        while len(s.b)%8: s.b.append(0)
        return bytes(int(''.join(map(str,s.b[i:i+8])),2) for i in range(0,len(s.b),8))
def nb(*v):
    n=1
    for x in v: n=max(n,(x if x>=0 else ~x).bit_length()+1)
    return n
def rect(x0,x1,y0,y1):
    v=[int(round(a*20)) for a in(x0,x1,y0,y1)]; n=nb(*v); w=W(); w.u(n,5); [w.s(a,n) for a in v]; return w.out()
def mat(x,y,sx=1,sy=1,r0=0,r1=0):
    w=W()
    if sx!=1 or sy!=1: a,b=int(round(sx*65536)),int(round(sy*65536)); n=nb(a,b); w.u(1,1); w.u(n,5); w.s(a,n); w.s(b,n)
    else: w.u(0,1)
    if r0 or r1: a,b=int(round(r0*65536)),int(round(r1*65536)); n=nb(a,b); w.u(1,1); w.u(n,5); w.s(a,n); w.s(b,n)
    else: w.u(0,1)
    a,b=int(round(x*20)),int(round(y*20)); n=nb(a,b); w.u(n,5); w.s(a,n); w.s(b,n); return w.out()
def tag(t,b): return struct.pack('<H',t<<6|63)+struct.pack('<I',len(b))+b if len(b)>=63 else struct.pack('<H',t<<6|len(b))+b
def place(depth,ch,m,name=None): return tag(26,bytes([2|4|(32 if name else 0)])+struct.pack('<HH',depth,ch)+m+((name.encode()+b'\0') if name else b''))
def tint(depth,r,g,b):      # the thing at a depth keeps its place and gets another colour (256: its own)
    w=W(); w.u(0,1); w.u(1,1); n=max(nb(r),nb(g),nb(b),nb(256)); w.u(n,4); [w.s(x,n) for x in (r,g,b,256)]; return tag(26,bytes([1|8])+struct.pack('<H',depth)+w.out())
def remove(depth): return tag(28,struct.pack('<H',depth))
def edit(ch,r,font,h,col,align,var,text='',wrap=False,lead=2):
    lo=0x8d|(0x60 if wrap else 0); hi=0x21|0x10           # text, read only, colour, font | layout, outlines, no selection
    return tag(37,struct.pack('<H',ch)+rect(*r)+bytes([lo,hi])+struct.pack('<HH',font,int(h*20))+bytes.fromhex(col)+struct.pack('<BHHHh',align,0,0,0,int(lead*20))+var.encode()+b'\0'+text.encode()+b'\0')
def box(ch,rects,col):        # filled rectangles
    x0=min(r[0] for r in rects);x1=max(r[1] for r in rects);y0=min(r[2] for r in rects);y1=max(r[3] for r in rects)
    w=W(); w.u(1,4); w.u(0,4)
    for a,b,c,d in rects:
        X,Y=int(a*20),int(c*20); n=nb(X,Y); w.u(0,1); w.u(0b00011,5); w.u(n,5); w.s(X,n); w.s(Y,n); w.u(1,1)       # move, fill 0 = 1
        def ln(dx,dy):
            k=max(2,nb(dx,dy)); w.u(1,1); w.u(1,1); w.u(k-2,4); w.u(0,1)
            if dx: w.u(0,1); w.s(dx,k)
            else: w.u(1,1); w.s(dy,k)
        dx,dy=int((b-a)*20),int((d-c)*20); ln(dx,0); ln(0,dy); ln(-dx,0); ln(0,-dy)
    w.u(0,6); return tag(32,struct.pack('<H',ch)+rect(x0,x1,y0,y1)+bytes([1,0])+bytes.fromhex(col)+bytes([0])+w.out())
def sprite(ch,frames): b=b''.join(b''.join(f)+tag(1,b'') for f in frames)+tag(0,b''); return tag(39,struct.pack('<HH',ch,len(frames))+b)
STOP=tag(12,b'\x07\x00')
def button(ch,states,conds):  # states: (flags, char, depth, matrix); conds: bit masks, their code is put in by ffdec
    r=b''.join(bytes([f])+struct.pack('<HH',c,d)+m+b'\0' for f,c,d,m in states)+b'\0'; a=b''
    for i,c in enumerate(conds):
        k=b'\x07\0'; body=struct.pack('<H',c)+k; a+=struct.pack('<H',0 if i==len(conds)-1 else len(body)+2)+body
    return tag(34,struct.pack('<H',ch)+b'\0'+struct.pack('<H',len(r)+2)+r+a)
OVER,OUT,PRESS,RELEASE,DRAGOUT,DRAGOVER,RELOUT=1,2,4,8,16,32,64
UP,OV,DN,HIT=1,2,4,8
# ---------------- numbers. Those below 2000 are the game's own (its fonts, its highlight bar, its arrow, its brass buttons)
F_BODY,F_TITLE=7,46; G_BACK,G_BAR,G_ARROW,G_BTN=178,343,409,(71,75,79,83); CREAM,GOLD,SHADOW,GREY='ffffccff','c5a741ff','000000ff','c9b58aff'
HITB=2000; ROWS=13; TOP=126; STEP=33.0; CATS=10
defs=[]; D=defs.append
D(box(HITB,[(0,100,0,100)],'ffffffff'))
# one line of a page
D(edit(2001,(-2,443,-2,22),F_BODY,18,SHADOW,0,'OptionLabel')); D(edit(2002,(-2,443,-2,22),F_BODY,18,CREAM,0,'OptionLabel'))
D(edit(2003,(-2,168,-2,22),F_BODY,16,SHADOW,2,'OptionValue')); D(edit(2004,(-2,168,-2,22),F_BODY,16,CREAM,2,'OptionValue'))
D(edit(2005,(-2,443,-2,22),F_BODY,18,GREY,0,'OptionLabel'))
D(button(2006,[(HIT,HITB,1,mat(-228,-14,6.75,.33))],[OVER,RELEASE]))           # the whole line
arrow=lambda k:[(UP|OV,G_ARROW,1,mat(9.9,14,-.331,-.331)),(DN,G_ARROW,2,mat(7.8,12.2,-.259,-.259)),(HIT,HITB,3,mat(-16,-9,.32,.33))]
D(button(2007,arrow(0),[OVER,RELEASE])); D(button(2008,arrow(1),[OVER,RELEASE]))
D(box(2009,[(0,106,-1,1)],CREAM)); D(box(2010,[(-2,2,-8,8)],CREAM)); D(sprite(2011,[[place(1,2010,mat(0,0))]]))
D(button(2012,[(HIT,HITB,1,mat(-6,-12,1.18,.27))],[OVER,PRESS,RELEASE|RELOUT]))
D(sprite(2013,[[place(1,2009,mat(0,0)),place(2,2011,mat(0,0),'Knob'),place(3,2012,mat(0,0))]]))
D(sprite(2014,[[STOP,place(1,G_BAR,mat(0,1),'selector'),place(2,2006,mat(0,0)),place(3,2001,mat(-223,-5)),place(4,2002,mat(-224,-6)),place(6,2003,mat(249,-4)),place(7,2004,mat(248,-5)),
   place(8,2007,mat(238,-1),'ArrowL'),place(9,2008,mat(423,-1,-1,1),'ArrowR'),place(10,2013,mat(277,2),'Sl')],
   [remove(4),place(4,2005,mat(-224,-6)),STOP]]))
# one entry of a list of pages, as the game's own options page has them
for c,col in((2020,SHADOW),(2021,CREAM),(2022,GOLD)): D(edit(c,(-2,900,-2,46),F_TITLE,40,col,2,'Label'))
D(button(2023,[(HIT,HITB,1,mat(-250,2,5,.42))],[OVER,RELEASE]))
D(sprite(2050,[[STOP,place(1,2020,mat(-447,2.5)),place(2,2021,mat(-449,.7))]])); D(sprite(2051,[[STOP,place(1,2020,mat(-447,2.5)),place(2,2022,mat(-449,.7))]]))
D(sprite(2024,[[STOP,place(1,2050,mat(0,0),'N'),place(2,2051,mat(0,0),'G'),place(5,2023,mat(0,0))]]))
# the entry on the options page itself
for c,col in((2047,SHADOW),(2048,CREAM),(2049,GOLD)): D(edit(c,(-2,900,-2,46),F_TITLE,40,col,2,'','REBORN OPTIONS'))
D(sprite(2025,[[STOP,place(1,2047,mat(-447,2.5)),place(2,2048,mat(-449,.7))],[remove(2),place(2,2049,mat(-449,.7)),STOP]]))
D(button(2026,[(HIT,HITB,1,mat(-190,-12,3.8,.3))],[OVER,RELEASE]))
# brass buttons
for c,var in((2030,'RbB0'),(2031,'RbB1')):
    D(edit(c+4,(-2,180,-2,20),F_BODY,14,SHADOW,2,var)); D(edit(c+6,(-2,180,-2,20),F_BODY,14,CREAM,2,var))
    D(button(c,[(1<<i,g,1,mat(0,0)) for i,g in enumerate(G_BTN)],[RELEASE]))
# title, help, place in the list
D(edit(2040,(-2,1000,-2,56),F_TITLE,48,SHADOW,2,'RbTitle')); D(edit(2041,(-2,1000,-2,56),F_TITLE,48,CREAM,2,'RbTitle'))
D(edit(2042,(-2,1000,-2,64),F_BODY,16,SHADOW,2,'RbHelp',wrap=True)); D(edit(2043,(-2,1000,-2,64),F_BODY,16,GREY,2,'RbHelp',wrap=True))
D(edit(2044,(-2,200,-2,20),F_BODY,13,GREY,2,'RbPlace'))
up=[(UP|OV,G_ARROW,1,mat(-8,8,0,0,-.331,.331)),(DN,G_ARROW,2,mat(-7,7,0,0,-.28,.28)),(HIT,HITB,3,mat(-14,-14,.32,.32))]
D(button(2045,up,[RELEASE])); D(button(2046,up,[RELEASE]))
# (depths no other page has: the page stands between the game's 35th and 36th, and what stays on the screen through all of them stays where it is)
P=500
page=[place(P+1,G_BACK,mat(0,0)),place(P+2,2040,mat(142,41.2)),place(P+3,2041,mat(140,39.2))]
for i in range(CATS): page.append(place(P+20+i,2024,mat(640,150+i*41,.8,.8),'RCat%d'%i))
for i in range(ROWS): page.append(place(P+40+i,2014,mat(532.9,TOP+i*STEP),'RRow%d'%i))
page+=[place(P+60,2042,mat(142,571),'RBh'),place(P+61,2043,mat(140,569),'RBi'),place(P+62,2030,mat(293,644),'RB0'),place(P+63,2031,mat(603,644),'RB1')]
for d,c,x,n in((64,2034,404,'RBa'),(66,2035,714,'RBc')): page+=[place(P+d,c,mat(x-10,659),n),place(P+d+1,c+2,mat(x-11,658),chr(ord(n[-1])+1).join(('RB','')))]
page+=[place(P+70,2045,mat(984,TOP+6),'RUp'),place(P+71,2046,mat(984,TOP+(ROWS-1)*STEP+2,1,-1),'RDown'),place(P+72,2044,mat(884,TOP+ROWS*STEP-10),'RPl')]
AS={
'f1':'''
_root.RbNo = 36; _root.RbLater = function() { _root.NoVitaDeathScreen = 37; _root.DeveloperDiaryScreen = 38; _root.DeveloperDiarySplashScreen = 39; }; _root.RbLater();
_root.RbInit0 = _root.InitializeMovie; _root.InitializeMovie = function() { _root.RbInit0(); _root.RbLater(); };
_root.RbSetLast0 = _root.SetLastScreen; _root.SetLastScreen = function() { _root.RbLater(); _root.RbSetLast0(); };
 _root.RbDrag = -1; _root.RbB0 = "BACK"; _root.RbB1 = "RESTORE DEFAULTS";
_root.RbSay = function(t) { fscommand("RunConsoleCommand","Command=Reborn " + t); };
_root.RbUp0 = _root.UIHighlightUp; _root.UIHighlightUp = function() { if (_root._currentframe == _root.RbNo) { _root.RbSay("up"); } else { _root.RbUp0(); } };
_root.RbDown0 = _root.UIHighlightDown; _root.UIHighlightDown = function() { if (_root._currentframe == _root.RbNo) { _root.RbSay("down"); } else { _root.RbDown0(); } };
_root.SwitchToPCOptionsScreen = function() { _root.SetLastScreen(); _root.gotoAndStop(_root.PCOptionsScreen); _root.ScrollListYStart = 360; _root.scrollBarMoveDistY = 40; _root.maxSelections = 5; _root.ResetList(); _root.HighlightCurrentSelection(); };
_root.RbOpen = function(p) { if (_root._currentframe != _root.RbNo) { _root.SetLastScreen(); _root.RbFrom = _root._currentframe; _root.gotoAndStop(_root.RbNo); } _root.RbSay("page " + p); };
_root.RbLeave = function() { if (_root.RbFrom == _root.PCOptionsScreen) { _root.SwitchToPCOptionsScreen(); _root.SelectSlot(4); } else if (_root.bInMainMenu) { _root.SwitchToStartScreen(); } else { _root.SwitchToPauseScreen(); } };
_root.RbSound = function(n) { if (_root.bInMainMenu) { fscommand("RunConsoleCommand","Command=PlayFrontEndSound " + n); } else if (n == 3) { fscommand("TriggerEffectEvent","Event=UIFrontEndBack, Tag="); } else if (n == 1) { fscommand("TriggerEffectEvent","Event=UIFrontEndScrolledUp, Tag="); } else { fscommand("TriggerEffectEvent","Event=UIFrontEndAccepted, Tag="); } };
''',
'f6':'''
_root.RbAccept0 = _root.AcceptOrSelect; _root.AcceptOrSelect = function() { if (_root.selectorPos == 4) { _root.RbSound(2); _root.RbOpen("main"); } else { _root.RbAccept0(); } };
_root.SlotHolder.Slot4.Selectable = true; _root.maxSelections = 5;
''',
'page':'''
_root.AcceptOrSelect = function() { _root.RbSay("ok"); };
_root.CancelOrExit = function() { _root.RbSay("back"); };
_root.UIHighlightLeft = function() { _root.RbSay("left"); };
_root.UIHighlightRight = function() { _root.RbSay("right"); };
_root.UIHighlightUpSpecialCode = function() { }; _root.UIHighlightDownSpecialCode = function() { }; _root.StartPressed = function() { }; _root.ChangeStorage = function() { }; _root.DeleteSave = function() { _root.RbSay("defaults"); }; _root.SetOption = function() { };
_root.RbSlide = function() { var p = Math.round(_root["RRow" + _root.RbDrag].Sl._xmouse / 1.06); if (p < 0) { p = 0; } if (p > 100) { p = 100; } if (p != _root.RbDragAt) { _root.RbDragAt = p; _root.RbSay("slide " + _root.RbDrag + " " + p); } };
_root.OnEnterFrame = function() { if (_root.RbDrag >= 0) { _root.RbSlide(); } };
_root.RbRow = function(i, kind, label, value, pos) { var r = _root["RRow" + i]; r.Idx = i; r._visible = kind > 0; r._y = kind > 0 ? 126 + i * 33 : -3000; r.OptionLabel = label; r.OptionValue = value; r.ArrowL._visible = kind > 1; r.ArrowR._visible = kind > 1; r.Sl._visible = kind == 3; r.ArrowL._y = kind > 1 ? -1 : -3000; r.ArrowR._y = kind > 1 ? -1 : -3000; r.Sl._y = kind == 3 ? 2 : -3000; r.Sl.Idx = i; if (kind == 3) { r.Sl.Knob._x = pos * 1.06; } };
// (what is not shown is also moved away: the game's Flash player gives clicks to things that cannot be seen)
_root.RbCat = function(i, on, label) { var r = _root["RCat" + i]; r.Idx = i; r._visible = on > 0; r._y = on > 0 ? 150 + _root.RbOff + i * 41 : -3000; r.N.Label = label; r.G.Label = label; };
_root.RbSel = function(list, i) { var k = 0; while (k < 13) { if (k < 10) { var on = list == 0 && k == i; _root["RCat" + k].N._visible = !on; _root["RCat" + k].G._visible = on; } _root["RRow" + k].selector.gotoAndStop(list == 1 && k == i ? 2 : 1); k = k + 1; } };
_root.RbHead = function(t, b0, b1, ask) { _root.RbTitle = t; _root.RbOff = ask > 0 ? 62 : 0; _root.RBh._y = ask > 0 ? 129 : 571; _root.RBi._y = ask > 0 ? 127 : 569; _root.RbB0 = b0; _root.RbB1 = b1; var one = b1.length < 2; _root.RB1._y = one ? -3000 : 644; _root.RB0._x = one ? 449 : 293; _root.RBa._x = one ? 550 : 394; _root.RBb._x = one ? 549 : 393; };
_root.RbTell = function(t, p, up, down) { _root.RbHelp = t; _root.RbPlace = p; _root.RUp._visible = up > 0; _root.RDown._visible = down > 0; _root.RUp._y = up > 0 ? 132 : -3000; _root.RDown._y = down > 0 ? 524 : -3000; };
_root.RbDrag = -1; stop(); _root.RbSay("ready");
''',
'hud':'''
_root.RbL = new Array("healthBar", "HealthAnimator", "BioAmmoAnimator", "bioAmmoBar", "hypoScrollBar", "flipTimer", "dlcTimerMovie", "ammoScrollBar", "HandsIcons", "CurrentAbilityName", "rightBox", "WidescreenBars", "CameraOverlay", "ShutterMovie", "DeathScreen");
_root.RbH = new Array(-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 1, 0, 0, 0, 0, 0);
_root.RbV = new Array(-1, -1, -1, -1, -1, 0, -1, 1, 1, 1, 0, 0, 0, 0, 0, -1);
_root.RbC = function(i) { if (i == 15) { return _root.rightBox.chatBoxMovie; } return _root[_root.RbL[i]]; };
_root.RbOx = new Array(); _root.RbOy = new Array(); _root.RbA = 0; _root.RbB = 0; _root.RbKx = 1; _root.RbKy = 1;
_root.RbPut = function() { var i = 0; while (i < 16) { var c = _root.RbC(i); if (c) { if (i == 8) { var k = _root.RbKy < 1 ? _root.RbKy : 1; c._x = 640 + (_root.RbOx[i] - 640) * k; c._y = 360 + (_root.RbOy[i] - 360) * k; c._xscale = _root.RbS * k; c._yscale = _root.RbS * k; } else if (i < 11 || i == 15) { c._x = _root.RbOx[i] + _root.RbH[i] * _root.RbA; c._y = _root.RbOy[i] + _root.RbV[i] * _root.RbB; } else { c._x = 640 + (_root.RbOx[i] - 640) * _root.RbKx; c._y = 360 + (_root.RbOy[i] - 360) * _root.RbKy; c._xscale = 100 * _root.RbKx; c._yscale = 100 * _root.RbKy; } } i = i + 1; } };
_root.RbBack = function() { var i = 0; while (i < 16) { var c = _root.RbC(i); if (c && _root.RbOx[i] != undefined) { c._x = _root.RbOx[i]; c._y = _root.RbOy[i]; } i = i + 1; } };
_root.RbTake = function() { var i = 0; while (i < 16) { var c = _root.RbC(i); if (c) { _root.RbOx[i] = c._x; _root.RbOy[i] = c._y; } i = i + 1; } };
_root.RbSetRes0 = _root.SetRes; _root.SetRes = function(x, y) { _root.RbBack(); _root.RbSetRes0(x, y); _root.RbTake(); _root.RbPut(); };
_root.RbS = _root.HandsIcons._xscale; _root.RbTake(); _root.FocusAnimationTweener._visible = false;
_root.RbSides = function(a, b, kx, ky) { _root.RbA = Number(a); _root.RbB = Number(b); _root.RbKx = Number(kx); _root.RbKy = Number(ky); _root.RbPut(); };
''',
2006:{'on(rollOver)':'_root.RbSay("over " + Idx);','on(release)':'_root.RbSay("click " + Idx);'},
2007:{'on(rollOver)':'_root.RbSay("over " + Idx);','on(release)':'_root.RbSay("over " + Idx); _root.RbSay("left");'},
2008:{'on(rollOver)':'_root.RbSay("over " + Idx);','on(release)':'_root.RbSay("over " + Idx); _root.RbSay("right");'},
2012:{'on(rollOver)':'_root.RbSay("over " + Idx);','on(press)':'_root.RbDragAt = -1; _root.RbDrag = Idx; _root.RbSlide();','on(release,releaseOutside)':'_root.RbDrag = -1; _root.RbSay("slid");'},
2023:{'on(rollOver)':'_root.RbSay("over " + Idx);','on(release)':'_root.RbSay("click " + Idx);'},
2026:{'on(rollOver)':'_root.SelectSlot(4);','on(release)':'_root.AcceptOrSelect();'},
2030:{'on(release)':'_root.CancelOrExit();'},2031:{'on(release)':'_root.RbSay("defaults");'},
2045:{'on(release)':'_root.RbSay("up");'},2046:{'on(release)':'_root.RbSay("down");'},
}
# ---------------- a small film with the same tags, so that ffdec can compile the scripts
NOP=b'\x07\0'
film=b''.join(defs)+(tag(12,NOP)+tag(1,b''))*4+tag(0,b'')
hdr=rect(0,1280,0,720)+struct.pack('<HH',30*256,4); body=hdr+film; swf=b'FWS\x06'+struct.pack('<I',8+len(body))+body
T=tempfile.mkdtemp(); open(T+'/a.swf','wb').write(swf)
subprocess.run(['java','-jar',FF,'-export','script',T+'/s',T+'/a.swf'],capture_output=True)
def put(p,code):
    p=T+'/s/scripts/'+p; assert os.path.exists(p),p; open(p,'w').write(code)
put('frame_1/DoAction.as',AS['f1']); put('frame_2/DoAction.as',AS['f6']); put('frame_3/DoAction.as',AS['page']); put('frame_4/DoAction.as',AS['hud'])
for k,v in AS.items():
    if isinstance(k,int):
        for c,code in v.items(): put('DefineButton2_%d/BUTTONCONDACTION %s.as'%(k,c.replace(',',', ')),c.replace(',',', ')+'{\n'+code+'\n}')
r=subprocess.run(['java','-jar',FF,'-importScript',T+'/a.swf',T+'/b.swf',T+'/s'],capture_output=True,text=True); print(r.stdout[-1500:],[l for l in r.stderr.split('\n') if 'Picked' not in l][:20])
d=open(T+'/b.swf','rb').read(); assert d[:3]==b'FWS'; n=d[8]>>3; o=8+((5+4*n)+7)//8+4
def tags(o):
    while o<len(d):
        h,=struct.unpack_from('<H',d,o); s=o; o+=2; t=h>>6; k=h&63
        if k==63: k,=struct.unpack_from('<I',d,o); o+=4
        yield t,d[s:o+k],k; o+=k
        if t==0: break
defo=b''; act=[]
for t,raw,k in tags(o):
    if t in(32,34,37,39): defo+=raw
    elif t==12: act.append(raw); print('actions',k)
    elif t not in(0,1): print('extra tag',t)
parts=[('kMenuDefs',defo),('kMenuF1',act[0]),('kMenuF6',act[1]+place(70,2026,mat(646.5,534),'Slot_F6_4')),('kMenuSlot',place(60,2025,mat(639.4,515),'Slot4')),('kMenuPage',b''.join(page)+act[2]),('kHudF1',act[3])]
with open(os.path.dirname(os.path.abspath(__file__))+'/../src/menu_swf.h','w') as f:
    f.write('// Made by menu/build_menu.py: what the mod adds to the game\'s menu film. Do not edit.\n#pragma once\n#include <stdint.h>\n')
    for n,b in parts:
        f.write('static const uint8_t %s[%d] = {\n'%(n,len(b)))
        for i in range(0,len(b),40): f.write(','.join(map(str,b[i:i+40]))+',\n')
        f.write('};\n'); print(n,len(b))
open(T+'/ok','w'); print(T)

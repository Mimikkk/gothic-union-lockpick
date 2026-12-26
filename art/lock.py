"""Paints the locks of the Gothic look, four of them for each game, after what the games show themselves: the lock of the wooden door in
Gothic I, the wrought iron on the doors of Khorinis, the wheel of blades on the doors of the old temple. No picture of the games is
copied. Everything is a map of heights with a material for each pixel, lit by a torch from the top left. The pictures are as coarse as those
of the games.
python lock.py [folder with PIL and numpy] -> <game>/*.dxt, which the build puts into the DLL (width, height, number of levels, then all
levels as DXT3), and <game>/preview.png to look at"""
import sys, os
if __name__ == '__main__' and len(sys.argv) > 1: os.environ['PYTHONPATH'] = sys.argv[1]
if os.environ.get('PYTHONPATH'): sys.path.insert(0, os.environ['PYTHONPATH'])
import numpy as np
from PIL import Image

# painted large, for a screen of 1080 lines. R: one unit, the radius of the largest plug
W,H=1920,1080; R=165.0; CX,CY=W/2,H*.47
yy,xx=np.mgrid[0:H,0:W].astype(np.float32); X=(xx+.5-CX)/R; Y=(yy+.5-CY)/R
RR=np.hypot(X,Y); AN=np.arctan2(X,-Y)
rng=None
def blur(a,r):
    if r<.3: return a
    # three box blurs
    k=max(1,int(round(r*.98))); 
    for ax in(0,1):
        for _ in range(3):
            p=np.pad(a,[(k+1,k) if i==ax else (0,0) for i in range(2)],'edge'); c=np.cumsum(p,ax,dtype=np.float64)
            n=2*k+1; a=(np.take(c,range(n,c.shape[ax]),ax)-np.take(c,range(0,c.shape[ax]-n),ax))/n
    return a.astype(np.float32)
def noise(cx,cy=None):
    cy=cy or cx; gw,gh=int(W/cx)+4,int(H/cy)+4; g=(rng.random((gh,gw))*255).astype(np.float32)
    return np.asarray(Image.fromarray(g).resize((int(gw*cx)+1,int(gh*cy)+1),Image.BICUBIC))[:H,:W]/255
def frac(cx,cy=None,o=5,k=.55):
    cy=cy or cx; s=a=0; t=1
    for _ in range(o):
        if min(cx,cy)<1.3 and max(cx,cy)<3: break
        s=s+t*noise(max(cx,1.3),max(cy,1.3)); a+=t; t*=k; cx/=2; cy/=2
    return s/a
def sm(a,b,x): t=np.clip((x-a)/(b-a),0,1); return t*t*(3-2*t)
def box(px,py,hx,hy,r=0):
    qx,qy=np.abs(px)-hx+r,np.abs(py)-hy+r
    return np.hypot(np.maximum(qx,0),np.maximum(qy,0))+np.minimum(np.maximum(qx,qy),0)-r
def seg(px,py,a,b):
    dx,dy=b[0]-a[0],b[1]-a[1]; t=np.clip(((px-a[0])*dx+(py-a[1])*dy)/(dx*dx+dy*dy+1e-9),0,1)
    return np.hypot(px-a[0]-t*dx,py-a[1]-t*dy),t
def path(px,py,pts,w0,w1):
    d=np.full(px.shape,9.,np.float32); n=len(pts)-1
    for i in range(n):
        q,t=seg(px,py,pts[i],pts[i+1]); d=np.minimum(d,q-(w0+(w1-w0)*(i+t)/n))
    return d
def spiral(x,y,r0,a0,turns,s=1,shrink=.25,n=34):
    """from outside to inside: (x,y) the middle"""
    return [(x+r0*(1-(1-shrink)*i/n)*np.cos(a0+s*turns*6.283*i/n),y+r0*(1-(1-shrink)*i/n)*np.sin(a0+s*turns*6.283*i/n)) for i in range(n+1)]
def torch(x,y,z):
    global L,HV
    L=np.array([x,y,z]); L/=np.linalg.norm(L); HV=L+np.array([0,0,1]); HV/=np.linalg.norm(HV)
torch(-.55,-.62,.56)
def shade(h,col,rough,spec,bump=1.,ao=1.):
    """h in pixels"""
    gy,gx=np.gradient(h*bump); n=np.dstack([-gx,-gy,np.ones_like(h)]); n/=np.linalg.norm(n,axis=2,keepdims=True)
    lam=np.clip(n@L,0,1); sp=np.clip(n@HV,0,1); fill=np.clip(n@np.array([.62,.55,.56]),0,1)
    occ=np.clip(1-np.maximum(blur(h,9)-h,0)*.10*ao-np.maximum(blur(h,3)-h,0)*.12*ao,.18,1.15)
    p=2/(rough**2)
    out=col*((lam*1.75)[...,None]*np.array([1,.86,.68])+.16*np.array([.8,.9,1.1])+(fill*.22)[...,None]*np.array([.5,.7,1.]))
    out+=((sp**p)*spec*(.5+.5*lam))[...,None]*np.array([1,.90,.74])
    return out*occ[...,None]
class Scene:
    turning=None
    def __init__(s): s.rgb=np.zeros((H,W,3),np.float32); s.a=np.zeros((H,W),np.float32); s.sh=np.zeros((H,W),np.float32)
    def put(s,d,rgb,drop=8,dark=.75):
        """d: distance in units of R"""
        a=np.clip(.5-d*R/1.4,0,1).astype(np.float32)
        if drop:
            m=np.roll(np.roll(a,int(drop*.75),1),drop,0); m=np.maximum(blur(m,drop*.7)*dark,blur(a,2.5)*.6); s.rgb*=(1-m)[...,None]; s.sh=np.maximum(s.sh,m)
        s.rgb=s.rgb*(1-a[...,None])+rgb*a[...,None]; s.a=s.a+a*(1-s.a)
MET=dict(iron=([.024,.025,.027],[.085,.086,.090],.40,.34),black=([.014,.014,.016],[.050,.050,.055],.38,.32),brown=([.022,.015,.015],[.070,.050,.048],.42,.26),
  steel=([.060,.062,.068],[.160,.163,.175],.32,.55),brass=([.052,.028,.007],[.200,.115,.032],.33,.50),gold=([.080,.045,.010],[.310,.185,.045],.30,.70),bronze=([.030,.021,.011],[.115,.082,.044],.40,.32))
def metal(h,kind,d,rust=.3,rough=1.,tint=(1,1,1),scratch=60,dents=1.):
    a,b,ro,sp=MET[kind]; f=frac(170,170,6,.62); g=frac(14,14,4,.7); fine=frac(3,3,2)
    h=h+(frac(60,60,2)-.5)*9*dents*rough+(g-.5)*1.5*rough+(fine-.5)*.75*rough
    s=np.zeros((H,W),np.float32)
    for _ in range(scratch):
        x0,y0=(rng.random(2)*5.2-2.6); q=rng.random()*6.28; l=.08+rng.random()**2*.7; e=(x0+np.cos(q)*l,y0+np.sin(q)*l)
        i0,i1=sorted((int((x0*R+CX)),int(e[0]*R+CX))); j0,j1=sorted((int((y0*R+CY)),int(e[1]*R+CY))); sl=np.s_[max(0,j0-4):j1+5,max(0,i0-4):i1+5]
        if s[sl].size: s[sl]=np.maximum(s[sl],np.exp(-(seg(X[sl],Y[sl],(x0,y0),e)[0]*R/.75)**2)*(.3+.7*rng.random()))
    h=h-s*1.8
    t=np.clip(.15+.9*(f-.25)+.35*(g-.5),0,1); c=np.array(a)*(1-t[...,None])+np.array(b)*t[...,None]; c=c*np.array(tint)
    # worn edges are bright, hollows hold rust and soot
    worn=np.clip((h-blur(h,4))*.22,0,1)*(.4+.9*g); low=np.clip((blur(h,12)-h)*.14,0,1)
    ru=np.clip(sm(.60-.25*rust,.80-.2*rust,frac(120,120,6,.68))*rust*1.15+low*rust,0,.88)
    rc=np.array([.082,.031,.012])*(.35+1.2*g)[...,None]
    if kind in('brass','gold','bronze'): rc=np.array([.026,.027,.017])*(.5+g)[...,None]
    c=c*(1-ru[...,None])+rc*ru[...,None]; c=c+(worn*.30*(1-ru))[...,None]*(np.array(b)*1.8+.03)+ (s*.10*(1-ru))[...,None]*np.array(b)*3
    o=shade(h,c,ro,1,1.); gl=shade(h,c*0,ro,sp,1.)
    return shade(h,c,ro,0)+gl*(1-.85*ru)[...,None]*(.35+1.1*g)[...,None]
def round_(d,wide,high): return high*np.sqrt(np.clip(1-np.clip(1+d*R/wide,0,1)**2,0,1))
def bevel(d,wide,high): return high*sm(0,1,np.clip(-d*R/wide,0,1))
def dome(px,py,r,high): return high*np.sqrt(np.clip(1-(np.hypot(px,py)/r)**2,0,1))
def rivets(sc,pts,r,kind,tint=(1,1,1),square=False,rust=.35):
    d=np.full((H,W),9.,np.float32); h=np.zeros((H,W),np.float32)
    for x,y in pts:
        if square: q=np.maximum(np.abs(X-x),np.abs(Y-y)); d=np.minimum(d,q-r); h=np.maximum(h,np.clip(1-q/r,0,1)*r*R*.75)
        else: q=np.hypot(X-x,Y-y); d=np.minimum(d,q-r); h=np.maximum(h,dome(X-x,Y-y,r,r*R*.75))
    sc.put(d,metal(h,kind,d,rust,.5,tint,20,.3),5,.8)
def keyhole(sx=1.):
    t=Y+.13*sx; d=np.hypot(X,t)-.155*sx; w=.062*sx+np.clip(t,0,1)*.13
    return np.minimum(d,np.maximum(np.abs(X)-w,np.maximum(-t,t-.52*sx)))
def hole(sc,sx=1.):
    d=keyhole(sx); a=np.clip(.5-d*R/1.4,0,1)
    # the thickness of the metal, lit at the lower right
    inner=np.zeros((H,W,3),np.float32)+.004; wall=np.exp(np.minimum(d,0)*R/3.5)*(np.clip(X*.7+(Y-.1)*.7,0,1)*1.2)
    inner+=np.clip(wall,0,.25)[...,None]*np.array([.30,.24,.17]); sc.rgb=sc.rgb*(1-a[...,None])+inner*a[...,None]
def tools(pick,wrench,tint):
    """as the lockpicks of the games: plain forged iron with a hook, and an eye for the ring"""
    def tool(top,a,length,w0,w1,eye,hook,twist):
        a=np.radians(a); ux,uy=np.sin(a),-np.cos(a); px,py=X-top[0],Y-top[1]; s=px*ux+py*uy; t=px*-uy+py*ux
        w=w0+(w1-w0)*np.clip(s/length,0,1); bar=np.maximum(np.abs(t)-w,np.maximum(-s,s-length)); d=bar; h=round_(bar,w1*R,w1*R*1.0)
        if hook: q=box(s-.02,t-hook/2,.030,abs(hook)/2+.02,.01); d=np.minimum(d,q); h=np.maximum(h,round_(q,.03*R,.03*R))
        e=np.abs(np.hypot(s-length-eye*.85,t)-eye)-w1*.92; d=np.minimum(d,e); h=np.maximum(h,round_(e,w1*R,w1*R*1.1))
        # the eye is the end of the rod, bent round: it lies on the shaft
        k=box(s-length+.06,t,.055,w1*1.35,.02); d=np.minimum(d,k); h=np.maximum(h,round_(k,w1*R,w1*R*1.25))
        tw=(s>length*.52)&(s<length*.90)&(bar<0); h=np.where(tw&twist,h+2.6*np.sin((s*3.2+t*2.2)*6.283*2.3),h)
        return d,h
    sc=wrench; d,h=tool((0,.30),104,1.75,.050,.060,.13,0,False)
    q=np.maximum(np.abs(X)-.05,np.abs(Y-.26)-.09); d=np.minimum(d,q); h=np.maximum(h,round_(q,.05*R,.05*R))
    sc.put(d,metal(h,'iron',d,.45,.7,tint,50,.5)*1.15,9,.65)
    sc=pick; d,h=tool((0,-.12),0,2.25,.022,.052,.14,-.085,True)
    sc.put(d,metal(h,'steel',d,.28,.6,tint,50,.4)*.95,9,.65)
def plug(sc,r,kind,tint,rust,lines=(.62,)):
    d=RR-r; sc.put(d-.035,np.zeros((H,W,3))+.004,0)
    if not sc.turning: return
    sc=sc.turning; h=bevel(d,7,6)
    for l in lines: h=h-3.5*np.exp(-((RR-r*l)*R/2.2)**2)
    h=h-6*np.exp(-(np.maximum(np.abs(X)-.012,np.abs(Y+r*.86)-r*.055).clip(0)*R/1.6)**2)
    k=keyhole(min(1,r*1.12)); h=h+6*np.exp(-((k*R-9)/5.5)**2); sc.put(d,metal(h,kind,d,rust,.8,tint,45,.7),0); hole(sc,min(1,r*1.12))
# the iron of each game: its tint, and which one the bands are made of
GAME=dict(g1=(0,(.90,.97,1.08),'iron'),g2=(0,(1.10,.98,.94),'brown'),km=(0,(1,1,1),'black'))
def simple(sc,g):
    _,tint,iron=GAME[g]
    wob=(frac(120,120,4)-.5)*.13; d=box(X-.02,Y+.02,1.42,1.52,.08)+wob
    d=np.maximum(d,(X-Y*1.0)-2.72+wob*.6)     # a corner has broken off
    h=bevel(d,6,7)+(frac(210,210,3)-.5)*15
    h=h+14*sm(1.75,2.55,-X+Y)                   # and one is bent up
    sc.put(d,metal(h,'iron',d,.50,1.1,tuple(np.array(tint)*[.92,.80,.72]),70,1.1),12)
    rivets(sc,[(-1.16,-1.27),(1.13,-1.20),(-1.20,1.22),(1.02,1.18)],.105,'iron',tint,rust=.45)
    plug(sc,.74,'iron',tint,.42,())
def solid(sc,g):
    _,tint,iron=GAME[g]
    # a band goes around the chest
    d=np.maximum(np.abs(Y)-.60,np.abs(X)-2.42-.16*np.cos(np.clip(Y/.6,-1,1)*3.14159))+(frac(300,300,2)-.5)*.02; h=bevel(d,10,9)-4*np.exp(-((np.abs(Y)-.47)*R/3)**2); sc.put(d,metal(h,iron,d,.45,1,tint,60),12)
    rivets(sc,[(x*s,y) for x in(2.0,) for s in(-1,1) for y in(-.27,.27)],.085,iron,tint)
    d=box(X,Y,1.56,1.62,.10)+(frac(200,200,3)-.5)*.02; h=bevel(d,11,13); f=box(X,Y,1.30,1.36,.06); h=h-9*sm(.0,-.045,f)+0
    sc.put(d,metal(h,iron if g!='g2' else 'iron',d,.38,.9,tint,90),15)
    rivets(sc,[(sx*1.02,sy*1.08) for sx in(-1,1) for sy in(-1,1)],.135,'iron',tint,rust=.25)
    e=np.abs(RR-.97)-.085; h=round_(e,.085*R,11); sc.put(e,metal(h,'iron',e,.3,.6,tint,30),6)
    plug(sc,.86,'iron',tint,.32,(.70,))
def master(sc,g):
    _,tint,iron=GAME[g]
    ax,ay=np.abs(X),np.abs(Y)
    # wrought work as on the doors of the city: a stem, two scrolls and a leaf at the end
    d=np.full((H,W),9.,np.float32)
    d=np.minimum(d,path(ax,Y,[(1.3,0),(3.05,0)],.125,.085))
    for s in(-1,1):
        p=[(1.55,0),(1.80,s*.10),(2.02,s*.30),(2.12,s*.55)]; c=spiral(1.84,s*.60,.285,0 if s>0 else 0,.95,s,.22); d=np.minimum(d,path(ax,Y,p+c,.085,.050))
        d=np.minimum(d,np.hypot(ax-1.84,Y-s*.60)-.095)
        p=[(2.35,0),(2.55,s*.07),(2.70,s*.20)]; c=spiral(2.52,s*.25,.185,-.27*s,.85,s,.25); d=np.minimum(d,path(ax,Y,p+c,.062,.040))
    leaf=np.minimum.reduce([np.hypot((ax-3.28)/1.65,Y)-.115,np.hypot(ax-3.13,Y-.15)-.09,np.hypot(ax-3.13,Y+.15)-.09])
    d=np.minimum(d,leaf); flower=np.hypot(ax-2.24,Y)-(.135+.030*np.cos(6*np.arctan2(Y,ax-2.24))); d=np.minimum(d,flower)
    h=round_(d,.105*R,13)+np.where(flower<0,5+dome(ax-2.24,Y,.06,8),0); sc.put(d,metal(h,iron,d,.28,.7,tint,50,.6),11)
    # the plate: a shield with drawn out points
    d=box(X,Y,1.42,1.50-.10*np.cos(np.clip(X,-1.42,1.42)*4.4),.05); d=np.maximum(d,-(np.hypot(ax-1.47,ay-1.55)-.27))
    h=bevel(d,10,12)-5*np.exp(-((d*R+20)/2.6)**2)-3*np.exp(-((d*R+27)/2)**2)
    # vines are cut into the corners
    e=np.full((H,W),9.,np.float32)
    for s in(1,):
        e=np.minimum(e,path(ax,ay,spiral(1.02,.80,.0001,2.2,1.05,1,.2),.0,.0)); e=np.minimum(e,path(ax,ay,spiral(.90,1.06,.165,.4,-1.1,1,.18),.022,.013))
    h=h-5*sm(.012,-.012,e); sc.put(d,metal(h,iron if g!='g2' else 'iron',d,.18,.6,tint,70,.6),15)
    rivets(sc,[(sx*1.24,sy*1.06) for sx in(-1,1) for sy in(-1,1)]+[(0,-1.33),(0,1.33)],.07,'brass',rust=.3)
    e=np.abs(RR-1.055)-.105; h=round_(e,.105*R,12); b=(AN*30/6.283)%1-.5; h=h+4*np.cos((AN*44+ (RR-1.055)*22))  # a cord
    sc.put(e,metal(h,'brass',e,.45,.4,scratch=30,dents=.3),7)
    plug(sc,.93,'brass',(1,1,1),.35,(.80,.76))
def legend(sc,g):
    _,tint,iron=GAME[g]
    # the wheel of blades from the doors of the old temple
    d=RR-2.02+(frac(160,160,3)-.5)*.02; h=bevel(d,12,14)-10*sm(1.80,1.76,RR); base=metal(h,iron,d,.25,1,tint,80); sc.put(d,base,18)
    n=12; e=np.full((H,W),9.,np.float32); hh=np.zeros((H,W),np.float32)
    for i in range(n):
        a=i*6.283/n; c,s=np.cos(a),np.sin(a); px,py=X*c+Y*s,-X*s+Y*c     # blade points up, bends to the right
        o=np.maximum(np.hypot(px+.02,py+1.45)-.365,-(np.hypot(px-.36,py+1.60)-.33)); o=np.maximum(o,-(RR-1.17)); hh=np.where(o<0,round_(o,.24*R,20)+3*sm(-.10,-.02,o),hh); e=np.minimum(e,o)
    sc.put(e,metal(hh,'bronze',e,.5,.9,scratch=60,dents=.6),7)
    rivets(sc,[(np.sin(i*6.283/30)*1.905,-np.cos(i*6.283/30)*1.905) for i in range(30)],.088,'bronze',rust=.4)
    e=np.abs(RR-1.10)-.085; sc.put(e,metal(round_(e,.085*R,12)+3*np.cos(AN*60),'gold',e,.35,.4,scratch=30,dents=.3),7)
    plug(sc,1.0,'steel',(.80,.80,.84),.18,(.83,.79))
TIERS=dict(simple=simple,solid=solid,master=master,legend=legend)

def dxt3(im):
    """rgba 0..255 -> the bytes of DXT3: 4 bits of alpha for each pixel, two colors and two bits for each pixel"""
    h, w = im.shape[:2]
    b = im.reshape(h // 4, 4, w // 4, 4, 4).transpose(0, 2, 1, 3, 4).reshape(-1, 16, 4).astype(np.float64)
    a4 = np.clip(np.round(b[..., 3] / 17), 0, 15).astype(np.uint64)
    alpha = (a4 << (np.arange(16, dtype=np.uint64) * 4)).sum(1).astype('<u8')
    rgb, weight = b[..., :3], b[..., 3:4] / 255 + 1e-3
    mean = (rgb * weight).sum(1, keepdims=True) / weight.sum(1, keepdims=True); d = (rgb - mean) * np.sqrt(weight)
    axis = np.linalg.eigh(np.einsum('nki,nkj->nij', d, d) + np.eye(3) * 1e-6)[1][:, :, 2]
    t = np.einsum('nki,ni->nk', rgb - mean, axis); seen = b[..., 3] > 8; seen |= ~seen.any(1, keepdims=True)
    lo = np.where(seen, t, 1e9).min(1); hi = np.where(seen, t, -1e9).max(1); inset = (hi - lo) / 32
    def pack(c):
        c = np.clip(c, 0, 255); q = np.round(c * [31 / 255, 63 / 255, 31 / 255]).astype(np.int64)
        return q[:, 0] << 11 | q[:, 1] << 5 | q[:, 2], q * [255 / 31, 255 / 63, 255 / 31]
    c0, e0 = pack(mean[:, 0] + axis * (hi - inset)[:, None]); c1, e1 = pack(mean[:, 0] + axis * (lo + inset)[:, None])
    swap = c0 < c1; c0, c1 = np.where(swap, c1, c0), np.where(swap, c0, c1); e0, e1 = np.where(swap[:, None], e1, e0), np.where(swap[:, None], e0, e1)
    palette = np.stack([e0, e1, (2 * e0 + e1) / 3, (e0 + 2 * e1) / 3], 1)
    index = ((rgb[:, :, None] - palette[:, None]) ** 2).sum(3).argmin(2).astype(np.uint64)
    bits = (index << (np.arange(16, dtype=np.uint64) * 2)).sum(1)
    out = np.zeros(len(b), [('a', '<u8'), ('c0', '<u2'), ('c1', '<u2'), ('i', '<u4')])
    out['a'], out['c0'], out['c1'], out['i'] = alpha, c0, c1, bits
    return out.tobytes()

def save_dxt(im, path):
    levels = [im.astype(np.float64)]
    while min(levels[-1].shape[:2]) > 8:
        p = levels[-1]; a = p[..., 3:4]; q = np.concatenate([p[..., :3] * a, a], 2)
        q = (q[::2, ::2] + q[1::2, ::2] + q[::2, 1::2] + q[1::2, 1::2]) / 4
        levels.append(np.concatenate([q[..., :3] / np.maximum(q[..., 3:4], 1e-3), q[..., 3:4]], 2))
    with open(path, 'wb') as f:
        f.write(np.array([im.shape[1], im.shape[0], len(levels)], '<u4').tobytes())
        for l in levels: f.write(dxt3(l))


def tone(rgb):
    rgb=np.clip(1-np.exp(-rgb*1.75),0,1)**(1/2.2); rgb=rgb*.25+.75*rgb*rgb*(3-2*rgb); g=(rgb@np.array([.3,.59,.11]))[...,None]
    return np.clip(g+(rgb-g)*.90,0,1)
def export(sc,at,size,texel,path):
    """at: which place (in units of R) lies in the middle of the picture, size: of the picture, texel: pixels of the large one in each of its own"""
    w,h=size; bw,bh=int(w*texel),int(h*texel); x0,y0=int(round(CX+at[0]*R-bw/2)),int(round(CY+at[1]*R-bh/2)); p=max(bw,bh)
    cut=lambda a:np.asarray(Image.fromarray(np.pad(a,p)[y0+p:y0+p+bh,x0+p:x0+p+bw].astype(np.float32)).resize(size,Image.BOX))
    c=tone(sc.rgb/np.maximum(sc.a,.02)[...,None])*sc.a[...,None]; a=cut(sc.a); q=np.stack([cut(c[...,i]) for i in range(3)],2)/np.maximum(a,.004)[...,None]
    # crisp, as painted by hand
    b=(np.roll(q,1,0)+np.roll(q,-1,0)+np.roll(q,1,1)+np.roll(q,-1,1))/4
    q=np.clip(((np.clip(q+(q-b)*.95,0,1)-.5)*1.15+.47)*.80,0,1); a=np.clip((a-.5)*1.5+.5,0,1)
    im=np.dstack([q,a])*255; save_dxt(im,path); return Image.fromarray(im.astype(np.uint8),'RGBA')
# pixels of the screen for each one of the picture, then the sizes of plate, plug, pick and wrench. The same numbers are in src/Skin.cpp
SIZE=2.25,(512,512),(256,256),(64,256),(256,128)
PICK_AT,WRENCH_AT=(0,-1.40),(1.0,.55)
def make(g,t):
    global rng
    rng=np.random.default_rng(5); texel,plate,plug_,pick,wrench=SIZE; os.makedirs(g,exist_ok=True)
    if t=='tools':
        a,b=Scene(),Scene(); torch(-.62,-.45,.62); tools(a,b,GAME[g][1])
        return [export(a,PICK_AT,pick,texel,f'{g}/pick.dxt'),export(b,WRENCH_AT,wrench,texel,f'{g}/wrench.dxt')]
    sc=Scene(); torch(-.55,-.62,.56); TIERS[t](sc,g); out=[export(sc,(0,0),plate,texel,f'{g}/{t}.dxt')]
    # once more, with the light nearly from the front: this part turns
    rng=np.random.default_rng(5); sc=Scene(); sc.turning=Scene(); torch(-.30,-.34,.75); TIERS[t](sc,g); sc.turning.rgb*=.50; out.append(export(sc.turning,(0,0),plug_,texel,f'{g}/{t}_plug.dxt')); return out
if __name__=='__main__':
    from concurrent.futures import ProcessPoolExecutor
    jobs=[(g,t) for g in GAME for t in (*TIERS,'tools')]
    with ProcessPoolExecutor(4) as pool: done=list(pool.map(make,*zip(*jobs)))
    for g in GAME:
        im=[i for (k,_),l in zip(jobs,done) if k==g for i in l]; o=Image.new('RGBA',(sum(i.width for i in im),max(i.height for i in im))); x=0
        for i in im: o.paste(i,(x,0)); x+=i.width
        o.save(f'{g}/preview.png',optimize=True)

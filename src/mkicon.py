import cairocffi as c, struct, io, math, sys
def draw(n):
    s=c.ImageSurface(c.FORMAT_ARGB32,n,n);g=c.Context(s);g.scale(n/64,n/64)
    def rr(x,y,w,h,r):
        g.new_sub_path();g.arc(x+w-r,y+r,r,-math.pi/2,0);g.arc(x+w-r,y+h-r,r,0,math.pi/2);g.arc(x+r,y+h-r,r,math.pi/2,math.pi);g.arc(x+r,y+r,r,math.pi,1.5*math.pi);g.close_path()
    rr(9,2,46,60,9);p=c.LinearGradient(0,2,0,62);p.add_color_stop_rgb(0,.33,.36,.41);p.add_color_stop_rgb(1,.15,.16,.19);g.set_source(p);g.fill()
    rr(14,8,36,22,3);g.set_source_rgb(.66,.74,.61);g.fill()
    g.set_source_rgb(.1,.16,.2);g.arc(32,19,5.5,0,2*math.pi);g.fill()
    g.save();g.translate(32,19);g.rotate(-.35);g.scale(12.5,3.4);g.arc(0,0,1,0,2*math.pi);g.restore();g.set_line_width(2.2);g.stroke()
    for r in range(3):
        for k in range(3):
            rr(14+k*12.7,35+r*8.4,10.6,6,1.6);g.set_source_rgb(*((.6,.44,.83) if (r,k)==(0,0) else (.25,.7,.56) if (r,k)==(1,0) else (.84,.86,.89)));g.fill()
    b=io.BytesIO();s.write_to_png(b);return b.getvalue()
S=[16,20,24,32,48,64,128,256];P=[draw(n) for n in S];o=6+16*len(S)
h=struct.pack('<HHH',0,1,len(S))
for n,p in zip(S,P): h+=struct.pack('<BBBBHHII',n%256,n%256,0,0,1,32,len(p),o);o+=len(p)
open('app.ico','wb').write(h+b''.join(P))

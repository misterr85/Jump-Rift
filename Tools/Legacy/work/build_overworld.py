from collections import deque
import json
import math
from pathlib import Path
import random
from PIL import Image, ImageChops, ImageColor, ImageDraw, ImageFilter

root = Path(__file__).resolve().parent.parent
duel = root / "outputs/JumpRift/Content/Duel"
art = duel / "Art/overworld"
art.mkdir(parents=True, exist_ok=True)
tile = 16

# Ground, paths, rock, trees, roofs, masonry, lanterns, water, vegetation.
themes = [
    ("b78456","e0ac6f","805240","687050","8f4947","c99a74","ffb859","5d827e","c49d63"),
    ("343d59","525f7b","232c42","547882","384767","8391a2","60dbee","335e80","3c546e"),
    ("619564","e0bd7d","577267","367958","c66139","e6cba1","ffd55b","387fa4","8ead5b"),
    ("537b54","cdb07a","525a63","367153","ab5550","d8b58e","ffc97a","387b8f","788d57"),
    ("747e71","b3b5a3","5e686f","426858","526078","c6c7b5","f8c888","366e84","929674"),
    ("727548","c8ae68","57675b","3c6b55","a64f4a","cfa478","ffbc64","315d89","92a156"),
    ("557d57","bb9d65","596765","3c6e57","764844","b99773","ffc682","357e82","7a9558"),
    ("596361","a69d79","4b525b","386b62","623d5b","9d8883","ff8c6a","344e75","6d8370"),
    ("625c78","a398a9","4a4764","56618b","6a618d","b1abc9","f7ccff","456c9b","7b7495"),
    ("547865","b29f79","515f65","3b665c","6d4b5a","c4b9a1","ffd480","416b91","7d9362"),
    ("423b5d","635775","342a50","625181","552e67","9b789e","f385cf","4a406e","67527c"),
]
districts = [
    ("July City", "Pump House", "Sandstone Tunnels", False, "Waterworks Plaza", "Windmill Ridge", "Dry Wash"),
    ("Side 7", "Flight Control", "Maintenance Conduit", False, "Landing Deck", "Cargo Terrace", "Observation Walk"),
    ("World Tournament Grounds", "Registration Hall", "Basalt Cavern", True, "Tournament Avenue", "Kame Lookout", "Lantern Isle"),
    ("Hidden Leaf Village", "Mission Archive", "Root Caverns", True, "Market Street", "Hokage Ridge", "Training Island"),
    ("Seireitei", "Division Barracks", "Soul Passage", True, "White Wall District", "West Watch", "East Canal Court"),
    ("Wano Country", "Port Lodge", "Seastone Mine", True, "Flower Capital", "Breakwater", "Onigashima Shore"),
    ("Sacred Tree Shrine", "Shrine House", "Well Cavern", True, "Sacred Grove", "Old Well Path", "Far Bank"),
    ("Dark Tournament Island", "Tournament Hall", "Spirit Tunnels", True, "Tournament Road", "Cliff Walk", "Ferry Island"),
    ("Moon Kingdom", "Lunar Archive", "Crystal Vault", False, "Moon Garden", "Palace Approach", "Silver Terrace"),
    ("Duelist Kingdom", "Castle Lobby", "Relay Vault", True, "Castle Village", "Castle Steps", "Watchtower Isle"),
    ("Rift Core", "Witness Station", "Core Conduit", False, "Witness Causeway", "Core Approach", "Quiet Edge"),
]

def rgb(hexcode):
    return ImageColor.getrgb("#" + hexcode)

def mix(a, b, amount):
    return tuple(round(i + (j - i) * amount) for i, j in zip(a, b))

def dark(c, value):
    return mix(c, (13, 15, 27), value)

def light(c, value):
    return mix(c, (255, 230, 180), value)

class Area:
    def __init__(self, world, kind, title, w, h):
        self.world, self.kind, self.name, self.w, self.h = world, kind, title, w, h
        self.key = f"{world:02d}_{kind}"
        self.ground,self.path,self.rock,self.wood,self.roof,self.wall,self.lamp,self.water,self.grass = map(rgb, themes[world])
        self.rng = random.Random(3268 + 1171 * world + 77 * kind)
        self.nav = [["." for _ in range(w)] for _ in range(h)]
        self.surface = [["g" for _ in range(w)] for _ in range(h)]
        self.image = Image.new("RGB", (w*tile, h*tile), self.ground)
        self.d = ImageDraw.Draw(self.image)
        self.nodes, self.fx, self.used, self.labels, self.trees = [], [], set(), [], []

    def zone(self, x1, y1, x2, y2, surface, nav=None):
        for y in range(max(0,y1),min(self.h,y2+1)):
            for x in range(max(0,x1),min(self.w,x2+1)):
                self.surface[y][x] = surface
                if nav is not None:
                    self.nav[y][x] = nav

    def road(self, points, width=1, surface="p"):
        for (ax,ay),(bx,by) in zip(points,points[1:]):
            for x in range(min(ax,bx)-width,max(ax,bx)+width+1):
                for y in range(min(ay,by)-width,max(ay,by)+width+1):
                    if 1 <= x < self.w-1 and 1 <= y < self.h-1 and self.nav[y][x] == ".":
                        self.surface[y][x] = surface

    def shore(self, start=40):
        banks = []
        for y in range(self.h):
            bend = round(math.sin(y*.24+self.world*.7)*2)
            a = start + bend
            b = 48 + bend // 2
            banks.append((a,b))
            self.zone(a,y,b,y,"w","~")
        return banks

    def paint(self):
        colors={"g":self.ground,"p":self.path,"t":mix(self.path,self.wall,.44),"r":self.rock,
                "w":self.water,"b":dark(self.rock,.47),"i":self.wall,"c":dark(self.rock,.22),"d":dark(self.path,.31)}
        for y,row in enumerate(self.surface):
            for x,key in enumerate(row):
                rx,ry=x*tile,y*tile
                color=colors[key]
                grain=self.rng.random()
                if key in "it":
                    tint=light(color,.07 if (x+y)%2 else .18)
                    self.d.rectangle((rx,ry,rx+15,ry+15), fill=dark(tint,.27))
                    self.d.rectangle((rx,ry,rx+14,ry+14), fill=tint)
                    self.d.line((rx+1,ry+1,rx+13,ry+1),fill=light(tint,.21))
                else:
                    shade=.035+.034*math.sin(x*.6+y*.27)+grain*.035
                    tint=light(color,shade)
                    self.d.rectangle((rx,ry,rx+15,ry+15), fill=tint)
                    if key == "w":
                        for shift in (2,10):
                            off=self.rng.randint(0,7)
                            self.d.line((rx+off,ry+shift,rx+off+6,ry+shift),fill=light(tint,.16 if shift==2 else .08))
                        for dx,dy in [(1,0),(-1,0),(0,1),(0,-1)]:
                            nx,ny=x+dx,y+dy
                            if 0<=nx<self.w and 0<=ny<self.h and self.surface[ny][nx] not in "wd":
                                if dx:
                                    xx=rx+15 if dx==1 else rx
                                    self.d.rectangle((xx-1*(dx==1),ry,xx+1*(dx==-1),ry+15),fill=light(tint,.50))
                                else:
                                    yy=ry+15 if dy==1 else ry
                                    self.d.rectangle((rx,yy-1*(dy==1),rx+15,yy+1*(dy==-1)),fill=light(tint,.50))
                    elif key=="d":
                        for dy in (2,6,10,14):
                            self.d.line((rx,ry+dy,rx+15,ry+dy),fill=dark(color,.25))
                            self.d.line((rx+1,ry+dy-1,rx+12,ry+dy-1),fill=light(color,.24))
                    else:
                        for j in range(5 if key in "gp" else 8):
                            px,py=rx+self.rng.randrange(2,15),ry+self.rng.randrange(1,15)
                            length=self.rng.randrange(1,4)
                            pix=light(color,.14) if j%2==0 else dark(color,.13)
                            self.d.line((px,py,min(px+length,rx+15),py),fill=pix)
                        if key=="g" and grain<.70:
                            px,py=rx+self.rng.randrange(2,13),ry+self.rng.randrange(4,14)
                            self.d.line((px-2,py-3,px,py,px+3,py-4),fill=dark(self.grass,.29))
                            self.d.point((px+1,py-4),fill=light(self.grass,.34))
                            if grain<.15:
                                blossom=mix(self.lamp,self.wall,.21)
                                self.d.rectangle((px-1,py-5,px+1,py-4),fill=blossom)
                                self.d.point((px-2,py-4),fill=light(blossom,.44))
                        if key=="g" and grain<.23:
                            for _ in range(5):
                                sx,sy=rx+self.rng.randrange(2,15),ry+self.rng.randrange(3,16)
                                self.d.line((sx-2,sy-2,sx,sy,sx+1,sy-3),fill=mix(tint,self.grass,.44))

    def shadow(self, x, y, w, h):
        over=Image.new("RGBA",(w,h))
        sd=ImageDraw.Draw(over)
        sd.ellipse((0,0,w-1,h-1),fill=(15,16,29,68))
        self.image.paste(over,(x,y),over)

    def tree(self, x,y, variant):
        X,Y=x*tile+8,y*tile+13
        if self.nav[y][x]!="." or self.surface[y][x]!="g":
            return
        self.nav[y][x]="#"
        self.trees.append((x,y))
        rng=self.rng
        width=rng.randint(24,39)
        height=rng.randint(30,47)
        self.shadow(X-8,Y-6,width,13)
        self.d.rectangle((X-3,Y-15,X+3,Y),fill=dark(self.rock,.19))
        self.d.line((X-1,Y-10,X-1,Y-1),fill=light(self.rock,.22))
        palette=mix(self.wood,self.grass,.18 if variant else .04)
        if self.world in (3,5) and (x+y)%6 in (0,1):
            palette=mix(self.roof,(202,120,158),.69)
        if self.world in (8,10):
            palette=mix(palette,(157,146,210),.38)
        top=Y-height
        self.d.polygon([(X-width//2,Y-14),(X-width//2-2,Y-24),(X-9,top+3),(X+1,top),
                        (X+width//2-5,top+7),(X+width//2+2,Y-20),(X+width//2-1,Y-13),
                        (X+5,Y-10),(X-9,Y-10)], fill=dark(palette,.38))
        for a,b,c in [(-8,-20,12),(9,-22,11),(0,-31,12),(-8,-31,8),(5,-37,8),(-13,-22,7),(11,-30,7)]:
            b=round(b*height/42)
            c=round(c*width/34)
            self.d.polygon([(X+a-c,Y+b),(X+a-c+3,Y+b-c+3),(X+a-2,Y+b-c),(X+a+c-3,Y+b-c+3),
                            (X+a+c,Y+b+2),(X+a+2,Y+b+c//2),(X+a-c+4,Y+b+c//2)],
                            fill=light(palette,.19 if a<4 else .045))
        for j in range(19):
            py=rng.randrange(top+6,Y-15)
            px=X+rng.randrange(-width//3,width//3+1)
            self.d.line((px,py,px+rng.randrange(1,4),py),fill=light(palette,.32) if j%4 else dark(palette,.21))
        for j in range(7):
            px=X+rng.randrange(-width//4,width//4+1)
            py=Y+rng.randrange(-height+8,-16)
            self.d.line((px-3,py,px+3,py),fill=light(palette,.41))
            self.d.point((px+1,py+1),fill=light(palette,.53))

    def ridge(self, x,y,w,h):
        # A stepped cut face shades toward the walkable foot of the ridge.
        X,Y,W,H=x*tile,y*tile,w*tile,h*tile
        d=self.d
        d.polygon([(X,Y+H-10),(X+8,Y+13),(X+W//3,Y),(X+W-10,Y+5),(X+W,Y+H-7),
                   (X+W-6,Y+H+5),(X+6,Y+H+8)],fill=dark(self.rock,.38))
        d.polygon([(X+7,Y+H-16),(X+14,Y+16),(X+W//3,Y+3),(X+W-13,Y+8),(X+W-8,Y+H-18)],
                   fill=light(self.rock,.13))
        for i in range(w*3):
            xx=self.rng.randrange(X+12,X+W-11)
            yy=self.rng.randrange(Y+16,Y+H-5)
            d.line((xx,yy,xx-3,yy+5,xx+4,yy+5),fill=dark(self.rock,.26),width=2)
            d.line((xx,yy,xx+4,yy-3),fill=light(self.rock,.31))
        for step in (4,10):
            d.line((X+4,Y+H-step,X+W-3,Y+H-step),fill=dark(self.rock,.16+step*.014))
        for xx in range(X+7,X+W-7,9):
            base=Y+H-self.rng.randint(13,24)
            d.line((xx,base,xx-2,Y+H-6,xx+2,Y+H+2),fill=dark(self.rock,.43),width=2)
            d.line((xx+2,base,xx,Y+H-6,xx+5,Y+H+1),fill=light(self.rock,.13))
        d.line((X+10,Y+19,X+W//3,Y+7,X+W-17,Y+12),fill=light(self.rock,.31),width=2)

    def building(self,x,y,w,h,alt=False):
        # The door is aligned with the collision footprint and remains above the footpath.
        X,Y,W,H=x*tile,y*tile,w*tile,h*tile
        d=self.d
        roof=mix(self.roof,self.rock,.31 if alt else .04)
        self.shadow(X+8,Y+H-6,W+17,24)
        d.rectangle((X,Y+17,X+W-1,Y+H),fill=dark(self.wall,.55))
        d.rectangle((X+3,Y+21,X+W-4,Y+H-3),fill=self.wall)
        d.polygon([(X+W-17,Y+22),(X+W-3,Y+16),(X+W-3,Y+H-3),(X+W-17,Y+H-3)],fill=dark(self.wall,.24))
        for yy in range(Y+28,Y+H-3,7):
            d.line((X+4,yy,X+W-6,yy),fill=dark(self.wall,.15))
        if self.world in (1,8,10):
            outline=[(X-5,Y+25),(X+2,Y+3),(X+W-12,Y-9),(X+W+4,Y+9),(X+W+5,Y+25)]
        elif self.world in (3,4,5,6):
            outline=[(X-11,Y+22),(X+5,Y+5),(X+11,Y-8),(X+W-14,Y-8),
                     (X+W-7,Y+6),(X+W+12,Y+21),(X+W+2,Y+27),(X-5,Y+27)]
        else:
            outline=[(X-6,Y+22),(X+7,Y-7),(X+W-17,Y-7),(X+W+5,Y+22),(X+W+2,Y+27),(X-4,Y+27)]
        d.polygon(outline,fill=dark(roof,.51))
        d.polygon([(X-2,Y+19),(X+8,Y-5),(X+W-17,Y-5),(X+W+1,Y+20)],fill=light(roof,.14))
        for yy in range(0,21,4):
            left=X+7-yy//2
            right=X+W-15+yy//2
            d.line((left,Y+yy,right,Y+yy),fill=dark(roof,.27),width=1)
            for xx in range(left+5+(yy%8),right-3,7):
                d.line((xx,Y+yy-2,xx-1,Y+yy+1),fill=light(roof,.20))
        d.line((X-2,Y+23,X+W+1,Y+23),fill=light(self.wall,.23),width=2)
        if self.world in (3,4,5,6):
            d.line((X-10,Y+20,X-1,Y+18,X+6,Y+13),fill=light(roof,.58),width=3)
            d.line((X+W-9,Y+13,X+W+3,Y+18,X+W+11,Y+19),fill=light(roof,.58),width=3)
            d.line((X+9,Y-8,X+W-11,Y-8),fill=light(self.wall,.36),width=4)
            if self.world in (5,6):
                for off in (4,W-11):
                    d.rectangle((X+off,Y+23,X+off+5,Y+34),fill=dark(roof,.64))
                    d.rectangle((X+off+1,Y+25,X+off+4,Y+32),fill=self.lamp)
        elif self.world == 0:
            d.rectangle((X+W-18,Y-16,X+W-9,Y+7),fill=dark(self.rock,.52))
            d.rectangle((X+W-21,Y-18,X+W-7,Y-13),fill=light(self.rock,.23))
            d.line((X+10,Y+4,X+W-22,Y+4),fill=light(roof,.36),width=3)
        elif self.world in (1,8,10):
            d.line((X+3,Y+14,X+W-2,Y+14),fill=self.lamp,width=2)
            d.rectangle((X+W//2-17,Y-9,X+W//2+17,Y+2),fill=dark(self.rock,.43))
        door=X+W//2
        d.rectangle((door-8,Y+H-21,door+8,Y+H),fill=dark(self.wall,.62))
        d.rectangle((door-6,Y+H-19,door+6,Y+H-1),fill=dark(roof,.63))
        d.line((door-3,Y+H-15,door-3,Y+H-3),fill=roof,width=2)
        d.line((door-8,Y+H+1,door+8,Y+H+1),fill=light(self.wall,.37),width=2)
        for win in range(X+12,X+W-11,19):
            if abs(win-door)<14:
                continue
            d.rectangle((win-5,Y+30,win+6,Y+43),fill=dark(self.wall,.61))
            d.rectangle((win-3,Y+32,win+4,Y+41),fill=mix(self.lamp,self.wall,.29))
            d.line((win,Y+32,win,Y+40),fill=dark(roof,.32))
            d.line((win-5,Y+43,win+6,Y+43),fill=light(self.wall,.26))
        d.rectangle((door+12,Y+H-15,door+17,Y+H-8),fill=self.lamp)
        self.fx.append([door+15,Y+H-12,"light"])

    def cave_mouth(self,x,y):
        X,Y=x*tile+8,y*tile+11
        self.d.polygon([(X-25,Y),(X-21,Y-28),(X-11,Y-39),(X+11,Y-39),(X+22,Y-28),(X+25,Y)],
                       fill=dark(self.rock,.42))
        self.d.polygon([(X-21,Y-2),(X-17,Y-26),(X-9,Y-34),(X+9,Y-34),(X+18,Y-25),(X+21,Y-1)],
                       fill=light(self.rock,.22))
        self.d.polygon([(X-12,Y),(X-12,Y-20),(X-6,Y-28),(X+6,Y-28),(X+12,Y-20),(X+12,Y)],
                       fill=dark(self.rock,.87))
        self.d.line((X-13,Y+1,X+13,Y+1),fill=light(self.path,.22),width=3)
        for a in (-17,17):
            self.d.rectangle((X+a-2,Y-12,X+a+2,Y-6),fill=self.lamp)
            self.fx.append([X+a,Y-9,"light"])

    def lantern(self,x,y):
        X,Y=x*tile+8,y*tile+14
        self.shadow(X-1,Y-3,12,6)
        self.d.rectangle((X-2,Y-19,X+2,Y-1),fill=dark(self.rock,.50))
        self.d.rectangle((X-4,Y-24,X+4,Y-17),fill=dark(self.rock,.60))
        self.d.rectangle((X-2,Y-23,X+2,Y-18),fill=self.lamp)
        self.d.line((X-2,Y-23,X+2,Y-23),fill=(255,231,174))
        self.fx.append([X,Y-21,"light"])

    def crate(self,x,y,w=13):
        X,Y=x*tile,y*tile
        d=self.d
        d.rectangle((X,Y+5,X+w,Y+14),fill=dark(self.rock,.26))
        d.rectangle((X,Y,X+w,Y+9),fill=light(self.path,.06))
        d.rectangle((X+2,Y+2,X+w-2,Y+7),outline=dark(self.path,.30))
        d.line((X+1,Y+9,X+w,Y+9),fill=dark(self.path,.41))

    def landmark(self, x,y, interior=False):
        X,Y=x*tile+8,y*tile+8
        d=self.d
        accent=self.lamp
        steel=mix(self.wall,self.rock,.34)
        edge=dark(self.rock,.57)
        self.shadow(X-53,Y-2,126,25)
        if self.world == 0:
            d.rectangle((X-61,Y-7,X+66,Y+6),fill=edge)
            for dx in (-36,28):
                a=X+dx
                d.rounded_rectangle((a-17,Y-62,a+17,Y-5),radius=6,fill=edge)
                d.rounded_rectangle((a-13,Y-59,a+13,Y-10),radius=5,fill=steel)
                d.line((a-8,Y-55,a-8,Y-14),fill=light(steel,.61),width=3)
                for b in (Y-47,Y-26):
                    d.rectangle((a-15,b,a+15,b+4),fill=dark(steel,.36))
                d.rectangle((a-5,Y-71,a+4,Y-60),fill=dark(steel,.41))
                d.rectangle((a-8,Y-74,a+7,Y-68),fill=light(steel,.49))
            d.line((X-36,Y-12,X-36,Y-3,X+29,Y-3,X+29,Y-13),fill=(128,158,150),width=5)
            d.rectangle((X-13,Y-31,X+11,Y-7),fill=edge)
            d.rectangle((X-10,Y-28,X+8,Y-18),fill=(100,184,166))
            d.ellipse((X-7,Y-16,X-1,Y-10),fill=accent)
            self.fx.append([X,Y-24,"light"])
        elif self.world in (3,4,5,6,9):
            roof=self.roof
            for dx in (-41,33):
                d.rectangle((X+dx-3,Y-53,X+dx+5,Y+5),fill=edge)
                d.rectangle((X+dx-2,Y-49,X+dx+2,Y+3),fill=light(roof,.18))
            d.polygon([(X-63,Y-49),(X-50,Y-58),(X-42,Y-72),(X+35,Y-72),(X+48,Y-57),(X+63,Y-50),(X+52,Y-42),(X-53,Y-42)],fill=edge)
            d.line((X-60,Y-50,X-45,Y-54,X-35,Y-66,X+34,Y-66,X+47,Y-55,X+60,Y-50),fill=light(roof,.57),width=4)
            d.rectangle((X-47,Y-45,X+47,Y-39),fill=roof)
            d.line((X-27,Y-31,X,Y-25,X+28,Y-31),fill=accent,width=2)
            for dx in (-21,0,21):
                d.rectangle((X+dx-4,Y-31,X+dx+4,Y-17),fill=light(roof,.37))
                d.rectangle((X+dx-2,Y-30,X+dx+2,Y-19),fill=accent)
                self.fx.append([X+dx,Y-24,"light"])
            if self.world==5 and not interior:
                for dx in (-46,41):
                    d.polygon([(X+dx-9,Y-5),(X+dx+9,Y-5),(X+dx+7,Y+3),(X+dx-6,Y+3)],fill=(114,71,77))
                    d.polygon([(X+dx-14,Y-10),(X+dx-8,Y-24),(X+dx+4,Y-28),(X+dx+14,Y-18),(X+dx+11,Y-10)],fill=(205,118,157))
        elif self.world in (1,8,10):
            d.polygon([(X-63,Y-4),(X-38,Y-17),(X+37,Y-17),(X+64,Y-5),(X+35,Y+7),(X-38,Y+7)],fill=edge)
            d.line((X-57,Y-5,X-34,Y-13,X+34,Y-13,X+58,Y-5),fill=light(steel,.48),width=2)
            for dx in (-25,25):
                d.polygon([(X+dx-10,Y-10),(X+dx-8,Y-46),(X+dx,Y-58),(X+dx+7,Y-46),(X+dx+10,Y-11)],fill=steel)
                d.line((X+dx-7,Y-13,X+dx-5,Y-43,X+dx,Y-52),fill=light(steel,.56),width=2)
                d.rectangle((X+dx-3,Y-40,X+dx+3,Y-19),fill=accent)
            d.ellipse((X-20,Y-56,X+20,Y-16),outline=accent,width=3)
            d.ellipse((X-15,Y-51,X+15,Y-21),outline=light(steel,.41),width=1)
            d.line((X-13,Y-36,X+13,Y-36),fill=accent,width=2)
            self.fx.append([X,Y-38,"light"])
        else:
            for dx in (-38,-13,13,38):
                d.rectangle((X+dx-5,Y-48,X+dx+4,Y-1),fill=edge)
                d.rectangle((X+dx-3,Y-46,X+dx+1,Y-1),fill=light(steel,.48))
                d.rectangle((X+dx-8,Y-50,X+dx+8,Y-45),fill=accent)
            d.polygon([(X-52,Y-51),(X,Y-79),(X+52,Y-51),(X+48,Y-44),(X-48,Y-44)],fill=edge)
            d.polygon([(X-45,Y-51),(X,Y-74),(X+45,Y-51)],fill=light(self.roof,.23))
            d.line((X-48,Y-46,X+48,Y-46),fill=accent,width=3)

    def cavern_walls(self):
        for y in range(3,22):
            for x in range(2,self.w-2):
                if self.nav[y][x]!="#" or self.nav[y+1][x]!=".":
                    continue
                X,Y=x*16,y*16
                edge=dark(self.rock,.53)
                top=light(self.rock,.28)
                rise=7+(x*17+y*11)%10
                self.d.polygon([(X,Y-5),(X+5,Y-rise),(X+15,Y-rise+3),(X+16,Y+12),
                    (X+12,Y+19),(X+3,Y+15)],fill=edge)
                self.d.polygon([(X+2,Y-4),(X+6,Y-rise+2),(X+14,Y-rise+4),(X+15,Y+9),
                    (X+10,Y+13),(X+5,Y+11)],fill=self.rock)
                self.d.line((X+2,Y-4,X+6,Y-rise+2,X+14,Y-rise+4),fill=top,width=2)
                self.d.line((X+8,Y-8,X+5,Y+3,X+8,Y+11),fill=edge)

    def node(self, kind, id, x, y, **kwargs):
        free=[(xx,yy) for yy in range(1,self.h-1) for xx in range(1,self.w-1)
              if self.nav[yy][xx]=="." and (xx,yy) not in self.used]
        if kind in ("rival","chest"):
            visible=[(xx,yy) for xx,yy in free if not any(abs(xx-tx)<1.55 and 0<ty-yy<=3 for tx,ty in self.trees)]
            free=visible or free
            if self.kind == 0:
                clear=[(xx,yy) for xx,yy in free if not (9 <= xx <= 17 and 29 <= yy <= 35)]
                free=clear or free
        place=min(free,
                  key=lambda p: (p[0]-x)**2+(p[1]-y)**2)
        self.used.add(place)
        self.nodes.append({"kind":kind,"id":id,"x":place[0]+.5,"y":place[1]+.65,**kwargs})

    def write(self):
        self.lighting()
        self.image.save(art / f"{self.key}.png", optimize=True)
        return {"name":self.name,"image":"overworld/"+self.key,"grid":["".join(row) for row in self.nav],
                "nodes":self.nodes,"fx":self.fx,"labels":self.labels}

    def lighting(self):
        w,h=self.image.size
        over=Image.new("RGBA",(w,h))
        d=ImageDraw.Draw(over)
        if self.kind==2:
            d.rectangle((0,0,w,h),fill=(15,17,37,112))
            for x,y,_ in self.fx:
                radius=37 if self.world in (1,7,8,10) else 46
                d.ellipse((x-radius,y-radius,x+radius,y+radius),fill=(21,25,38,19))
            self.image=Image.alpha_composite(self.image.convert("RGBA"),over.filter(ImageFilter.GaussianBlur(17))).convert("RGB")
        else:
            for x,y,_ in self.fx:
                d.ellipse((x-22,y-16,x+22,y+22),fill=(*self.lamp,37))
            self.image=Image.alpha_composite(self.image.convert("RGBA"),over.filter(ImageFilter.GaussianBlur(7))).convert("RGB")

def exterior(i):
    name, hall, cave, boat, south, north, east = districts[i]
    a=Area(i,0,name,58,43)
    w,h=a.w,a.h
    a.zone(0,0,w-1,2,"b","#")
    a.zone(0,h-2,w-1,h-1,"b","#")
    a.zone(0,0,1,h-1,"b","#")
    a.zone(w-2,0,w-1,h-1,"b","#")
    bank=a.shore(35 if i in (5,7) else 40) if boat else None
    top_shift=[0,3,-2,2,0,-3,0,2,-2,1,0][i]
    for y in (8,17,28,36):
        a.road([(4,y),(52 if not boat else 33,y)],1,"t" if i in (1,4,8,10) else "p")
    for x in (7,17+top_shift,28,33):
        a.road([(x,6),(x,39)],1)
    a.zone(11,29,21,34,"t")
    a.zone(20,12,27,16,"t")
    a.zone(10,34,17,35,"t","#")
    a.zone(5,4,13,6,"r","#")
    a.zone(29,4,36 if not boat else 34,8,"r","#")
    a.zone(17,20,25,23,"r","#")
    if i in (0,1,8,10):
        a.zone(39,12,49,23,"r","#")
        a.road([(39,29),(53,29),(53,8)],1,"t")
    if boat:
        for y in (9,21,33):
            a.road([(51,y),(54,y)],1,"t")
        a.road([(52,6),(52,39)],1)
        # Two piers reach the same open channel. No bridge bypasses the boat crossing.
        left,right=bank[20]
        for y in (19,20,21):
            a.zone(left-2,y,left,y,"d",".")
            a.zone(right,y,right+2,y,"d",".")
        a.zone(46,7,46,9,"w","~")
    buildings=[(3,29,6,4),(12,24,6,3),(19,27,7,4),(20+top_shift,10,6,3),(4,12,6,4),(27,32,6,3)]
    if i in (1,4,8,10):
        buildings.extend([(10,4,7,3),(29,22,6,4)])
    if not boat:
        buildings.extend([(44,30,8,4),(45,6,7,4)])
    for x,y,bw,bh in buildings:
        a.zone(x,y,x+bw-1,y+bh-1,"t","#")
    a.paint()
    for x,y,bw,bh in [(3,3,12,4),(28,3,7,6),(17,20,9,4)] + ([(39,12,11,12)] if not boat else []):
        a.ridge(x,y,bw,bh)
    for n,(x,y,bw,bh) in enumerate(buildings):
        a.building(x,y,bw,bh,n%2==1)
    a.landmark(13,34)
    for _ in range(260):
        x,y=a.rng.randrange(2,w-2),a.rng.randrange(3,h-2)
        if (18<=x<=25 and 31<=y<=34) or (i==0 and 4<=x<=8 and 31<=y<=35):
            continue
        if ((x*7+y*13+i)%11)<6 and (a.world!=1 or x%3==0):
            a.tree(x,y,(x+y)%2)
    for x,y in [(7,35),(11,34),(18,34),(9,18),(24,17),(28,9),(29,29),(31,36),(18,10),(32,27),(52,31)]:
        if a.nav[y][x]==".":
            a.lantern(x,y)
    for x,y in [(10,31),(12,26),(21,25),(28,34),(3,34),(30,15),(15,29)]:
        if a.nav[y][x]==".":
            a.crate(x,y)
            a.nav[y][x]="#"
    a.cave_mouth(31,8)
    a.node("spawn",0,8,38)
    a.node("door",1,22,31,label=hall,target=1)
    a.node("door",2,31,9,label=cave,target=2)
    if i==10:
        a.node("rival",0,31,15)
    else:
        a.node("gate",0,7,8)
        for n, (x,y) in enumerate([(5,35),(10,36),(13,32),(19,35),(26,36),(32,33),(5,25),
            (10,21),(15,19),(27,23),(30,18),(32,12),(22,16),(16,9)]):
            a.node("rival",n,x,y)
        for n, (x,y) in enumerate([(51,7),(54,14),(51,23),(54,31)],14):
            a.node("rival",n,x,y)
        for n,(x,y) in enumerate([(12,39),(31,24),(52,36),(14,7)]):
            a.node("chest",n,x,y)
    if boat:
        left,right=bank[20]
        a.node("dock",0,left,20,side=1,label="Harbor dock")
        a.node("dock",1,right,20,side=-1,label="Island dock")
    if i in (0,5):
        a.node("signal",0,14,28,label="RVS broadcast relay")
    if i == 0:
        a.node("door",3,6,33,label="Your Home",target=3)
    a.labels=[[8.5,34.5,south],[24,9,north],[52,26,east]]
    return a

def interior(i,cavern):
    name,hall,cave,*_=districts[i]
    a=Area(i,2 if cavern else 1,cave if cavern else hall,39,25)
    a.zone(0,0,38,24,"b","#")
    a.zone(3,4,35,21,"c" if cavern else "i",".")
    a.zone(16,21,23,23,"c" if cavern else "i",".")
    if cavern:
        stones=[(5,5,5,3),(14,8,5,5),(27,5,6,3),(26,15,4,4),(7,16,4,3)]
        if i in (1,8,10):
            stones=[(6,5,5,3),(12,11,4,3),(26,5,7,4),(29,15,4,3),(7,17,3,3)]
        elif i in (3,5,6,9):
            stones=[(6,4,5,3),(15,7,5,4),(27,7,6,4),(25,14,4,4),(6,15,5,3)]
        for x,y,w,h in stones:
            a.zone(x,y,x+w-1,y+h-1,"r","#")
        a.road([(19,22),(19,16),(23,16),(23,6),(20,6)],1,"p")
    else:
        a.zone(12,6,26,9,"t","#")
        for x in (4,31):
            a.zone(x,6,x+3,15,"t","#")
        a.zone(11,14,14,15,"t","#")
        a.zone(25,14,28,15,"t","#")
        a.road([(19,21),(19,10)],2,"t")
    a.paint()
    d=a.d
    if cavern:
        a.cavern_walls()
        for x,y,w,h in stones:
            a.ridge(x,y,w,h)
            for dx in (1,3):
                X=(x+dx)*16
                Y=y*16+22+dx*2
                gem=mix(a.lamp,(114,194,240),.64)
                d.polygon([(X-4,Y),(X-6,Y-9),(X,Y-25),(X+5,Y-13),(X+4,Y)],fill=gem)
                d.line((X,Y-24,X-2,Y-2),fill=light(gem,.64),width=2)
                a.fx.append([X,Y-12,"light"])
    else:
        d.polygon([(31,36),(592,36),(568,63),(54,63)],fill=light(a.wall,.37))
        d.rectangle((54,62,569,70),fill=dark(a.wall,.59))
        d.line((55,64,567,64),fill=a.roof,width=3)
        for x,y,w,h in [(12,6,15,4),(4,6,4,10),(31,6,4,10),(11,14,4,2),(25,14,4,2)]:
            X,Y,W,H=x*16,y*16,w*16,h*16
            d.rectangle((X+6,Y+7,X+W+4,Y+H+5),fill=dark(a.wall,.48))
            d.rectangle((X,Y,X+W,Y+H),fill=dark(a.roof,.42))
            d.rectangle((X+2,Y+2,X+W-3,Y+H-8),fill=light(a.roof,.22))
            if i==0:
                for step in range(10,W-5,15):
                    d.line((X+step,Y+9,X+step,Y+H-13),fill=mix(a.wall,(115,162,155),.61),width=3)
                d.line((X+3,Y+9,X+W-4,Y+9),fill=(100,153,153),width=4)
                d.ellipse((X+W//2-7,Y+17,X+W//2+7,Y+31),fill=(66,81,91),outline=(242,175,103),width=2)
            else:
                for step in range(8,W-4,9):
                    for dy in range(10,H-9,15):
                        d.rectangle((X+step-2,Y+dy,X+step+2,Y+dy+5),fill=mix(a.lamp,a.wall,a.rng.random()))
            d.line((X+2,Y+H-7,X+W-2,Y+H-7),fill=light(a.wall,.27),width=2)
        d.rectangle((276,307,347,332),fill=dark(a.roof,.20))
        d.rectangle((282,310,342,329),outline=light(a.lamp,.21),width=2)
        a.landmark(19,8,True)
    for x,y in ((6,10),(32,11),(17,20),(22,20),(10,7),(30,19)):
        a.lantern(x,y)
    a.node("exit",0,19,22,label="Back outside")
    a.node("spawn",0,19,21)
    if i<10:
        places=[(9,11),(28,10),(21,14),(25,18)] if cavern else [(10,10),(27,10),(21,14)]
        for n,(x,y) in enumerate(places,21 if cavern else 18):
            a.node("rival",n,x,y)
        a.node("chest",5 if cavern else 4,31,5 if cavern else 19)
    return a

def home(world=0):
    a=Area(world,3,"Your Home",37,24)
    a.zone(0,0,36,23,"b","#")
    a.zone(3,4,33,20,"i",".")
    a.zone(15,20,20,22,"i",".")
    a.zone(14,5,22,8,"t","#")
    a.zone(5,7,9,15,"t","#")
    a.zone(26,6,32,11,"t","#")
    a.zone(27,14,32,18,"t","#")
    a.zone(13,13,21,15,"t","#")
    a.paint()
    d=a.d
    wall,trim,window=(107,64,67),(201,129,92),(103,165,175)
    if world:
        wall,trim,window=dark(a.roof,.33),light(a.roof,.30),light(a.water,.20)
    d.rectangle((42,39,548,68),fill=wall)
    d.rectangle((42,40,548,48),fill=trim)
    d.line((46,67,544,67),fill=light(trim,.40),width=3)
    for x in (104,470):
        frame=dark(wall,.36)
        if world in (1,5,8):
            d.ellipse((x-26,34,x+24,75),fill=frame,outline=trim,width=2)
            d.ellipse((x-20,40,x+18,68),fill=window)
            if world in (1,8):
                d.ellipse((x-4,43,x+7,54),fill=light(a.lamp,.65))
                for dx,dy in ((-12,10),(11,20),(-6,24)):
                    d.point((x+dx,40+dy),fill=(249,240,215))
            else:
                d.arc((x-17,52,x+10,68),190,340,fill=light(a.water,.55),width=2)
                d.arc((x-10,54,x+16,69),200,350,fill=light(a.water,.55),width=2)
        else:
            d.rectangle((x-27,39,x+24,76),fill=frame)
            d.rectangle((x-22,42,x+19,68),fill=window if world not in (3,4,6) else light(a.path,.6))
            if world in (3,4,6):
                for u in (-12,0,12): d.line((x+u,42,x+u,69),fill=frame,width=2)
            else:
                d.line((x-20,61,x+19,47),fill=light(window,.60),width=4)
                d.line((x,42,x,69),fill=frame,width=3)
            d.line((x-22,56,x+20,56),fill=frame,width=3)
    rug=(107,72,94) if not world else dark(a.roof,.11)
    stitch=(179,116,110) if not world else light(a.roof,.56)
    d.rounded_rectangle((175,158,407,291),radius=12,fill=rug,outline=dark(rug,.40),width=4)
    d.rounded_rectangle((183,165,399,283),radius=9,outline=light(stitch,.22),width=3)
    for x in range(190,396,12):
        for y in (177,271):
            if world in (1,9):
                d.rectangle((x-4,y-4,x+4,y+4),outline=stitch,width=2)
            elif world in (2,5,7):
                d.arc((x-5,y-4,x+6,y+6),190,345,fill=stitch,width=2)
            else:
                d.line((x,y-6,x+4,y,x,y+7,x-4,y,x,y-6),fill=stitch,width=2)
    # Couch, bookshelves, desk, bed, coffee table, CRT and console.
    couch,shelf,bed,table=(74,125,129),(125,83,70),(104,87,143),(145,94,66)
    if world:
        couch=mix(a.water,a.ground,.35)
        shelf=mix(a.wood,a.rock,.43)
        bed=mix(a.roof,a.wall,.37)
        table=mix(a.wood,a.wall,.21)
    for x,y,w,h,col in [(82,112,78,128,couch),(421,100,100,85,shelf),(453,226,68,68,bed),
                        (209,206,138,43,table),(217,100,151,43,table)]:
        a.shadow(x+4,y+h-10,w+12,20)
        d.rounded_rectangle((x,y,x+w,y+h),radius=6,fill=dark(col,.38))
        d.rounded_rectangle((x+3,y+3,x+w-3,y+h-7),radius=4,fill=col)
        d.line((x+7,y+5,x+w-7,y+5),fill=light(col,.37),width=2)
        d.line((x+7,y+h-10,x+w-7,y+h-10),fill=dark(col,.26),width=2)
    d.rounded_rectangle((93,120,147,234),radius=8,fill=light(couch,.21),outline=dark(couch,.35),width=3)
    for y in (155,191):
        d.line((96,y,145,y),fill=dark(couch,.35),width=3)
    d.rectangle((460,228,515,249),fill=(244,216,185))
    d.rectangle((461,251,514,281),fill=light(bed,.25))
    for x in range(431,513,8):
        for y in (109,128,147,166):
            d.rectangle((x,y,x+4,y+9),fill=mix((126,172,155),(220,129,87),a.rng.random()))
    d.rounded_rectangle((258,72,330,121),radius=7,fill=(50,42,52),outline=(186,143,116),width=3)
    d.rounded_rectangle((266,78,314,112),radius=5,fill=(77,147,156))
    d.line((268,88,309,80),fill=(166,201,192),width=2)
    d.ellipse((317,101,323,108),fill=(241,192,91))
    d.rounded_rectangle((278,126,323,139),radius=4,fill=(72,66,84))
    d.line((283,129,319,129),fill=(196,184,184),width=2)
    d.rectangle((311,134,315,136),fill=(107,225,166))
    d.line((294,136,294,152,305,155),fill=(63,45,50),width=2)
    d.rounded_rectangle((299,150,316,158),radius=3,fill=(79,65,84))
    # A second GAMECAST 2 station sits on a side table beside the bed.
    a.shadow(361,253,77,53)
    d.rounded_rectangle((363,245,440,285),radius=4,fill=(80,54,60),outline=(46,35,47),width=3)
    d.rectangle((369,249,434,279),fill=(140,95,70))
    d.line((372,251,431,251),fill=(206,157,111),width=2)
    for x in (370,428): d.rectangle((x,280,x+5,296),fill=(65,49,55))
    # Open, dual-screen handheld with hinge, buttons, D-pad, and softly lit screens.
    d.rounded_rectangle((375,225,421,246),radius=4,fill=(41,48,64),outline=(220,182,130),width=2)
    d.rounded_rectangle((379,228,417,241),radius=2,fill=(41,126,135),outline=(197,218,197),width=1)
    d.rectangle((381,230,415,239),fill=(119,206,183))
    d.line((382,232,399,230,411,236),fill=(238,207,127),width=1)
    d.rounded_rectangle((372,246,424,263),radius=4,fill=(64,67,84),outline=(231,181,126),width=2)
    d.rounded_rectangle((376,249,396,260),radius=2,fill=(40,88,105),outline=(184,204,187),width=1)
    d.rectangle((378,251,394,258),fill=(113,186,171))
    d.line((379,252,387,251,393,256),fill=(238,201,116),width=1)
    d.rounded_rectangle((401,250,406,259),radius=2,fill=(97,91,110))
    d.rectangle((402,252,405,257),fill=(190,142,173))
    d.rectangle((378,266,383,275),fill=(47,47,61))
    d.rectangle((376,268,385,273),fill=(47,47,61))
    for x,y,col in ((415,268,(238,133,105)),(420,272,(104,190,158)),(412,275,(221,184,103)),(418,278,(133,160,212))):
        d.ellipse((x-2,y-2,x+2,y+2),fill=col,outline=(40,39,53))
    for x,y in ((382,230),(384,251),(415,236),(394,256)):
        a.fx.append([x,y,"light"])
    for x,y in ((5,5),(30,18),(23,12),(6,18)):
        a.lantern(x,y)
    a.fx.extend([[292,94,"light"],[105,65,"light"],[469,64,"light"]])
    a.node("exit",0,18,21,label="Back outside")
    a.node("spawn",0,18,20)
    a.node("console",0,18,9,label="Play GAMECAST")
    a.node("console",1,24,18,label="Play GAMECAST 2")
    return a

def castle(floor):
    names=["RVS Castle Factory","B01 • Relay Intake","B02 • Royal Workshop","B03 • Sound Engine",
           "B04 • Pressure Lock","B05 • Mirror Storage","B06 • Forge","B07 • Cartridge Foundry",
           "B08 • Rally Chamber","B09 • Fault Line","B10 • Gold Vault","The Half Count Engine"]
    a=Area(10,4+floor,names[floor],58 if not floor else 39,36 if not floor else 25)
    a.zone(0,0,a.w-1,a.h-1,"b","#")
    a.zone(3,4,a.w-4,a.h-4,"i",".")
    a.road([(a.w//2,a.h-5),(a.w//2,7)],2,"t")
    if floor == 0:
        for y in (115,220,325,430):
            a.zone(6,(y+8)//16,8,(y+57)//16,"i","#")
        a.zone(50,7,52,29,"i","#")
    a.paint()
    d=a.d
    center=a.w*8
    end=a.h*16
    rail=(232,117,45) if floor==0 else (114+floor*7,118,204-floor*5)
    if floor == 0:
        d.rectangle((48,64,879,527),fill=(58,54,55))
        for y in range(79,528,24):
            for x in range(48 + (y//24%2)*12,879,24):
                col=(63,59,58) if a.rng.random() < .65 else (69,63,60)
                d.rectangle((x,y,min(x+21,879),min(y+21,527)),fill=col)
                d.point((x+2,y+2),fill=(102,94,82))
        d.rectangle((365,80,563,527),fill=(48,47,48),outline=(133,91,61),width=2)
        for y in range(104,524,32):
            d.line((367,y,561,y),fill=(87,75,69),width=1)
            d.line((460,y+13,468,y+13),fill=(180,133,91),width=1)
        for x in (365,555):
            for y in range(92,524,14):
                d.polygon(((x,y+5),(x+8,y),(x+8,y+5),(x,y+10)),fill=rail)
    d.rectangle((53,52,a.w*16-55,75),fill=(40,34,36) if floor == 0 else (52,35,62))
    d.line((54,74,a.w*16-55,74),fill=rail,width=3)
    for x in range(83,a.w*16-90,52):
        d.rounded_rectangle((x,34,x+19,76),radius=3,fill=(53,43,64),outline=rail,width=2)
        d.rectangle((x+5,43,x+14,65),fill=(105,69,114))
        a.fx.append([x+9,55,"light"])
    for x in (97,a.w*16-114):
        d.line((x,90,x,end-62),fill=(76,54,81),width=7)
        d.line((x+3,90,x+3,end-62),fill=rail,width=2)
    if floor==0:
        # Two distinct production lines, with the witness bays outside the aisle.
        for y in (115,220,325,430):
            d.rounded_rectangle((94,y,140,y+65),radius=5,fill=(44,41,39),outline=(136,92,65),width=2)
            d.ellipse((99,y+7,135,y+43),fill=(100,67,51),outline=rail,width=2)
            d.ellipse((107,y+15,127,y+35),fill=(42,34,31),outline=(168,109,68),width=2)
            d.line((113,y+25,121,y+18),fill=(239,170,96),width=2)
            d.rectangle((103,y+48,132,y+53),fill=(171,90,48))
        d.rounded_rectangle((795,96,851,486),radius=8,fill=(38,39,40),outline=(121,110,100),width=3)
        for y in range(105,477,10):
            d.line((800,y,846,y),fill=(95,94,95),width=2)
        for y in (132,268,391):
            d.rectangle((804,y,840,y+25),fill=(95,60,41),outline=(202,121,57),width=2)
            d.line((806,y+2,838,y+23),fill=(158,101,62),width=1)
        d.line((268,82,268,504),fill=(45,36,30),width=12)
        d.line((268,82,268,504),fill=(132,83,54),width=6)
        d.line((266,82,266,504),fill=(189,117,69),width=2)
        for y in range(102,495,36):
            d.rectangle((260,y,276,y+5),fill=(64,52,45),outline=(157,109,75))
        for y in (239,340,443):
            for x in (center-86,center+86):
                d.rectangle((x-6,y-22,x+6,y+3),fill=(41,35,32))
                d.rectangle((x-4,y-20,x+4,y-8),fill=rail)
                a.fx.append([x,y-14,"light"])
        for i in range(10):
            x=12 if i%2==0 else 45
            y=27-(i//2)*4
            d.rectangle((x*16-30,y*16-25,x*16+46,y*16+24),fill=(69,53,45),outline=(153,99,66),width=2)
            a.node("rival",9-i,x,y)
        a.landmark(a.w//2,6)
        a.node("rival",10,a.w//2,10)
        a.node("lift",0,a.w//2+5,30,label="Factory Elevator")
    else:
        d.rounded_rectangle((center-105,119,center+105,235),radius=16,fill=(72,50,85),outline=rail,width=3)
        d.ellipse((center-68,129,center+68,216),outline=rail,width=2)
        if floor==11:
            for r in range(19,63,10):
                d.ellipse((center-r,170-r//2,center+r,170+r//2),outline=(226,113,148),width=2)
        a.node("rival",0,a.w//2,12)
        a.node("lift",0,a.w//2,19,label="Factory Elevator")
    a.node("spawn",0,a.w//2,a.h-5)
    return a

worlds=[]
for i in range(len(districts)):
    areas=[exterior(i),interior(i,False),interior(i,True)]
    if i == 0:
        areas.append(home())
    if i == 10:
        areas=[castle(0)]+[castle(n) for n in range(1,12)]
    # Ensure each room's goals are connected. On the surface, water travel uses only dock transitions.
    for a in areas:
        start=next(n for n in a.nodes if n["kind"]=="spawn")
        cells={(int(start["x"]),int(start["y"]))}
        queue=deque(cells)
        while queue:
            x,y=queue.popleft()
            for xx,yy in ((x+1,y),(x-1,y),(x,y+1),(x,y-1)):
                if 0<=xx<a.w and 0<=yy<a.h and (xx,yy) not in cells and a.nav[yy][xx]!="#":
                    if a.nav[y][x]!=a.nav[yy][xx]:
                        docks=[n for n in a.nodes if n["kind"]=="dock"]
                        if not any((int(n["x"]),int(n["y"])) in ((x,y),(xx,yy)) for n in docks):
                            continue
                    cells.add((xx,yy))
                    queue.append((xx,yy))
        missing=[n for n in a.nodes if (int(n["x"]),int(n["y"])) not in cells]
        assert not missing,(a.key,missing)
    nodes=[n for a in areas for n in a.nodes]
    if i<10:
        assert sorted(n["id"] for n in nodes if n["kind"]=="rival")==list(range(25))
    worlds.append({"areas":[a.write() for a in areas]})

(duel / "StoryWorlds.json").write_text(json.dumps({"worlds":worlds}, separators=(",",":")),encoding="utf-8")
print(f"Painted {sum(len(world['areas']) for world in worlds)} maps and validated rival, chest, door, dock and gate routes.")

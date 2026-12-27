from collections import deque
from pathlib import Path
import json
import math
from PIL import Image, ImageDraw

work=Path(__file__).resolve().parent
root=work.parents[1]
namespace={"__file__":str(root/"work/build_overworld.py")}
source=(root/"work/build_overworld.py").read_text(encoding="utf-8")
exec(source.split("\nworlds=[]")[0],namespace)
Area,art,duel=namespace["Area"],namespace["art"],namespace["duel"]
dark,light,mix=namespace["dark"],namespace["light"],namespace["mix"]
out=art/"buildings"
out.mkdir(exist_ok=True)
story=json.loads((duel/"StoryWorlds.json").read_text(encoding="utf-8-sig"))
world_names=[
    (("Waterworks Residence","Sandsteamer Boarding House"),("Plant Service Depot","Freight Workshop")),
    (("Colony Quarters","Crew Habitat"),("Mobile Suit Service Bay","Flight Operations Annex")),
    (("Tournament Tea House","Martial Arts Guesthouse"),("Capsule Lab","Training Dojo")),
    (("Leaf Tea House","Shinobi Residence"),("Ninja Supply Storehouse","Training Annex")),
    (("Rukon Guesthouse","Division Residence"),("Squad Records Annex","Zanpakuto Workshop")),
    (("Flower Capital Tea House","Wano Guesthouse"),("Smithing Workshop","Harbor Storehouse")),
    (("Village Farmhouse","Pilgrim Lodge"),("Shrine Storehouse","Demon Slayer Workshop")),
    (("Island Guesthouse","Ferry Crew Quarters"),("Spirit World Records","Tournament Training Hall")),
    (("Moon Garden Residence","Palace Guest Pavilion"),("Lunar Observatory","Crystal Research Hall")),
    (("Duelist Boarding House","Castle Guest Annex"),("KaibaCorp Workshop","Millennium Exhibit")),
    (("Visitor Quarters","Staff Break Room"),("Relay Workshop","Factory Records Office")),
]

def cls(world, room, design, title):
    a=Area(world,30+design,title,30,21)
    a.zone(0,0,29,20,"b","#")
    a.zone(3,4,26,17,"i",".")
    a.zone(12,17,17,19,"i",".")
    if design==0:
        fixtures=[(4,5,6,2,"shelves"),(20,5,6,2,"shelves"),(5,10,5,3,"bed"),
                  (20,10,5,3,"bed"),(13,8,4,3,"table")]
    else:
        fixtures=[(4,5,8,3,"counter"),(18,5,8,3,"machines"),(5,12,5,3,"machines"),
                  (20,12,5,3,"table")]
    for x,y,w,h,_ in fixtures:
        a.zone(x,y,x+w-1,y+h-1,"t","#")
    a.road([(14,18),(14,5)],2,"t")
    a.paint()
    d=a.d
    # Cutaway roof and interior walls.
    d.polygon([(40,36),(436,36),(418,55),(60,55)],fill=light(a.roof,.34))
    d.rectangle((48,55,428,65),fill=dark(a.wall,.39))
    d.rectangle((37,57,48,289),fill=light(a.wall,.14))
    d.rectangle((428,57,440,289),fill=dark(a.wall,.25))
    d.line((37,288,191,288),fill=light(a.roof,.49),width=4)
    d.line((289,288,440,288),fill=light(a.roof,.49),width=4)
    for x in (122,236,350):
        d.rectangle((x-12,44,x+12,58),fill=dark(a.wall,.64))
        d.rectangle((x-10,46,x+10,55),fill=mix(a.lamp,a.wall,.28))
        d.line((x,45,x,58),fill=dark(a.wall,.48))
        a.fx.append([x,56,"light"])
    wall=mix(a.wall,a.roof,.49)
    rug=light(a.roof,.08)
    d.rectangle((192,247,285,274),fill=dark(rug,.34))
    d.rectangle((196,249,281,270),outline=light(a.roof,.44),width=2)
    for x,y,w,h,kind in fixtures:
        X,Y,W,H=x*16,y*16,w*16-8,h*16-6
        edge=dark(a.wall,.71)
        d.rectangle((X+4,Y+7,X+W+5,Y+H+4),fill=dark(a.ground,.37))
        d.rectangle((X,Y,X+W,Y+H),fill=edge)
        d.rectangle((X+2,Y+2,X+W-2,Y+H-6),fill=wall)
        d.line((X+3,Y+H-5,X+W-3,Y+H-5),fill=light(a.wall,.22),width=2)
        if kind=="shelves":
            for sx in range(X+6,X+W-3,7):
                color=mix(a.lamp,a.wood,(sx%17)/19)
                d.rectangle((sx,Y+4,sx+4,Y+H-8),fill=color)
        elif kind=="bed":
            d.rectangle((X+6,Y+4,X+W-6,Y+H-8),fill=light(a.roof,.28))
            d.rounded_rectangle((X+8,Y+6,X+W-8,Y+15),radius=2,fill=light(a.wall,.71))
            for line in range(Y+19,Y+H-8,6):
                d.line((X+9,line,X+W-9,line),fill=light(a.roof,.48))
        elif kind in ("machines","counter"):
            for sx in range(X+13,X+W-8,24):
                d.rectangle((sx-6,Y+6,sx+10,Y+24),fill=dark(a.rock,.58))
                d.rectangle((sx-4,Y+8,sx+8,Y+16),fill=mix(a.lamp,(97,197,214),.39))
                d.point((sx+4,Y+20),fill=a.lamp)
        else:
            d.rectangle((X+16,Y+7,X+W-14,Y+H-10),fill=light(a.roof,.53))
            d.ellipse((X+20,Y+13,X+26,Y+19),fill=a.lamp)
            d.rectangle((X+W-26,Y+12,X+W-20,Y+21),fill=dark(a.wood,.35))
        prop = {"shelves":("a",0),"bed":("b",2) if world==1 else ("a",1),"table":("a",2),
            "machines":("a",3),"counter":("a",4)}[kind]
        if kind=="machines":
            prop=[("a",3),("b",0),("c",5),("b",4),("c",1),("c",1),
                  ("c",0),("b",1),("b",3),("c",2),("c",3)][world]
        if kind=="counter" and world in (8,9):
            prop=("c",4)
        asset=work/f"props_{prop[0]}{prop[1]}.png"
        if asset.is_file():
            image=Image.open(asset).convert("RGBA")
            image.thumbnail((W+7,H+24),Image.Resampling.LANCZOS)
            if world in (3,4,5,6) and kind=="bed":
                d.rectangle((X+6,Y+4,X+W-6,Y+H-8),fill=light(a.wood,.22))
            a.image.paste(image,(X+(W-image.width)//2,Y+H-image.height),image)
        if world==5 and design==1 and x==5 and kind=="machines":
            # Wano blacksmith: coal hearth, hot steel, and a low cast anvil.
            sx,sy=X+W//2,Y+H-12
            d.rectangle((sx-27,sy-20,sx+23,sy+12),fill=(62,51,56))
            d.polygon(((sx-25,sy-17),(sx+15,sy-17),(sx+22,sy-7),(sx+22,sy+3),
                       (sx-25,sy+3)),fill=(99,67,60))
            d.rectangle((sx-20,sy-12,sx+14,sy+1),fill=(46,39,48))
            d.polygon(((sx-18,sy),(sx-14,sy-11),(sx-8,sy-4),(sx-4,sy-13),(sx+4,sy-4),
                       (sx+13,sy-9),(sx+11,sy)),fill=(231,117,58))
            d.line((sx-17,sy-1,sx+11,sy-1),fill=(255,197,100),width=2)
            d.polygon(((sx+18,sy+5),(sx+50,sy+5),(sx+44,sy+12),(sx+34,sy+12),
                       (sx+34,sy+18),(sx+44,sy+18),(sx+44,sy+21),(sx+22,sy+21),
                       (sx+22,sy+17),(sx+27,sy+17),(sx+27,sy+12)),fill=(51,52,63))
            d.line((sx+17,sy+5,sx+48,sy+5),fill=(147,145,151),width=2)
            a.fx.append([sx-5,sy-3,"light"])
    # Set dressing communicating the world without changing a repeated floor plan.
    sigils=["sun","federation","dragon","leaf","squad","wave","shrine","spirit","moon","duel","factory"]
    for x in (71,405):
        y=76
        d.rectangle((x-9,y-11,x+9,y+11),fill=dark(a.wall,.68))
        d.rectangle((x-7,y-8,x+7,y+8),fill=a.roof)
        motif=sigils[world]
        if motif in ("moon","sun","dragon","spirit"):
            d.ellipse((x-4,y-4,x+4,y+4),fill=a.lamp)
            if motif=="moon":
                d.ellipse((x-2,y-5,x+4,y+1),fill=a.roof)
        elif motif in ("federation","squad","duel","factory"):
            d.polygon(((x,y-5),(x+5,y),(x,y+5),(x-5,y)),fill=a.lamp)
            d.line((x-4,y,x+4,y),fill=dark(a.roof,.36))
        else:
            d.line((x-5,y+2,x-2,y-3,x+3,y-3,x+5,y+2),fill=a.lamp,width=2)
    a.node("exit",0,14,18,label="Back outside")
    a.node("spawn",0,14,16)
    return a

def reach(area):
    g=area["grid"]
    start=[n for n in area["nodes"] if n["kind"] in ("spawn","dock")]
    pts={(int(n["x"]),int(n["y"])) for n in start}
    queue=deque(pts)
    while queue:
        x,y=queue.popleft()
        for xx,yy in ((x+1,y),(x-1,y),(x,y+1),(x,y-1)):
            if 0<=yy<len(g) and 0<=xx<len(g[0]) and g[yy][xx]=="." and (xx,yy) not in pts:
                queue.append((xx,yy))
                pts.add((xx,yy))
    return sorted(pts)

for w,world in enumerate(story["worlds"]):
    ext=world["areas"][0]
    base=Image.open(duel/"Art"/(ext["image"]+".png")).convert("RGB")
    d=ImageDraw.Draw(base)
    points=reach(ext)
    # These frontages correspond to visible exteriors in the original city art.
    shift=[0,3,-2,2,0,-3,0,2,-2,1,0][w]
    doors=[(23+shift,13),(15,27),(7,16),(30,35)] if w<10 else [(9,13),(48,13),(9,29),(48,29)]
    if w==10:
        for node in ext["nodes"]:
            if node["kind"]=="rival" and node["id"]<10:
                node["x"] += 2.0 if node["x"]<29 else -2.0
    chosen=[]
    for i,(x,y) in enumerate(doors):
        design=i//2
        label=world_names[w][design][i%2]
        room=len(world["areas"])
        taken=[(n["x"],n["y"]) for n in ext["nodes"]] + chosen
        x,y=min((p for p in points if min(math.dist(p,q) for q in taken)>=1.45),key=lambda p: math.dist(p,(x,y)))
        anchor=(x+.5,y+.65)
        chosen.append(anchor)
        ext["nodes"].append({"kind":"door","id":room,"target":room,"x":anchor[0],"y":anchor[1],"label":label})
        area=cls(w,room,design,label)
        if w<10:
            rival_id=(13,7,5,16)[i]
            rival=next(n for n in ext["nodes"] if n["kind"]=="rival" and n["id"]==rival_id)
            ext["nodes"].remove(rival)
            area.node("rival",rival_id,18 if i%2 else 9,11 if design==1 else 8)
        rendered=area.write()
        file=art/(area.key+".png")
        destination=out/f"{w:02}_{design}.png"
        if i%2==0:
            file.replace(destination)
        else:
            file.unlink()
        rendered["image"]=f"overworld/buildings/{w:02}_{design}"
        world["areas"].append(rendered)
        X,Y=int(anchor[0]*16),int(anchor[1]*16)
        shade=(47,39,46)
        stripe=(123,214,220) if design else (240,179,88)
        if w==10:
            d.rectangle((X-17,Y-42,X+17,Y-4),fill=(53,38,69),outline=(159,113,143),width=2)
            d.rectangle((X-10,Y-34,X+10,Y-4),fill=(29,24,46))
            d.line((X-16,Y-40,X+16,Y-40),fill=stripe,width=2)
        d.polygon(((X-12,Y-2),(X+12,Y-2),(X+16,Y+5),(X-15,Y+5)),fill=shade)
        d.line((X-11,Y,X+11,Y),fill=stripe,width=2)
        d.rectangle((X+9,Y-25,X+16,Y-3),fill=shade)
        d.rectangle((X+5,Y-27,X+20,Y-18),fill=shade)
        if design:
            d.line((X+9,Y-23,X+16,Y-23),fill=stripe,width=2)
        else:
            d.polygon(((X+12,Y-25),(X+16,Y-22),(X+12,Y-19),(X+8,Y-22)),fill=stripe)
    base.save(out/f"{w:02}_outside.png",optimize=True)
    ext["image"]=f"overworld/buildings/{w:02}_outside"

(duel/"StoryBuildings.json").write_text(json.dumps(story,ensure_ascii=True,separators=(",",":")),encoding="utf-8")
print("Added 44 interiors, 22 reusable layouts, and 11 exterior maps.")

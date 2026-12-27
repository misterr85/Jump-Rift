from pathlib import Path
import json
root=Path(__file__).resolve().parent.parent
duel=root/"outputs/JumpRift/Content/Duel"
crew=[
("LaviRabi","Double Spirit Bomb","pierce",0,"I kept the big one above the clouds. If you stop the first bomb, look up.","Your elevator is down the hall. If the lights flicker, keep going."),
("Demon Fairy","Spore Court Salvo","boost",600,"My fairies like a challenger. Try not to step on their mushrooms.","My court's wings are yours to borrow. Take them below."),
("Easytyki","Do It Later","stun",0,"Yeah, RVS said I had to stop you. Let's sit down first.","You can go. I'll catch up. Probably."),
("Madame Tilt","Familiar Spiral","ward",0,"Two cats, one dog, and one visitor. Somebody tell the dog when to spin.","Good. They needed the exercise. The door is yours."),
("Shimbelushi","Ushi Twin Barrage","draw",1,"Shim: I'll take the high trail. Bel: Cool, I'll make the entrance look good.","Shim: You read both angles. Bel: That's annoyingly stylish."),
("Yewfy","Crimson Supernova","burn",1000,"You can see the tears. Now see what they do when a star catches fire.","I didn't think you'd still be here when the light went out."),
("Jasmine & PNGWins","Twin Signal","guard",800,"Jasmine: I'll call it. PNGWins: I'll finish the pattern.","Jasmine: Clear. PNGWins: Let them through."),
("Randy Hayes","Mountain Stampede","pierce",0,"The gate is behind me. Don't worry about the mountain behind the gate.","You held your ground. The mountain didn't."),
("Naztradamix","Crossed Frequencies","weaken",750,"This floor catches signals the others can't hear. Yours came through loud and clear.","Use my receiver when the credits start to break."),
("Alfred Solidus","Solidus Strike","guard",650,"Visitor log, first entry. I'm Alfred Solidus. The rest of the crew is expecting you.","You passed inspection. Go find Naztradamix."),
("Brittany Smallz","Close-Range Break","boost",600,"If that message brought you downstairs, you already know more than the crew above.","You were right to follow it. Keep your eyes on the floor numbers."),
("Jaboody Pops","Royal Decoy","stun",0,"Justin calls it a distraction. I call it making an entrance.","I'll save the big entrance for the person at the bottom."),
("Krigster","Sound System Shockwave","weaken",800,"The door only opens on the downbeat. You can listen from the other end of the room.","Nice timing. The next floor doesn't keep a beat."),
("DrakeorDaddy","Tidal Hammer","guard",1000,"The pressure down here could crush the lift. That's why I'm holding it open.","Get aboard. I can keep the shaft from closing a little longer."),
("Neoman","Mirror Rush","draw",1,"They say I look like Lewie. Good. Then you'll know which moves I changed.","Take the stairs if the elevator stalls. That's the move Lewie never uses."),
("Jaboody Justin","Mallet Bonk","pierce",0,"Testing the low voice. Testing the big mallet. Which one do you want to hear first?","Okay, the voice changer stays. You can keep the card."),
("Lewnatic Live","Retro Sprite Flood","draw",2,"I cleared the save slots. That means everyone from the old games gets to come out at once.","You got through all of them. There had better be a continue downstairs."),
("YaboiDame","Stand Together","boost",900,"When I raise my fist, my crew stands with me. Let's see who stands with you.","Your people showed up. Take that with you to the bottom."),
("AO Shrimp","Worldbreaker Stomp","burn",1200,"The canvas is the whole floor. I only need one good stomp to sign it.","You stayed on your feet. That's a finish worth painting."),
("Jublett & Hoonbaba","Golden Meteor Rain","burn",1400,"Jublett: Did you bring the gold? Hoonbaba: I brought enough to change the weather.","Jublett: That's the last of it. Hoonbaba: The bottom floor is yours."),
("Bungusly","JumpVerse Collapse","weaken",1100,"RVS was the face on the broadcast. I'm the one who kept the machine running when you shut it down.","The count has stopped for real. The people on both sides of every gate are still there.")
]
extra=[
("crew-05-shim","Shim","Trailside Sweep","ward",0),
("crew-05-bel","Bel","Hipster Crossfire","boost",350)
]
cards=[]
for i,(name,move,effect,value,before,won) in enumerate(crew,1):
    row={"id":f"crew-{i:02d}","name":name,"move":move,"effect":effect,"value":value,
        "atk":min(4950,2425+i*100),"def":min(4800,2100+i*115),"before":before,"won":won,"art":f"overworld/crew{i:02d}"}
    if i==3:
        row.update(atk=0,**{"def":0},kind="magic")
    if i==1:
        row.update(atk=4800,**{"def":4300})
    cards.append(row)
for key,name,move,effect,value in extra:
    cards.append({"id":key,"name":name,"move":move,"effect":effect,"value":value,"atk":1975,"def":1800,
        "art":"overworld/crew05"})
out={"crew":cards,"message":"it's never that easy. Take the elevator down to save the JumpVerse."}
(duel/"Finale.json").write_text(json.dumps(out,ensure_ascii=False,indent=2),encoding="utf-8")
script=root/"outputs/Jump Rift - Story Script.md"
content=script.read_text(encoding="utf-8").split("\n## Castle Factory")[0]
content+="\n## Castle Factory\n\n"
for i in list(range(10,0,-1))+[0]+list(range(11,22)):
    if not i:
        content+="### RVS · Gridiron Chamber\n\nRVS confronts the player on his private orange-and-black football field. After the duel, the game runs the apparent ending and credits. The credits glitch and display the following message.\n\n> "+out["message"]+"\n\nThe player returns to the castle and uses the elevator. Each stop stays locked until its crew member loses.\n\n"
    else:
        card=cards[i-1]
        content+=f"### {card['name']}\n\n**Challenge**  \n{card['before']}\n\n**After victory**  \n{card['won']}\n\n"
script.write_text(content,encoding="utf-8")

from pathlib import Path
import json
import collections

root = Path(__file__).resolve().parent
art = {(0,0):'vash',(0,1):'meryl',(0,2):'milly',(0,3):'wolfwood',(0,4):'knives',(0,5):'legato',
       (1,0):'amuro',(1,1):'char',(2,0):'goku',(2,1):'vegeta',(3,2):'naruto',(4,0):'ichigo'}
sprites = {'vash','meryl','wolfwood','knives','amuro','char','goku','vegeta'}
worlds, cards = [], []
effects = {'Ward':('ward',0),'Draw':('draw',1),'Stun':('stun',0),'Pierce':('pierce',0),
           'Weaken':('weaken',350),'Burn':('burn',350),'Heal':('heal',500),'Boost':('boost',300)}
world = 'Trigun'
worlds.append(world)
index = 0
for line in (root/'characters.txt').read_text(encoding='utf-8').splitlines():
    if line.startswith('@'):
        world = line[1:]
        worlds.append(world)
        index = 0
        continue
    name,atk,defense,attack,effect,ability = line.split('|')
    series = worlds.index(world)
    portrait = art.get((series,index),'')
    cards.append(dict(id=f'{series:02d}-c{index:02d}', series=series, kind='character', name=name,
                      atk=int(atk), defense=int(defense), title=attack, ability=ability,
                      effect=effects[effect][0], value=effects[effect][1], art=portrait,
                      sprite=portrait if portrait in sprites else ''))
    index += 1

index = theater = 0
for line in (root/'support.txt').read_text(encoding='utf-8').splitlines():
    if line.startswith('@'):
        series = worlds.index(line[1:])
        index = theater = 0
        continue
    if line.startswith('#'):
        cards.append(dict(id=f'{series:02d}-f{theater:02d}', series=series, kind='field',
                          name=line[1:], effect='field', value=20, variant=theater))
        theater += 1
        continue
    name,effect,value = line.split('|')
    cards.append(dict(id=f'{series:02d}-m{index:02d}', series=series, kind='magic', name=name,
                      effect=effect, value=int(value)))
    index += 1

assert len(worlds) == 10
assert len({c['id'] for c in cards}) == len(cards) == 400
for series in range(10):
    assert collections.Counter(c['kind'] for c in cards if c['series'] == series) == {
        'character':25, 'magic':12, 'field':3}
dest = root.parent/'outputs'/'JumpRift'/'Content'/'Duel'/'Cards.json'
dest.write_text(json.dumps({'worlds':worlds,'cards':cards}, ensure_ascii=False, indent=2)+'\n',encoding='utf-8')
print('Validated 400 cards, 10 sets.')

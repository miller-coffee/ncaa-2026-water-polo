"""Check both the source data and offline game copy without running TTS."""
from pathlib import Path
import csv, struct

root=Path(__file__).resolve().parents[1]
league=root/'Content/League'
def table(name):
    return list(csv.reader((league/name).open(encoding='utf-8-sig'),delimiter='\t'))
roster={(r[0],r[1],r[2]) for r in table('roster.tsv')}
lineup=table('lineup.tsv')
assert len(lineup)==112 and len({(team,cap) for team,_,cap,_ in lineup})==112
teams={row[0] for row in lineup}
assert len(teams)==16
for t in teams:
    assert sorted(int(row[1]) for row in lineup if row[0]==t)==list(range(7))
expected=set()
for team,slot,cap,name in lineup:
    assert (team,cap,name) in roster
    for tag in ('name','take','pass','foul','miss','score'):
        expected.add(tag+'-'+team+cap)
for group in 'lead tie trail extend extra penalty steal save block post restart collect link whistle wide finish shout'.split():
    expected.update(group+str(i) for i in range(6 if group=='shout' else 3))
found=set()
with (league/'Audio/Booth.bin').open('rb') as bank:
    while length:=bank.read(4):
        key=bank.read(struct.unpack('<i',length)[0]).decode('ascii')
        assert key not in found
        found.add(key)
        size=struct.unpack('<i',bank.read(4))[0]
        assert size%2==0 and 4800<size<192000
        samples=bank.read(size)
        assert len(samples)==size and max(samples)>0
assert found==expected, expected^found
packaged=root/'Builds/Windows/WaterPolo/Content/League'
if packaged.exists():
    for asset in ('lineup.tsv','Audio/Booth.bin','roster.tsv'):
        assert (packaged/asset).read_bytes()==(league/asset).read_bytes()
print(f'{len(teams)} teams, {len(lineup)} roster matches and {len(found)} speech cues passed')

from pathlib import Path
import tempfile,subprocess,csv
src=Path('Source/JumpRift')
base=Path('qa21/strike.cpp').read_text().split('int main()')[0]
s=(src/'RiftSound.cpp').read_text()
h=(src/'RiftHUD.h').read_text()
base=base.replace('struct FRiftBattle{','struct FRiftBattle{int EvadedLanes=0,Fallen=-1;bool bWardSaved=false,bImmune=false;')
base=base.replace('struct ARiftHUD{','''#include <set>
using uint32=unsigned;using uint64=unsigned long long;
struct ARiftHUD {
 bool bAudioDisabled=false;
 std::vector<std::string> cues;
 void BankFx(const TCHAR* name,const TCHAR*,float=1){cues.push_back(name);}
 void QueueVoice(int,const TCHAR*){}
'''+h[h.index('    static constexpr double ReleaseCue'):h.index('    void BankFx')])
code=base+s[s.index('void ARiftHUD::StrikeAudio'):s.index('void ARiftHUD::QueueVoice')]+'''
int main(){
 ARiftHUD g;g.Duel.Cards.push_back({"00-c00"});int n=0;
 std::set<std::string> bank;
 for(int series=0;series<10;series++)for(int k=0;k<25;k++){
 g.Duel.Cards[0].Id=FString::Printf("%02d-c%02d",series,k);
 std::string prev;std::set<std::string> hits;
 for(int mode=0;mode<9;mode++)for(int rep=0;rep<10;rep++){
 g.StrikeNumber+=2;AttackVariation=rep+1;g.cues.clear();g.LastBattle={};
 auto& b=g.LastBattle;
 if(mode==1)b.EvadedLanes=b.HitLanes;
 if(mode==2)b.bWardSaved=true;
 if(mode==3)b.bImmune=true;
 if(mode==4)b.Lanes[1].bRestored=true;
 if(mode==5)b.Lanes[0].bPierced=true;
 if(mode==6)b.Fallen=2;
 g.StrikeAudio(0,true);
 if(mode==7)g.CancelStrikeAudio();
 if(mode!=8)for(int r=0;r<3;r++)g.StrikeAudio(.16);
 for(double t:{.42,.42,.53,.67,.67,1.,1.3})g.StrikeAudio(t);
 assert(g.cues.size()==(mode==7?1:mode==8?2:mode==6?4:3));
 if(mode==0){assert(prev!=g.cues[2]);prev=g.cues[2];hits.insert(prev);if(rep==9)assert(hits.size()>=3);}
 if(mode==1)assert(g.cues[2]=="dash");
 if(mode==2||mode==3)assert(g.cues[2]=="block");
 if(mode==4)assert(g.cues[2]=="clear");
 if(mode==5)assert(g.cues[2]=="metal");
 bank.insert(g.cues.begin(),g.cues.end());n++;
 }}
 std::cerr<<n<<" attack cue tests passed."<<std::endl;
 for(auto& k:bank)std::cout<<k<<std::endl;
}
'''
with tempfile.TemporaryDirectory() as temp:
 p=Path(temp)/'audio.cpp';p.write_text(code)
 subprocess.run(['g++','-std=c++20','-I'+str(src),str(p),'-o',temp+'/test'],check=True)
 used=set(subprocess.check_output([temp+'/test'],text=True).splitlines())
 keys=set(r['Game cue'] for r in csv.DictReader(open('qa20/fxin/FX.csv')))
 assert used<=keys
 print(len(used),'distinct clips reached across 250 regular fighter IDs. Other card, boss and special cues:',', '.join(sorted(keys-used)))

"""Compile actual staged rules functions against small deterministic UE substitutes."""
from pathlib import Path
import sys,tempfile,subprocess
d=Path(sys.argv[1])
h=(d/'RiftRules.h').read_text()
c=(d/'RiftRules.cpp').read_text()
def section(src,a,b):
    i=src.index(a)
    return src[i:src.index(b,i)]
src=r'''
#include "RiftCombat25.h"
#include <algorithm>
#include <string>
#include <cstdio>
#include <cassert>
#include <vector>
using int32=int; using int64=long long; using uint64=unsigned long long; using uint8=unsigned char;
#define TEXT(x) x
#define INDEX_NONE -1
struct FString: std::string {
 using std::string::string;
 FString(const std::string& v):std::string(v){}
 const char* operator*() const {return c_str();}
 template<class...A> static FString Printf(const char* f,A...a){char b[1024];snprintf(b,sizeof b,f,a...);return b;}
};
namespace FMath{template<class T>T Min(T a,T b){return std::min(a,b);}
template<class T>T Max(T a,T b){return std::max(a,b);}}
enum class ERiftEffect {None,Pierce,Fisherman};
struct Card25 {FString Id="A",Name="Blocker",Attack="Move"; int Base=0; ERiftEffect Effect=ERiftEffect::None;};
struct Cards25:std::vector<Card25>{bool IsValidIndex(int n)const{return n>=0&&n<int(size());}};
struct FRiftUnit {int Card=-1,Stun=0,DefDamage=0,FlatDefense=0,Skill=0;
bool bSpent=false,bWard=false,bSecondWard=false,bPrideUsed=false,bEffectsNegated=false,bEvadedThisTurn=false,bGateArmed=false,bZeroAttack=false,bOneDefense=false;};
struct FRiftSeat {FRiftUnit Units[3];int LP=20000,Magic[3]={-1,-1,-1};bool bSkipBattle=false;
 int CountUnits()const{int n=0;for(auto& u:Units)n+=u.Card>=0;return n;}};
'''+section(h,'struct FRiftBattle','struct FRiftDuel')+r'''
struct FRiftDuel {
 uint64 ResolutionSerial=0;
 int Winner=-1,Active=0,Boss=5,Field=-1,FieldOwner=-1;
 static constexpr int SpreadTarget=-2;
 FRiftSeat Seats[2];Cards25 Cards;bool bBattle=true;
 FRiftDuel(){Cards.resize(6);for(int i=0;i<6;++i)Cards[i].Base=i; Seats[0].Units[0].Card=0;Seats[1].Units[0].Card=1;}
 int Atk(int,int)const{return 1500;}
 int MaxDef(int s,int i)const{return 1200+Seats[s].Units[i].FlatDefense;}
 int Def(int s,int i)const{return std::max(0,MaxDef(s,i)-Seats[s].Units[i].DefDamage);}
 bool HasSkill(int s,int i,int k)const{return Seats[s].Units[i].Skill==k;}
 void Destroy(int s,int i,bool=true){Seats[s].Units[i].Card=-1;}
 void Damage(int s,int loss){Seats[s].LP-=loss;}
 void Log(FString){}
 int Strongest(int)const{return 0;}
 bool CanAttack(int)const; int DirectAttackers()const;int TeamDirectAttack();bool CanSpreadAttack(int)const;
 FString Forecast(int,int,bool=false)const;FRiftBattle Attack(int,int);
};
'''+section(c,'bool FRiftDuel::CanAttack','bool FRiftDuel::CanSpreadAttack')+section(c,'bool FRiftDuel::CanSpreadAttack','\n}')+'\n}\n'+section(c,'FString FRiftDuel::Forecast','bool FRiftDuel::MillDraw')+r'''
int main(){
 using namespace RiftCombat25;
 for(int ms=-100;ms<=1140;ms++){
  float t=ms/1000.f;
  if(ms<420)assert(Drain(t,false)==0 && Drain(t,true)==0);
  else assert(Drain(t,true)==1);
  assert(Fold(t,false)<=Fold(t+.001f,false));
 }
 assert(Drain(.72f,false)>.999f && Fold(.16f,false)==1 && Fold(0,true)==1);
 puts("M141 M161 M162 timing and fold boundaries passed");
 for(int mode=0;mode<3;mode++){
  FRiftDuel g;auto& u=g.Seats[1].Units[0];u.bWard=mode!=0;
  if(mode==2)g.Cards[0].Effect=ERiftEffect::Pierce;
  auto f=g.Forecast(0,0);
  assert(f==(mode==1?"1 DEF / Ward spent":mode==2?"0 DEF / Ward pierced / Falls":"0 DEF / Falls"));
  assert(g.ResolutionSerial==0);
  auto a=g.Attack(0,0);auto l=a.Lanes[0];
  assert(l.Before==1200 && l.After==(mode==1) && l.bPierced==(mode==2) && l.bWard==(mode==1));
  assert(l.bFallen==(mode!=1) && g.Seats[1].LP==20000);
  assert(!g.Attack(0,0).bValid && g.ResolutionSerial==1);
  uint64 seen=0;assert(Accept(a.ResolutionId,seen)&&!Accept(a.ResolutionId,seen));
 }
 puts("U041 U042 U043 U161 ordinary, Ward, Pierce, duplicate submission and presentation passed");
 FRiftDuel g;g.Cards[0].Id="crew-08";g.Cards[1].Id="crew-09";
 auto& units=g.Seats[1].Units;units[1].Card=2;units[2].Card=3;
 units[1].bWard=true;units[1].DefDamage=units[2].DefDamage=500;
 assert(g.Forecast(0,-2,true).find("Ward spent")!=FString::npos && g.ResolutionSerial==0);
 auto a=g.Attack(0,-2);assert(a.Lanes[0].bEvaded&&a.Lanes[1].bWard&&a.Lanes[1].After==1&&a.Lanes[2].bFallen);
 for(auto& l:a.Lanes)assert(l.ResolutionId==1 && l.MaxBefore==1200 && l.PowerAtImpact==750);
 puts("M143 spread lane snapshots passed");
 FRiftDuel b;assert(b.Forecast(0,-1).find("Blocker")!=FString::npos&&!b.Attack(0,-1).bValid);
 b.Seats[0].Units[0].Skill=19;assert(b.Forecast(0,-1).find("Skill 19")!=FString::npos);
 assert(b.Attack(0,-1).LifeLoss==1500&&b.ResolutionSerial==1);
 FRiftDuel t;t.Seats[1].Units[0].Card=-1;
 assert(t.TeamDirectAttack()==1500&&t.TeamDirectAttack()==0&&t.ResolutionSerial==1);
 puts("U044 direct blocker, skill 19 and team direct passed");
}
'''
with tempfile.TemporaryDirectory() as td:
    exe=Path(td)/'probe'
    subprocess.run(['g++','-std=c++17','-I',str(d),'-x','c++','-','-o',str(exe)],input=src,text=True,check=True)
    subprocess.run([exe],check=True)

#include <algorithm>
#include <vector>
#include <cmath>
#include <iostream>
#include <sstream>
#include <cassert>
#include <string>
#include <cstring>
#include <cstdio>
#include <cstdint>
using int32=int;using uint8=unsigned char;using TCHAR=char;
#define TEXT(s) s
#define UE_ARRAY_COUNT(x) (sizeof(x)/sizeof(x[0]))
constexpr int INDEX_NONE=-1;constexpr float PI=3.1415926f;
struct FString:std::string{
using std::string::string;
int Len()const{return size();} bool StartsWith(const char*s)const{return starts_with(s);}
const char* operator*()const{return c_str();}
template<class...A> static FString Printf(const char*f,A...a){char b[200];snprintf(b,sizeof b,f,a...);return b;}
};
struct FMath{
static float Clamp(float v,float l,float u){return std::clamp(v,l,u);}
static float Max(float x,float y){return std::max(x,y);} static float Sqrt(float x){return sqrtf(x);}
static float Sin(float x){return sinf(x);}static float Cos(float x){return cosf(x);}
static float Lerp(float x,float y,float a){return x+(y-x)*a;}
static float SmoothStep(float x,float y,float v){return Clamp((v-x)/(y-x),0,1);}
};
namespace FCrc {static int StrCrc32(const char*) {return 1;}}
struct FVector2D{
 double X=0,Y=0;
 constexpr FVector2D()=default;
 constexpr FVector2D(double x,double y):X(x),Y(y){}
 FVector2D operator+(FVector2D r)const{return {X+r.X,Y+r.Y};}
 FVector2D operator-(FVector2D r)const{return {X-r.X,Y-r.Y};}
 FVector2D operator*(double s)const{return {X*s,Y*s};}
 FVector2D GetSafeNormal()const{auto d=hypot(X,Y);return d?(*this)*(1/d):*this;}
 static const FVector2D ZeroVector;
};
const FVector2D FVector2D::ZeroVector{};
using FLinearColor=float;
constexpr float Gold=.74,Cyan=.68,Ink=.01,Coral=.55,Ivory=.95;
float Alpha(float a,float b){return a*b;}
template<class T>struct TArray:std::vector<T>{
 bool IsValidIndex(int i)const{return i>=0&&i<(int)this->size();}
 bool IsEmpty()const{return this->empty();}
 void Reserve(int n){this->reserve(n);}
 T& AddDefaulted_GetRef(){return this->emplace_back();}
 void Reset(){this->clear();}
};
struct FCanvasUVTri{FVector2D V0_Pos,V1_Pos,V2_Pos,V0_UV,V1_UV,V2_UV;float V0_Color,V1_Color,V2_Color;};
constexpr int SE_BLEND_Translucent=0,GWhiteTexture=1;
struct FCanvasTriangleItem{TArray<FCanvasUVTri>& m; int texture;int BlendMode=0;};
struct FRiftBattle{bool bValid=true,bSpread=false;int Card=0,Target=0,Side=0,LifeLoss=20,HitLanes=7;struct FLane{bool bWard=false,bPierced=false,bImmune=false,bRestored=false,bEvaded=false,bFallen=false;int Before=1200,After=400;}Lanes[3];};
struct Card{FString Id;int Base=0;};
struct Match{TArray<Card> Cards;};
struct FFrame{float X,Y,W,H;};
// The sound harness injects its own per-HUD event counter.
static uint64_t AttackVariation=1;
struct ARiftHUD{
 Match Folio,Duel;FRiftBattle LastBattle;bool bFolio=false,bReduceFlashes=false,bReducedMotion=false,bLowEffects=false;
 FVector2D Origin;float Scale=1;
 ARiftHUD* Canvas=this;
 std::ostringstream geom;std::string labels;int triangles=0;
 FVector2D Zone(int s,int l){return {s?1381.-180*l:219.+180*l,534.-l*8};}
 void Point(FVector2D v){assert(std::isfinite(v.X)&&std::isfinite(v.Y));geom<<v.X<<","<<v.Y<<" ";}
 void DrawItem(FCanvasTriangleItem& item){for(auto&f:item.m){geom<<"t";Point(f.V0_Pos);Point(f.V1_Pos);Point(f.V2_Pos);triangles++;}}
 void Ring(FVector2D p,float a,float b,float,float w,float c,float d){geom<<"r";Point(p);geom<<a<<b<<w<<c<<d;}
 void Line(FVector2D a,FVector2D b,float,float w){geom<<"l";Point(a);Point(b);geom<<w;if(bReducedMotion)assert(hypot(a.X-b.X,a.Y-b.Y)<100);}
 void Box(FFrame r,float){assert(r.W<600&&r.H<90);}
 void Fit(const FString& s,FFrame,float,float,int){if(s!="LP")labels+=s;}
 void FieldStrike(float,FVector2D,FVector2D,FLinearColor);
 void draw(float t){geom.str("");labels.clear();triangles=0;FieldStrike(t,bFolio?FVector2D(755,390):FVector2D(300,397),bFolio?FVector2D(1050,323):FVector2D(1381,417),.55);}
};
#include "RiftField.inl"
int main(){
 for(int side=0;side<2;++side)for(int src=0;src<3;src++)for(int dest=0;dest<3;dest++)
 for(auto id:{"00-c00","00-c01","00-c02","00-c04","00-c05","00-c07","00-c20","02-c08"})
 for(int alt:{1,2}){
 ARiftHUD h;h.Duel.Cards.push_back({id});h.LastBattle.Side=side;h.LastBattle.Target=dest;AttackVariation=alt;
 for(float t:{.16f,.41999f,.42f}){
 h.geom.str("");h.labels.clear();
 h.FieldStrike(t,h.Zone(side,src)-FVector2D(0,122),h.Zone(1-side,dest)-FVector2D(0,117),.55);
 assert(!h.geom.str().empty());assert(h.labels.empty()==(t<.42f));
 }}
 std::cout<<"288 lane, direction and variation combinations passed at 160 ms release and 420 ms contact."<<std::endl;
 AttackVariation=1;
 int tests=0;std::string marks[3];
 for(int f=0;f<16;f++)for(int side=0;side<2;side++)for(const char* id:{"00-c00","00-c01","00-c02","00-c04","00-c05","00-c07","00-c20","02-c08"})for(int mode=0;mode<9;mode++){
 ARiftHUD g;g.bFolio=f&1;g.bReduceFlashes=f&2;g.bLowEffects=f&4;g.bReducedMotion=f&8;g.Duel.Cards.push_back({id});g.Folio.Cards=g.Duel.Cards;
 auto& b=g.LastBattle;b.Side=side;
 auto& h=b.Lanes[0];h.bWard=mode==0;h.bPierced=mode==1;h.bRestored=mode==2;h.bImmune=mode==3;h.bEvaded=mode==4;h.bFallen=mode==5;b.bSpread=mode==6;b.Target=mode==7?-1:0;
 if(b.bSpread){h.bWard=true;b.Lanes[1].bPierced=true;b.Lanes[2].bRestored=true;}
 auto before=b;std::string base;
 for(float t:{-.01f,0.f,.1599f,.16f,.31f,.41999f,.42f,.51f,.9f,1.139f,1.14f}){
  g.draw(t);tests++;
  auto result=g.geom.str();
  AttackVariation=2;g.draw(t);tests++;
  assert(!memcmp(&before,&b,sizeof b));
  if(g.bReducedMotion)assert(result==g.geom.str());
  if(t==.31f && !g.bReducedMotion && !g.bLowEffects && !g.bReduceFlashes && !b.bSpread && mode==8)
   assert(result!=g.geom.str());
  if(t==.42f && !g.bReducedMotion && !g.bLowEffects && !g.bReduceFlashes && mode==8 && !strcmp(id,"00-c04"))
   assert(result!=g.geom.str());
  if(t>=0.f&&t<1.14f) assert(g.labels.empty()==(t<.42f));
  AttackVariation=3;g.draw(t);tests++;assert(g.geom.str()==result);
  AttackVariation=1;
  assert(!memcmp(&before,&b,sizeof b));
  if(t<0||t>=1.14f){assert(result.empty()&&g.labels.empty());continue;}
  if(t<.42f)assert(g.labels.empty());else assert(!g.labels.empty());
  if(g.bReducedMotion){
    if(t==0||t==.16f||t==.42f)base=result;else assert(base==result);
    if(t==.42f&&mode<3)marks[mode]=result;
  }
  if(g.bLowEffects&&t>=.16f&&t<.42f)assert(g.triangles<=42);
 }
 }
 assert(marks[0]!=marks[1]&&marks[1]!=marks[2]&&marks[0]!=marks[2]);
 std::cout<<tests<<" draw calls passed"<<std::endl;
}

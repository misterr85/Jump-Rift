"""Compile the production backdrop path with trace-only rendering primitives."""
from pathlib import Path
from tempfile import TemporaryDirectory
from subprocess import run
s=(Path(__file__).resolve().parent.parent/'Source/JumpRift/RiftDraw.cpp').read_text()
src=s[s.index('void ARiftHUD::DrawBackdrop()'):s.index('void ARiftHUD::DrawTop()')]
blur=s[s.index('void ARiftHUD::DrawLowerBlur'):s.index('void ARiftHUD::DrawBattlePreview')]
assert 'Texture(Key)' in blur and 'ArenaDisplayed' not in blur
test=r"""
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>
using int32=int;
using FString=std::string;
#define TEXT(x) x
constexpr float PI=3.14159265f;
using FLinearColor=int;
constexpr int White=1, Gold=2, Panel=3, Ink=4, Ivory=5;
int Alpha(int c,float a){assert(a>=0&&a<=1);return c;}
namespace FMath{using std::sin;float Sin(float a){return sin(a);}float Fmod(float a,float b){return std::fmod(a,b);}}
struct FFrame{float X,Y,W,H; bool operator==(const FFrame&)const=default;};
struct ARiftHUD{
 bool bGrid,bPlainBoard,bReducedMotion,bLowEffects,bFixedBackdrop,bReduceFlashes,bReviewZoom,videoReady,hasStill;
 double Now,TheaterAt=0;float ArtZoom;
 FString PreviousTheater="old",scene,blur;FFrame geometry={};
 int videoRequests=0,glows=0,flashes=0,edges=0,solid=0;
 FString TheaterKey(){return bGrid?"overworld/gridiron":"location";}
 bool Texture(const FString&){return hasStill;}
 bool DrawVideoFrames(const FString& key,FFrame bg,double t,bool loop){
    assert(key==TheaterKey()&&t==Now-TheaterAt&&loop);
    ++videoRequests;
    if(videoReady){scene="__rift_arena_stream";geometry=bg;}
    return videoReady;
 }
 void DrawLowerBlur(const FString& k,FFrame b){assert(b==geometry);blur=k;}
 void Picture(const FString& k,FFrame b,int,bool=false,bool=false){
    if(k=="glow"){++glows;return;}
    if(k=="fade"||k=="old")return;
    scene=k;geometry=b;
 }
 void Box(FFrame b,int c){
    if(c==Panel){++solid;assert(b.W==1600&&b.H==900);}
    if(c==Ivory)++flashes;
    if(c==Ink&&b.W<1600){++edges;assert(b.W<=18&&b.H<=696);}
 }
 void DrawBackdrop();
};
""" +src+r"""
int main(){
 int count=0;
 for(unsigned mask=0;mask<512;++mask)
 for(float z:{1.0f,1.14f})
 for(double t:{0.0,.45,1.0}) {
    ARiftHUD h{};
    h.bGrid=mask&1;h.bPlainBoard=mask&2;h.bReducedMotion=mask&4;h.bLowEffects=mask&8;h.bFixedBackdrop=mask&16;
    h.bReduceFlashes=mask&32;h.bReviewZoom=mask&64;h.videoReady=mask&128;h.hasStill=mask&256;
    h.ArtZoom=z;h.Now=t;
    h.DrawBackdrop();++count;
    if(h.bPlainBoard){
        assert(h.solid==1&&h.scene.empty()&&h.blur.empty()&&!h.glows&&!h.flashes&&!h.videoRequests);
        continue;
    }
    assert(!h.solid&&h.blur==h.scene&&h.videoRequests==!h.bReducedMotion);
    if(h.videoReady&&!h.bReducedMotion)assert(h.scene=="__rift_arena_stream");
    else if(!h.hasStill)assert(h.scene=="arena");
    else assert(h.scene==(h.bGrid?"overworld/rvs-arcade-preview":"location"));
    float zoom=h.bGrid||h.bReducedMotion||h.bFixedBackdrop?1.f:h.bReviewZoom?1.18f:z;
    assert(h.geometry.W==1600*zoom&&h.geometry.H==900*zoom);
    assert(h.geometry.X==800-800*zoom&&h.geometry.Y==450-450*zoom);
    assert(h.glows==((h.bGrid||h.bReducedMotion||h.bLowEffects)?0:42));
    bool transition=!h.bGrid&&t<.9;
    assert(h.flashes==(transition&&!h.bReducedMotion&&!h.bReduceFlashes));
    assert(h.edges==2*(transition&&(h.bReducedMotion||h.bReduceFlashes)));
 }
 printf("%d backdrop paths passed\n",count);
}
"""
with TemporaryDirectory() as out:
    path=Path(out)/'test.cpp'
    path.write_text(test)
    run(['g++','-std=c++20','-Werror','-Wall','-fsanitize=undefined','-fno-sanitize-recover=all',str(path),'-o',out+'/test'],check=True)
    run([out+'/test'],check=True)

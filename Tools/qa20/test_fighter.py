from pathlib import Path
import subprocess as sp,tempfile
base=Path(__file__).resolve().parents[1]/'Source/JumpRift'
s=(base/'RiftDraw.cpp').read_text()
f=(base/'RiftFolio.inl').read_text()
def cut(s,a,b):return s[s.index(a):s.index(b,s.index(a))]
p = '''
#include <cassert>
#include <cmath>
#include <algorithm>
#include <iostream>
using int32=int;
struct FMath{static float SmoothStep(float a,float b,float c){return std::clamp((c-a)/(b-a),0.f,1.f);}};
int main(){
 int count=0;
 for(bool bReduceFlashes : {false,true})
 for(int i=-1;i<=1150;i++){
 const bool bReducedMotion=true;
 const float T=i/1000.f, Beat=T;
 const bool Contact=T>=.42f;
 int FolioTrial=1;
'''+cut(s,'    const int32 Pose = Beat','    if (LastBattle.bValid &&')+cut(f,'    const bool Cast = T','    auto Shadow')+cut(f,'    const bool Quiet =','    const FLinearColor Red')+cut(f,'    const float Opacity =','    if (!Direct')+'''
 assert(Cast==(i>=160 && i<720));
 assert(Windup==(i>=0 && i<160));
 assert(Opacity==(i<420?1.f:i<720?.38f:0.f));
 for(int n=1;n<=240;n++){
 int index=PoseFrame(n);
 assert(index>=0 && index<n);
 assert(index==(i<160?0:i<720?n/2:n-1));
 count++;
 }
 }
 std::cout<<count<<" frame and Folio checks passed\\n";
}
'''
with tempfile.TemporaryDirectory() as w:
 src=Path(w)/'test.cpp';src.write_text(p)
 sp.run(['g++','-std=c++20','-Wall','-Wextra','-fsanitize=undefined',str(src),'-o',w+'/test'],check=True)
 sp.run([w+'/test'],check=True)

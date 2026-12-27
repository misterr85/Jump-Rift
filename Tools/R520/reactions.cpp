#include <initializer_list>
#include "RiftReactions40.h"
#include <cassert>
#include <cstdio>
using namespace RiftReactions40;
Table duel(bool Defender=true)
{
    Table t;
    t.Summon(0,0);t.Summon(0,1);
    if(Defender)t.Summon(1,0);
    assert(t.Select(0));return t;
}
int main()
{
    {auto t=duel();t.Summon(1,1);int n=t.Commit(0);t.SwapTargets();assert(t.Resolve(n)&&t.Board[1][1].Defense()==800&&t.Board[1][0].Damage==0);}
    {auto t=duel();int n=t.Commit(0);t.Remove(1,t.Target);assert(!t.Resolve(n)&&t.Life[1]==2400);}
    puts("R31 B001 B002 swapped and removed defender passed");
    for(bool skill:{false,true}){auto t=duel(false);t.Board[0][0].Bypass=skill;int n=t.Commit(-1);t.Summon(1,0);assert(t.Resolve(n)==skill&&t.Life[1]==(skill?0:2400));}
    {auto t=duel();t.Board[1][0].Capacity=800;assert(t.Resolve(t.Commit(0))&&!t.Board[1][0].Id&&t.Life[1]==2400);}
    puts("R32 B003 B004 late blockers, bypass and no spill passed");
    {auto t=duel();int n=t.Commit(0);assert(n&&!t.Commit(0)&&!t.Resolve(n+1)&&t.Resolve(n)&&!t.Resolve(n)&&t.Board[1][0].Damage==2400);}
    {auto t=duel();assert(t.Select(1)&&!t.Board[0][0].Spent&&!t.Board[0][1].Spent);}
    puts("R33 B005 B006 idempotency and reselection passed");
    {auto t=duel();int n=t.Commit(0);t.Remove(0,t.Source);t.Summon(0,0);assert(!t.Resolve(n)&&!t.Board[0][0].Spent&&t.Board[1][0].Damage==0);}
    {auto t=duel();int n=t.Commit(0);t.Board[0][0].Add=-400;t.Resolve(n);assert(t.Impact==2000&&t.Board[1][0].Damage==2000);}
    puts("R34 B007 B008 replacement and post-reaction power passed");
    {auto t=duel();auto& a=t.Board[0][0];a.Printed=300;a.Add=-500;auto& d=t.Board[1][0];d.Damage=100;t.Resolve(t.Commit(0));assert(d.Damage==100);}
    {auto t=duel();t.Board[0][0].Printed=300;auto& d=t.Board[1][0];d.Bonus=500;t.Resolve(t.Commit(0));d.Bonus=0;assert(d.Damage==300&&d.Defense()==2900);}
    puts("R35 B009 B010 floor and persistent damage passed");
    {Fighter f;f.Replacement=1000;f.Add=200;f.Multiplier=2;assert(f.Attack()==2400);f.Reductions=2;assert(f.Loss(1003)==250);}
    puts("R36 B011 B012 modifier order and final floor passed");
    for(auto pick:{Choice::Ward,Choice::Restore,Choice::Decline}){auto t=duel();auto& d=t.Board[1][0];d.Ward=d.Restore=true;d.Capacity=800;t.Resolve(t.Commit(0));assert(t.State==Phase::Save&&t.Rewards[0]==0);assert(t.Save(pick)&&!t.Save(pick));if(pick==Choice::Decline)assert(t.Rewards[0]==1);else assert(t.Rewards[0]==0&&d.Ward==(pick!=Choice::Ward)&&d.Restore==(pick!=Choice::Restore));}
    puts("R37 B013 B014 save before reward and choice passed");
    {auto t=duel();for(auto& f:t.Board[0])f.Survivor=true;t.Summon(0,2);t.Board[0][2].Survivor=true;t.Board[0][2].Bonus=1;t.Batch(3200);assert(!t.Board[0][0].Id&&!t.Board[0][1].Id&&t.Board[0][2].Defense()==1001);}
    for(int s:{0,1}){auto t=duel();t.Active=s;auto& f=t.Board[s][0];f.Damage=2000;auto u=t;assert(t.Triggers(s,f.Id,Order::HealFirst)&&u.Triggers(s,f.Id,Order::BuffFirst));assert(f.Damage==400&&u.Board[s][0].Damage==150);}
    puts("R38 B015 B016 simultaneous loss and controller order passed");
    {auto t=duel();t.Board[0][0].Counter=t.Board[1][0].Counter=true;t.Resolve(t.Commit(0));assert(t.Hits==2&&t.Board[0][0].Damage==2400);}
    {auto t=duel();auto& d=t.Board[1][0];d.Ward=true;d.Capacity=800;int n=t.Commit(0);assert(!t.Pass());t.Resolve(n);assert(t.Active==0&&!t.Pass());t.Save(Choice::Ward);assert(t.Active==1&&d.Defense()==1);}
    puts("R39 B017 B018 one reply and delayed turn passed");
    {auto t=duel();t.Board[0][0].Shield=true;t.Hazard=400;t.Pass();assert(!t.Board[0][0].Shield&&!t.Board[0][0].Damage&&t.Board[1][0].Damage==400);}
    {auto t=duel(false);t.Resolve(t.Commit(-1));assert(t.Winner==0&&!t.DrawPrompt&&!t.Pass()&&!t.Select(0));}
    puts("R40 B019 B020 hazard before expiry and victory priority passed");
}

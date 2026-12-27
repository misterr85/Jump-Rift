#pragma once
#include "RiftReactions40.h"
namespace RiftReactions40
{
struct Practice
{
    Table Game;
    int Scenario=0;
    bool Penalized=false;
    static constexpr int Buttons=16;
    void Start(int Which)
    {
        Scenario=Which;
        Penalized=false;
        Game=Table{};
        auto& G=Game;
        G.Summon(0,0);G.Summon(0,1);
        if (Which!=2) { G.Summon(1,0);G.Summon(1,1); }
        if (Which==0)
        {
            G.Board[1][0].Capacity=1200;
            G.Board[1][0].Ward=G.Board[1][0].Restore=true;
            G.Board[1][1].Capacity=800;
        }
        if (Which==1)
        {
            G.Board[1][0].Counter=G.Board[0][0].Counter=true;
            G.Board[1][1].Reductions=2;
            G.Board[0][1].Printed=1003;
        }
        if (Which==2) G.Board[0][1].Bypass=true;
        if (Which==3)
        {
            for(auto& Row:G.Board) for(auto& F:Row) if(F.Id)
            { F.Damage=2000; F.Survivor=true; }
            G.Board[0][0].Shield=true;
            G.Hazard=1200;
        }
    }
    const char* Title() const
    {
        switch(Scenario)
        {
            case 0:return "Swap and saves / First target has Ward and Restore";
            case 1:return "Counters / Second target halves damage twice";
            case 2:return "Late blocker / Attacker 2 has skill 19";
            default:return "End hazard 1200 / Seat 1 fighter 1 shielded";
        }
    }
    const char* Caption(int I) const
    {
        static const char* const Common[]={"Saves","Counters","Direct","Hazard","Reset","End Turn"};
        static const char* const Choose[]={"Select 1","Select 2","Target 1","Target 2","Direct hit","Heal then buff","Buff then heal","Batch 1200"};
        static const char* const React[]={"Swap lanes","Pull target","Replace source","Late blocker","Minus 400","Resolve"};
        static const char* const Saves[]={"Use Ward","Restore","Decline"};
        if (I<0||I>=Buttons) return "";
        if (I<6) return Common[I];
        I-=6;
        if (Game.State==Phase::Choose && I<8) return Choose[I];
        if (Game.State==Phase::React && I<6) return React[I];
        if (Game.State==Phase::Save && I<3) return Saves[I];
        return "";
    }
    void Press(int I)
    {
        if (!*Caption(I)) return;
        if (I<5) { Start(I==4?Scenario:I);return; }
        auto& G=Game;
        if (I==5) { G.Pass();return; }
        I-=6;
        int Side=G.Active;
        if (G.State==Phase::Save)
        {
            if (!G.Save(I==0?Choice::Ward:I==1?Choice::Restore:Choice::Decline)) G.Note="That save is unavailable.";
            return;
        }
        if (G.State==Phase::Choose)
        {
            if (I<2)
            {
                if (!G.Select(I)) G.Note="Empty or spent fighter.";
            }
            else if (I<=4)
            {
                if (!G.Commit(I==4?-1:I-2)) G.Note="Select a ready fighter and a legal target.";
                else Penalized=false;
            }
            else if (I==7) { G.Batch(1200); G.Note="Batch resolved before survivor bonuses."; }
            else if (!G.Triggers(Side,G.Selected,I==5?Order::HealFirst:Order::BuffFirst)) G.Note="Select a fighter first.";
            else G.Note="Heal and buff applied in chosen order.";
            return;
        }
        if (I==0) G.SwapTargets();
        if (I==1) G.Note=G.Remove(1-Side,G.Target)?"Target left play.":"No target to pull.";
        if (I==2)
        {
            for (int L=0;L<2;++L) if(G.Board[Side][L].Id==G.Source)
            {
                G.Remove(Side,G.Source);G.Summon(Side,L);G.Note="Replacement has a new ID.";
            }
        }
        if (I==3) G.Note=(G.Summon(1-Side,0)||G.Summon(1-Side,1))?"Blocker summoned.":"Both lanes occupied.";
        if (I==4 && !Penalized)
        {
            if (auto* F=G.Find(Side,G.Source)) { F->Add-=400; Penalized=true; G.Note="Power reduced by 400."; }
        }
        if (I==5) G.Resolve(G.Serial);
    }
};
}

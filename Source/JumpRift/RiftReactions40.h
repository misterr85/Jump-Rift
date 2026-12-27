#pragma once
// Experimental two-seat practice rules. No dependencies on campaign or live duel data.
namespace RiftReactions40
{
enum class Phase { Choose, React, Save, Finished };
enum class Choice { Decline, Ward, Restore };
enum class Order { HealFirst, BuffFirst };

struct Fighter
{
    int Id = 0, Printed = 2400, Replacement = -1, Add = 0, Multiplier = 1;
    int Capacity = 3200, Bonus = 0, Damage = 0, Reductions = 0;
    bool Spent = false, Bypass = false, Ward = false, Restore = false, Counter = false;
    bool Shield = false, Survivor = false;
    int Defense() const
    {
        const int Value = Capacity + Bonus - Damage;
        return Value > 0 ? Value : 0;
    }
    int Attack() const
    {
        const int Base = Replacement < 0 ? Printed : Replacement;
        const long long Value = (static_cast<long long>(Base) + Add)*Multiplier;
        return Value < 0 ? 0 : Value > 1000000 ? 1000000 : int(Value);
    }
    int Loss(int Power) const
    {
        // Multiply by 1/2 per reduction, divide exactly once.
        const int N = Reductions < 0 ? 0 : Reductions > 20 ? 20 : Reductions;
        return Power / (1 << N);
    }
};

struct Table
{
    Fighter Board[2][3]{};
    int Life[2] = {2400,2400}, Rewards[2]{}, Active = 0, Winner = -1;
    int NextId = 1, Selected = 0, Source = 0, Target = 0, Serial = 0;
    int Impact = 0, Hits = 0, SaveSide = 0, SaveId = 0, Hazard = 0;
    bool Passing = false, Reply = false, DrawPrompt = false;
    Phase State = Phase::Choose;
    const char* Note = "Select a fighter, then choose a target.";

    Fighter* Find(int Side, int Id)
    {
        if (Id && (Side == 0 || Side == 1))
            for (auto& F : Board[Side]) if (F.Id == Id) return &F;
        return nullptr;
    }
    bool Open() const { return State == Phase::Choose || State == Phase::React; }
    bool Summon(int Side, int Lane)
    {
        if (!Open() || Side<0 || Side>1 || Lane<0 || Lane>2 || Board[Side][Lane].Id) return false;
        Fighter& F=Board[Side][Lane];
        F=Fighter{};
        F.Id=NextId++;
        return true;
    }
    bool Remove(int Side, int Id)
    {
        Fighter* F=Find(Side,Id);
        if (!Open() || !F) return false;
        *F=Fighter{};
        return true;
    }
    bool SwapTargets()
    {
        if (State!=Phase::React) return false;
        auto& Row=Board[1-Active];
        Fighter Old=Row[0]; Row[0]=Row[1]; Row[1]=Old;
        Note="Lane swap. The target keeps its ID.";
        return true;
    }
    bool Select(int Lane)
    {
        if (State!=Phase::Choose || Lane<0 || Lane>2) return false;
        const Fighter& F=Board[Active][Lane];
        if (!F.Id || F.Spent) return false;
        Selected=F.Id;
        Note="Choose a target or switch attacker.";
        return true;
    }
    bool Blocked(const Fighter& Attacker) const
    {
        if (!Attacker.Bypass) for (const auto& F:Board[1-Active]) if (F.Id) return true;
        return false;
    }
    int Commit(int Lane)
    {
        Fighter* F=Find(Active,Selected);
        if (State!=Phase::Choose || !F || F->Spent || Lane < -1 || Lane>2) return 0;
        if (Lane<0 ? Blocked(*F) : !Board[1-Active][Lane].Id) return 0;
        Source=Selected;
        Target=Lane<0 ? 0 : Board[1-Active][Lane].Id;
        F->Spent=true;
        Selected=0;
        Reply=false;
        DrawPrompt=false;
        Impact=Hits=0;
        State=Phase::React;
        Note="Reaction window. Change the board or resolve.";
        return ++Serial;
    }

    // Remove all casualties before granting a survivor bonus.
    void Sweep()
    {
        int Lost[2]{};
        for (int Side=0;Side<2;++Side)
            for (auto& F:Board[Side])
                if (F.Id && F.Defense()==0) { ++Lost[Side]; F=Fighter{}; }
        for (int Side=0;Side<2;++Side)
        {
            Rewards[1-Side]+=Lost[Side];
            for (auto& F:Board[Side]) if (F.Id && F.Survivor) F.Bonus+=500*Lost[Side];
        }
    }
    bool Batch(int Amount)
    {
        if (State!=Phase::Choose || Amount<0 || Amount>1000000) return false;
        for (auto& Row:Board) for (auto& F:Row)
            if (F.Id && !F.Shield) F.Damage+=Amount;
        Sweep();
        return true;
    }
    bool Triggers(int Side,int Id,Order First)
    {
        Fighter* F=Find(Side,Id);
        if (!F || State!=Phase::Choose || Side!=Active) return false;
        // Heal half of current capacity, so order changes the amount healed.
        auto Heal=[&](){ F->Damage-=(F->Capacity+F->Bonus)/2; if (F->Damage<0) F->Damage=0; };
        if (First==Order::HealFirst) Heal();
        F->Bonus+=500;
        if (First==Order::BuffFirst) Heal();
        return true;
    }
    bool Pass()
    {
        if (State==Phase::Finished) return false;
        if (State!=Phase::Choose) { Passing=true; Note="End Turn queued until resolution."; return false; }
        Passing=false;
        Batch(Hazard);
        Hazard=0;
        for (auto& Row:Board) for (auto& F:Row) F.Shield=false;
        Active=1-Active;
        for (auto& F:Board[Active]) F.Spent=false;
        Selected=0;
        DrawPrompt=false;
        Note="Turn passed. Select a fighter.";
        return true;
    }
    void Finish()
    {
        State=Phase::Choose;
        if (Passing) Pass();
    }
    void AfterHit()
    {
        Sweep();
        Fighter* Defender=Find(1-Active,Target);
        Fighter* Attacker=Find(Active,Source);
        if (!Reply && Defender && Attacker && Defender->Counter)
        {
            Reply=true;
            Apply(Active,*Attacker,Defender->Attack());
            return;
        }
        Finish();
    }
    void Apply(int Side,Fighter& F,int Power)
    {
        ++Hits;
        const int Amount=F.Loss(Power);
        F.Damage+=Amount;
        if (F.Defense()==0 && (F.Ward || F.Restore))
        {
            SaveSide=Side; SaveId=F.Id;
            State=Phase::Save;
            Note="Defender chooses a save or declines.";
            return;
        }
        Note=F.Defense()==0 ? "Fallen. No LP spill." : Reply ? "One counter resolved." : "Hit resolved.";
        AfterHit();
    }
    bool Save(Choice Pick)
    {
        if (State!=Phase::Save) return false;
        Fighter* F=Find(SaveSide,SaveId);
        if (!F || (Pick==Choice::Ward && !F->Ward) || (Pick==Choice::Restore && !F->Restore)) return false;
        if (Pick==Choice::Ward) { F->Ward=false; F->Damage=F->Capacity+F->Bonus-1; Note="Ward spent. 1 DEF."; }
        else if (Pick==Choice::Restore) { F->Restore=false; F->Damage=0; Note="Restore spent. Full DEF."; }
        else Note="Save declined.";
        AfterHit();
        return true;
    }
    bool Resolve(int Ticket)
    {
        if (State!=Phase::React || Ticket!=Serial) return false;
        Fighter* A=Find(Active,Source);
        Fighter* D=Find(1-Active,Target);
        if (!A || (Target ? !D : Blocked(*A)))
        {
            Note="Strike cancelled. No damage.";
            Finish(); return false;
        }
        Impact=A->Attack();
        if (D) Apply(1-Active,*D,Impact);
        else
        {
            int& LP=Life[1-Active];
            LP=Impact>=LP ? 0 : LP-Impact;
            ++Hits;
            if (!LP)
            {
                Winner=Active; State=Phase::Finished; Passing=false;
                Note="Victory. No optional reward.";
            }
            else { DrawPrompt=true; Note="Direct hit. Optional draw available."; Finish(); }
        }
        return true;
    }
};
}

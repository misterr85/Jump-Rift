#pragma once
#include "RiftTrials.h"
namespace RiftTrials
{
inline int Locate(const Pile &p, int id)
{
    for (int i = 0; i < p.count; ++i)
        if (p.v[i].id == id)
            return i;
    return -1;
}
struct Stock
{
    Pile deck, hand, fallen, discard, exiled;
    Row field;
    int spells = 0, defeats = 0, ghost = 0, turn = 0, shield = 0, returns[48]{}, used = 0,
        drawPhases = 0;
    bool mull = false, milled = false, battle = false, skipped = false, skipBattle = false, drew = false;
    void Fill(int n)
    {
        for (int i = 0; i < n; ++i)
            deck.Add(Card(100 + i));
    }
    bool Mulligan(int i)
    {
        if (turn || mull || i < 0 || i >= hand.count || !deck.count)
            return false;
        Piece next = deck.Take(0);
        deck.Add(hand.Take(i));
        hand.Add(next);
        mull = true;
        return true;
    }
    bool Mill(int sixth = 5)
    {
        if (milled || battle || skipped || deck.count < 6 || discard.count > 43 || hand.count == 48 ||
            sixth < 0 || sixth >= 6)
            return false;
        Piece pick = deck.Take(sixth);
        for (int j = 0; j < 5; ++j)
        {
            Piece c = deck.Take(0);
            if (c.series == -1)
                ++spells;
            discard.Add(c);
        }
        hand.Add(pick);
        milled = true;
        return true;
    }
    void Lose(Piece p)
    {
        if (fallen.Add(p))
            ++defeats;
    }
    int GraveAtk() const { return 300 * spells; }
    bool Keeper(int id)
    {
        int i = Locate(discard, id);
        if (i < 0 || discard.v[i].series != -2 || battle || skipBattle || skipped || hand.count >= 48)
            return false;
        hand.Add(discard.Take(i));
        skipBattle = true;
        return true;
    }
    bool Battle()
    {
        if (skipBattle || skipped || battle)
            return false;
        battle = true;
        return true;
    }
    bool Bottom(int a, int b, int c)
    {
        if (a == b || b == c || a == c || deck.count > 45)
            return false;
        int ids[] = {a, b, c};
        for (int id : ids)
        {
            int i = Locate(fallen, id);
            if (i < 0 || fallen.v[i].Cost() || fallen.v[i].series < 0)
                return false;
        }
        for (int id : ids)
            deck.Add(fallen.Take(Locate(fallen, id)));
        return true;
    }
    bool Draw(int ally = 0)
    {
        if (drew || hand.count == 48)
            return false;
        Pile &from = ally ? fallen : deck;
        int i = ally ? Locate(from, ally) : 0;
        if (ally && (i < 0 || from.v[i].series < 0))
            return false;
        drew = true;
        skipped = !from.count;
        if (skipped)
            return false;
        hand.Add(from.Take(i));
        ++drawPhases;
        return true;
    }
    bool Exhaust(int id)
    {
        int i = Locate(fallen, id);
        if (i < 0 || exiled.count == 48)
            return false;
        exiled.Add(fallen.Take(i));
        return true;
    }
    int LastPower() const { return Smaller(1000, Larger(0, 12 - deck.count) * 100); }
    int Guardian() const { return deck.count >= 20 ? 500 : 0; }
    bool Retrieve(int id)
    {
        int i = Locate(fallen, id), n = 0;
        if (i < 0 || hand.count == 48)
            return false;
        for (int j = 0; j < fallen.count; ++j)
        {
            bool unique = fallen.v[j].series >= 0;
            for (int k = 0; k < j; ++k)
                if (fallen.v[k].series == fallen.v[j].series)
                    unique = false;
            n += unique;
        }
        if (n < 3)
            return false;
        hand.Add(fallen.Take(i));
        return true;
    }
    bool Ghost(int id)
    {
        int i = Locate(fallen, id), lane = field.Free();
        if (ghost || i < 0 || lane < 0 || field.Find(id) >= 0)
            return false;
        Piece f = fallen.Take(i);
        f.lost = f.MaxDef() - 1;
        f.muted = f.loan = true;
        field.Put(lane, f);
        ghost = id;
        return true;
    }
    bool ExchangeHand(int i, int id)
    {
        int k = Locate(fallen, id);
        if (i < 0 || i >= hand.count || !hand.v[i].Cost() || k < 0 || fallen.v[k].Cost() ||
            fallen.v[k].series < 0)
            return false;
        Exchange(hand.v[i], fallen.v[k]);
        return true;
    }
    void End()
    {
        int i = field.Find(ghost);
        if (i >= 0)
            field.u[i] = {};
        ghost = spells = used = 0;
        milled = battle = skipped = skipBattle = drew = false;
        shield = Larger(0, shield - 1);
        ++turn;
    }
    int Total() const
    {
        int n = 0;
        for (auto &f : field.u)
            n += f.Left();
        return n;
    }
    int Tie(const Stock &other, int lp, int enemy) const
    {
        if (deck.count || other.deck.count)
            return -2;
        int diff = lp == enemy ? Total() - other.Total() : lp - enemy;
        return diff > 0 ? 1 : diff < 0 ? -1 : 0;
    }
    bool Extend(int i)
    {
        if (!deck.count || deck.count == 48 || i < 0 || i >= hand.count)
            return false;
        return deck.Add(hand.Take(i));
    }
    bool Revive(int id, int &credits)
    {
        int i = Locate(fallen, id), lane = field.Free();
        if (i < 0 || lane < 0 || field.Find(id) >= 0 || !credits || used == 48)
            return false;
        for (int j = 0; j < used; ++j)
            if (returns[j] == id)
                return false;
        returns[used++] = id;
        --credits;
        field.Put(lane, fallen.Take(i));
        return true;
    }
};
struct Crew
{
    int donors[48]{}, used = 0, rewards = 0, evader = 0, immune = 0, fusion = 0, twin1 = 0, twin2 = 0,
                      swings = 0;
    bool dodged = false, activated = false;
    bool Absorb(Piece &a, Piece &d, bool printed = false)
    {
        if (!a.id || !d.id || a.id == d.id || d.loan || used >= 48)
            return false;
        for (int i = 0; i < used; ++i)
            if (donors[i] == a.id)
                return false;
        int atk = printed ? d.Printed(d.atk) : d.Power(), def = d.Left();
        donors[used++] = a.id;
        d = {};
        a.power += atk;
        a.extra += def;
        return true;
    }
    void Next()
    {
        used = 0;
        dodged = activated = false;
        if (swings)
            --swings;
    }
    int Weakest(const Row &r) const
    {
        int i = -1;
        for (int j = 0; j < 3; ++j)
            if (r.u[j].Ready() && r.u[j].Power() > 0 && (i < 0 || r.u[j].Power() < r.u[i].Power()))
                i = j;
        return i;
    }
    int Forecast(const Row &r, int power) const
    {
        int kills = 0;
        for (auto &f : r.u)
            if (f.id && !f.ward && f.Left() <= power / 2 && (f.id != evader || dodged))
                ++kills;
        return kills;
    }
    int Twins(Row &r, Pile &grave, int first, int second)
    {
        int ids[] = {first, second}, n = 0;
        for (int id : ids)
        {
            int i = Locate(grave, id);
            if (i >= 0 && r.Free() >= 0 && r.Find(id) < 0)
            {
                auto f = grave.Take(i);
                f.muted = true;
                f.lost = 0;
                r.Put(r.Free(), f);
                ++n;
            }
        }
        return n;
    }
    bool Spread(Piece &a, Row &r, Pile &grave)
    {
        if (!a.Ready() || !r.Count())
            return false;
        int ids[3] = {r.u[0].id, r.u[1].id, r.u[2].id}, power = a.Power() / 2;
        a.Spend();
        ++rewards;
        for (int id : ids)
        {
            int i = r.Find(id);
            if (i < 0)
                continue;
            if (id == evader && !dodged)
            {
                dodged = true;
                continue;
            }
            if (r.u[i].Hit(power) && id == fusion)
                Twins(r, grave, twin1, twin2);
        }
        return true;
    }
    bool Effect(Piece &f, bool friendly)
    {
        if (!f.id || (!friendly && f.id == immune))
            return false;
        if (friendly)
            f.Heal(500);
        else
            f.penalty += 500;
        return true;
    }
    bool Bounce(Piece &f, Pile &hand)
    {
        if (!f.id || f.id == immune || !hand.Add(f))
            return false;
        f = {};
        ++rewards;
        return true;
    }
    int Threat(const Row &r) const
    {
        int i = -1;
        for (int j = 0; j < 3; ++j)
        {
            auto &f = r.u[j];
            if (!f.id || f.id == immune)
                continue;
            if (i < 0 || f.Power() > r.u[i].Power() ||
                (f.Power() == r.u[i].Power() && f.Cost() > r.u[i].Cost()))
                i = j;
        }
        return i;
    }
    bool Recover(Pile &source, int id, Pile &hand)
    {
        int i = Locate(source, id);
        if (i < 0 || activated || hand.count >= 48 || Locate(hand, id) >= 0 || source.v[i].series < 0)
            return false;
        activated = true;
        hand.Add(source.Take(i));
        return true;
    }
    int Search(Pile &deck, Pile &grave, Pile &hand, const Row &rival, int sweeper)
    {
        if (activated)
            return 0;
        Pile &pool = (grave.count && deck.count <= 1) ? grave : deck.count ? deck : grave;
        if (!pool.count)
            return 0;
        int i = Locate(pool, sweeper);
        if (i < 0 || Forecast(rival, pool.v[i].Power()) < 2)
            i = 0;
        int id = pool.v[i].id;
        return Recover(pool, id, hand) ? id : 0;
    }
    bool Forced(const Piece &f) const { return f.mark && f.Ready() && f.Power() > 0 && !f.muted; }
    bool Combine(Piece &a, Piece &b, Piece &d)
    {
        if (!a.Ready() || !b.Ready() || a.id == b.id || !d.id)
            return false;
        d.Hit(a.Power() + b.Power());
        a.Spend();
        b.Spend();
        swings = 2;
        twin1 = a.id;
        twin2 = b.id;
        return true;
    }
    bool MayFuse(int id) const { return !swings || (id != twin1 && id != twin2); }
};
struct Boss
{
    int lp = 20000, power = 0, lost = 0, paid = 0, last = 0, held = 3, burst = -1;
    bool committed = false, suppressed = false;
    bool Eligible(const Stock &s) const { return s.drawPhases >= 4; }
    int Burst(int hand, int bodies, int magic, bool owned)
    {
        if (burst < 0)
            burst = 1000 * Larger(hand, bodies + magic + int(owned));
        return burst;
    }
    int Shift(int hand, int field, int legal) const
    {
        return Smaller(legal, Larger(0, (hand - field) / 2));
    }
    int Limit() const { return Smaller(1000, Larger(0, lp - 1)); }
    int Plan(int defense, int incoming = 0) const
    {
        return Smaller(Limit(), (Larger(defense, incoming ? incoming + 1 : 0) + 11) / 12);
    }
    bool Pay(int n, bool fatigue = false)
    {
        if (committed || n < 0 || n > Limit())
            return false;
        if (fatigue && last == 1000 && n == 1000)
        {
            if (held < 1)
                return false;
            --held;
        }
        committed = true;
        lp -= n;
        paid = n;
        power = 12 * n;
        lost = 0;
        return true;
    }
    void Next()
    {
        last = paid;
        committed = false;
    }
    int Swing()
    {
        if (suppressed)
        {
            suppressed = false;
            return 0;
        }
        return power;
    }
    bool Hit(int n)
    {
        lost = Smaller(power, lost + n);
        return false;
    }
};
struct Water
{
    Row allies, enemies;
    Piece candidates[6]{};
    int count = 0, serial = 500, magic = 0;
    bool captured = false;
    static bool Wet(const Piece &p) { return p.id && p.series == 9; }
    void Capture()
    {
        if (captured)
            return;
        captured = true;
        for (int i = 0; i < 6; ++i)
        {
            auto f = i < 3 ? allies.u[i] : enemies.u[i - 3];
            if (f.id && !Wet(f))
                candidates[count++] = f;
        }
    }
    bool Copy(int i)
    {
        if (!captured || i < 0 || i >= count || !candidates[i].id || allies.Free() < 0)
            return false;
        auto f = candidates[i];
        f.id = ++serial;
        f.series = 9;
        f.muted = true;
        f.lost = 0;
        if (!allies.Put(allies.Free(), f))
            return false;
        candidates[i] = {};
        return true;
    }
    int Bonus() const { return Larger(0, allies.Matching(9) - 1) * 1000; }
    bool Protected() const { return allies.Matching(9) + enemies.Matching(9) >= 2; }
    int Priority() const
    {
        if (!Protected())
            return 0;
        for (int i = 1; i < 3; ++i)
            if (Wet(allies.u[i]))
                return i;
        return -1;
    }
    void Sweep(int n, bool onlyAllies = true)
    {
        const bool shield = allies.Count() > 1 || (!onlyAllies && magic > 0);
        for (int i = 0; i < 3; ++i)
        {
            auto &f = allies.u[i];
            if (!f.id)
                continue;
            if (i == 0 && shield)
                f.lost = Smaller(f.MaxDef(), f.lost + n);
            else
                f.Hit(n);
        }
    }
};
inline Water Pool()
{
    Water g;
    g.allies.Put(0, Card(1, 2000, 2000, 9));
    return g;
}
} // namespace RiftTrials

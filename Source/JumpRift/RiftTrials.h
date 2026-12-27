#pragma once
// Standalone three-lane experiments. No reads or writes to the campaign.
namespace RiftTrials
{
inline int Larger(int a, int b) { return a > b ? a : b; }
inline int Smaller(int a, int b) { return a < b ? a : b; }
inline int Distance(int a, int b) { return a > b ? a - b : b - a; }
inline bool Lane(int i) { return i >= 0 && i < 3; }
template <class T> void Exchange(T &a, T &b)
{
    T old = a;
    a = b;
    b = old;
}

struct Piece
{
    int id = 0, series = 1, rank = 1, atk = 2000, def = 2000, lost = 0, ward = 0;
    int extra = 0, power = 0, boost = 0, shield = 0, age = 0, joined = 0, mark = 0;
    int magic = 0, penalty = 0, stored = 0, permanent = 0, delayed = 0, carry = 0;
    bool spent = false, ambush = false, banner = false, loan = false, heavy = false;
    int trailBonus = 0, converted = 0;
    bool veteran = false, challenger = false, traveler = false, anchored = false, muted = false;
    bool oath = false, rotated = false, guard = false, haste = false;
    int Printed(int stat, int ceiling = 0) const
    {
        return stat + 200 * ((ceiling ? Smaller(rank, ceiling) : rank) - 1);
    }
    int Cost(int ceiling = 0) const
    {
        const int high = Printed(Larger(atk, def), ceiling);
        return high <= 2000 ? 0 : high <= 3500 ? 1 : 2;
    }
    int Power() const { return Larger(0, Printed(atk) + power + boost + magic + permanent - penalty); }
    int MaxDef() const { return Printed(def) + extra + shield + trailBonus; }
    int Left() const { return id ? Larger(0, MaxDef() - lost) : 0; }
    int Heal(int amount)
    {
        amount = Larger(0, amount) * (oath ? 2 : 1);
        if (!id)
            return amount;
        int used = Smaller(lost, amount);
        lost -= used;
        return amount - used;
    }
    bool Ready() const { return id && !spent; }
    void Spend()
    {
        spent = true;
        oath = false;
        boost = 0;
    }
    void EndTurn()
    {
        power += converted;
        converted = 0;
        shield = 0;
        boost = 0;
        rotated = false;
        if (!Left())
            id = 0;
    }
    bool Hit(int n, bool pierce = false)
    {
        if (!id)
            return false;
        lost += Larger(0, n);
        if (Left())
            return false;
        if (!pierce && ward)
        {
            --ward;
            lost = MaxDef() - 1;
            return false;
        }
        id = 0;
        return true;
    }
};
inline Piece Card(int id, int atk = 2000, int def = 2000, int series = 1)
{
    Piece f;
    f.id = id;
    f.atk = atk;
    f.def = def;
    f.series = series;
    return f;
}
struct Pile
{
    Piece v[48]{};
    int count = 0;
    bool Add(Piece p)
    {
        if (!p.id || count == 48)
            return false;
        v[count++] = p;
        return true;
    }
    Piece Take(int i)
    {
        if (i < 0 || i >= count)
            return {};
        Piece p = v[i];
        for (int j = i + 1; j < count; ++j)
            v[j - 1] = v[j];
        v[--count] = Piece{};
        return p;
    }
};
struct Row
{
    Piece u[3]{};
    int Count() const { return !!u[0].id + !!u[1].id + !!u[2].id; }
    int Find(int id) const
    {
        for (int i = 0; i < 3; ++i)
            if (id && u[i].id == id)
                return i;
        return -1;
    }
    int Matching(int series) const
    {
        int n = 0;
        for (auto &p : u)
            if (p.id && p.series == series)
                ++n;
        return n;
    }
    int Free() const
    {
        for (int i = 0; i < 3; ++i)
            if (!u[i].id)
                return i;
        return -1;
    }
    bool Put(int i, Piece f)
    {
        if (!Lane(i) || u[i].id || !f.id || Find(f.id) >= 0)
            return false;
        u[i] = f;
        if (i == 1)
            u[0].ambush = u[2].ambush = false;
        return true;
    }
};
inline Row Trio()
{
    Row r;
    for (int i = 0; i < 3; ++i)
        r.Put(i, Card(i + 1));
    return r;
}

// R41–50. Each mechanic is opt-in. Lane zero and two are flanks.
struct Formation : Row
{
    bool battle = false, swapped = false, caught = false, rallied = false;
    int rallies = 0, draws = 0, start[3]{}, sequence = 0;
    Piece away{};
    int Center() const { return u[1].id ? u[1].Left() + 250 * (Count() - 1) : 0; }
    int Lone(int i) const { return u[i].id ? u[i].Power() + (Count() == 1 ? 400 : 0) : 0; }
    bool Support(int i)
    {
        if (!Lane(i) || i == 1 || !u[i].Ready() || !u[2 - i].id)
            return false;
        u[i].Spend();
        u[2 - i].boost += 400;
        return true;
    }
    bool Swap(int a, int b)
    {
        if (swapped || battle || !Lane(a) || !Lane(b) || a == b || !u[a].id || !u[b].id)
            return false;
        Exchange(u[a], u[b]);
        swapped = true;
        if (u[1].id)
            for (auto &f : u)
                f.ambush = false;
        return true;
    }
    bool Pincer(Piece &target)
    {
        if (!u[0].Ready() || !u[2].Ready() || !target.id)
            return false;
        target.Hit(u[0].Power() + u[2].Power());
        u[0].Spend();
        u[2].Spend();
        return true;
    }
    int Intercept(int i, int n)
    {
        if (!Lane(i) || !u[i].id)
            return -1;
        if (i != 1 && !caught && u[1].id)
        {
            caught = true;
            i = 1;
        }
        u[i].Hit(n);
        return i;
    }
    void Sweep(int damage)
    {
        int n = u[1].id ? damage : damage / 2;
        for (auto &f : u)
            f.Hit(n);
    }
    bool MoveAfter(int a, int b)
    {
        if (!Lane(a) || !Lane(b) || Distance(a, b) != 1 || !u[a].id || !u[a].spent || u[b].id)
            return false;
        Exchange(u[a], u[b]);
        if (b == 1)
            u[0].ambush = u[2].ambush = false;
        return true;
    }
    int DuelPower(int source, int target) const
    {
        return u[source].Power() + (source == target ? 300 : 0);
    }
    bool Donate(int a, int b)
    {
        if (!Lane(a) || !Lane(b) || Distance(a, b) != 1 || !u[a].Ready() || !u[b].id || !u[b].lost)
            return false;
        u[a].Spend();
        u[b].Heal(600);
        return true;
    }
    bool Join(int i, Piece f)
    {
        for (auto &ally : u)
            if (ally.id && ally.banner)
                f.power += 200;
        f.joined = sequence + 1;
        if (!Put(i, f))
            return false;
        ++sequence;
        if (Count() == 3 && !rallied)
        {
            rallied = true;
            ++rallies;
            for (auto &a : u)
                a.extra += 200;
        }
        return true;
    }
    void BeginTurn()
    {
        rallied = swapped = battle = caught = false;
        for (auto &a : u)
        {
            a.spent = false;
            a.boost = 0;
        }
    }
    void StartBattle()
    {
        battle = true;
        caught = false;
    }
    bool Retire(int i)
    {
        if (!Lane(i) || Count() != 3 || battle)
            return false;
        u[i] = {};
        return true;
    }
    bool Relay(int i, Pile &hand)
    {
        if (!Lane(i) || !u[i].id || !u[i].spent || !hand.count)
            return false;
        auto p = hand.Take(0);
        p.spent = true;
        u[i] = p;
        return true;
    }
    bool Legal(int i, int flank) const
    {
        return u[i].id && (i == flank || !u[flank].id || !u[flank].challenger);
    }
    bool Share(int i, int amount, int pick)
    {
        if (!Lane(i) || !u[i].id)
            return false;
        int nearest = 4;
        for (int j = 0; j < 3; ++j)
            if (j != i && u[j].id && u[j].lost)
                nearest = Smaller(nearest, Distance(i, j));
        if (nearest < 4 && amount > u[i].lost &&
            (!Lane(pick) || !u[pick].id || !u[pick].lost || Distance(i, pick) != nearest))
            return false;
        int spare = u[i].Heal(amount);
        if (spare && nearest < 4)
            u[pick].Heal(spare);
        return true;
    }
    void Prepare(int i)
    {
        if (i != 1 && Lane(i) && u[i].id && !u[1].id)
            u[i].ambush = true;
    }
    bool Pair(int a, int b, int n, int first)
    {
        if (!Lane(a) || !Lane(b) || a == b || !u[a].id || !u[b].id || first < 0 || first > n)
            return false;
        int share = Smaller(u[a].Left(), Larger(first, n - u[b].Left()));
        u[a].Hit(share);
        u[b].Hit(n - share);
        return true;
    }
    void Dodge(int i)
    {
        if (Lane(i) && !away.id && u[i].id)
        {
            away = u[i];
            u[i] = {};
        }
    }
    void Return(Pile &hand)
    {
        if (!away.id)
            return;
        if (Put(Free(), away) || hand.Add(away))
            away = {};
    }
    void Snapshot()
    {
        for (int i = 0; i < 3; ++i)
            start[i] = u[i].id;
    }
    void Survived()
    {
        for (int id : start)
            if (Find(id) < 0)
                return;
        ++draws;
        start[0] = 0;
    }
};
inline Formation Line()
{
    Formation f;
    for (int i = 0; i < 3; ++i)
        f.Put(i, Card(i + 1));
    return f;
}

// R51–60. All payment checks run before either zone changes.
struct Pay
{
    int mask = 0, discard = -1, ceiling = 0;
    bool discount = false, finalCall = false, drawDiversity = false, transfer = false, ward = false,
         fresh = false;
};
struct Deployment : Row
{
    Pile hand, deck;
    Piece set{};
    int turn = 1, used = 0, limit = 3, draws = 0, first = -1;
    bool redraw = false, emergency = false, skip = false, closed = false;
    bool Draw()
    {
        if (skip)
        {
            skip = false;
            return false;
        }
        if (!deck.count || hand.count >= 48)
            return false;
        hand.Add(deck.Take(0));
        ++draws;
        return true;
    }
    bool Redraw()
    {
        if (redraw || hand.count != 2 || deck.count < 2 || !hand.v[0].Cost() || !hand.v[1].Cost())
            return false;
        Piece a = hand.Take(0), b = hand.Take(0);
        Draw();
        Draw();
        deck.Add(a);
        deck.Add(b);
        redraw = true;
        return true;
    }
    bool SetEarly(bool runner, int i)
    {
        if (!runner || turn != 1 || set.id || i < 0 || i >= hand.count || hand.v[i].series != -1)
            return false;
        set = hand.Take(i);
        return true;
    }
    bool Direct() const { return turn > 1; }
    void ChooseFirst(int seat, Deployment &rival)
    {
        if (first != -1 || seat < 0 || seat > 1)
            return;
        first = rival.first = seat;
        (seat ? rival : *this).Draw();
    }
    void ReturnLoans()
    {
        for (auto &f : u)
            if (f.id && f.loan && hand.count < 48)
            {
                Piece copy = f;
                copy.spent = false;
                copy.lost = copy.boost = copy.shield = 0;
                hand.Add(copy);
                f = {};
            }
    }
    void Next()
    {
        ReturnLoans();
        ++turn;
        limit = used ? 3 : 4;
        used = 0;
        closed = false;
        for (auto &f : u)
            if (f.id)
            {
                ++f.age;
                f.EndTurn();
                f.spent = false;
            }
    }
    bool CanPay(int i, bool named = false) const
    {
        const auto &f = u[i];
        return f.id && !f.loan && !(f.heavy && f.joined == turn) && (!named || f.id == 81 || f.id == 82);
    }
    int Value(int i, bool named = false) const
    {
        return !CanPay(i, named) ? 0 : !named && u[i].veteran && u[i].age >= 2 ? 2 : 1;
    }
    bool Absorb(int i, int j)
    {
        if (!Lane(i) || !Lane(j) || i == j || !u[i].id || !CanPay(j))
            return false;
        u[i].extra += u[j].Left();
        u[i].power += u[j].Power();
        u[j] = {};
        return true;
    }
    bool Deploy(int at, int slot, Pay p = {})
    {
        if (closed || used >= limit || !Lane(slot) || at < 0 || at >= hand.count || p.mask < 0 ||
            p.mask >= 8)
            return false;
        Piece f = hand.v[at];
        if (f.series < 0 || !f.id || Find(f.id) >= 0 || (u[slot].id && !(p.mask & (1 << slot))))
            return false;
        if (p.ceiling > 0)
            f.rank = Smaller(f.rank, p.ceiling);
        f.boost = 0;
        f.shield = 0;
        int cost = f.Cost(), paid = 0, n = 0, series = -1;
        bool allFresh = true, mixed = false;
        if (p.discount && cost != 2)
            return false;
        for (int i = 0; i < 3; ++i)
            if (p.mask & (1 << i))
            {
                if (!CanPay(i))
                    return false;
                paid += Value(i);
                ++n;
                allFresh &= u[i].joined == turn;
                if (series >= 0 && u[i].series != series)
                    mixed = true;
                series = u[i].series;
                if (p.transfer)
                    f.extra += u[i].Left();
                if (p.ward)
                    f.ward = Smaller(2, f.ward + u[i].ward);
            }
        if (p.discard >= 0)
        {
            if (f.id != 48 || p.discard >= hand.count || p.discard == at ||
                hand.v[p.discard].series != f.series)
                return false;
            ++paid;
        }
        if (paid != cost - int(p.discount))
            return false;
        if (p.discount)
            f.lost = f.MaxDef() / 2;
        if (p.fresh && n && allFresh && p.discard < 0)
            f.spent = true;
        f.joined = turn;
        f.heavy = cost == 2;
        if (p.discard >= 0)
        {
            hand.Take(p.discard);
            if (p.discard < at)
                --at;
        }
        hand.Take(at);
        for (int i = 0; i < 3; ++i)
            if (p.mask & (1 << i))
                u[i] = {};
        if (p.finalCall)
        {
            closed = true;
            f.power += 500;
        }
        u[slot] = f;
        ++used;
        if (p.drawDiversity && mixed)
            Draw();
        return true;
    }
    bool Rescue()
    {
        if (Count() || emergency || closed || used >= limit)
            return false;
        for (int i = 0; i < deck.count; ++i)
            if (deck.v[i].series >= 0 && !deck.v[i].Cost())
            {
                u[0] = deck.Take(i);
                u[0].joined = turn;
                emergency = skip = true;
                ++used;
                return true;
            }
        return false;
    }
};
inline Deployment Start()
{
    Deployment d;
    d.hand.Add(Card(11));
    d.hand.Add(Card(12));
    d.deck.Add(Card(21));
    d.deck.Add(Card(22));
    return d;
}

// R61–70. Attack declarations consume one action before any optional follow-up.
struct Tactics
{
    int strikes = 0, filters = 0, chain = 0, last = -1, follow = 0, oldTarget = 0, rift = 0,
        estimate = -1;
    bool committed = false, repeat = false;
    int Power(const Piece &a, const Piece &d, bool finish = false, bool tempo = false,
              bool hunt = false) const
    {
        return a.Power() + a.stored + (d.mark && d.mark != a.id ? 300 : 0) + (finish ? d.lost / 2 : 0) +
               (tempo && !strikes ? 400 : 0) + (hunt && d.Cost() == 2 ? 500 : 0);
    }
    int ChainBonus(const Piece &a) const
    {
        return last < 0 || last == a.series ? 0 : Smaller(3, chain) * 100;
    }
    bool Combo(Piece &a, Piece &d)
    {
        if (!d.id || !a.Ready())
            return false;
        int n = a.Power() + ChainBonus(a);
        Begin(a);
        d.Hit(n);
        return true;
    }
    bool Begin(Piece &a)
    {
        if (!a.Ready())
            return false;
        a.Spend();
        a.stored = 0;
        ++strikes;
        chain = last == a.series ? 1 : chain + 1;
        last = a.series;
        return true;
    }
    bool Strike(Piece &a, Piece &d, bool mark = false, bool bonus = false, bool evade = false)
    {
        if (!a.id || !d.id)
            return false;
        bool extra = follow == a.id;
        if (extra && oldTarget && d.id == oldTarget)
            return false;
        int power = Power(a, d);
        if (!extra && !Begin(a))
            return false;
        if (extra)
        {
            follow = 0;
            ++strikes;
        }
        int before = d.Left(), id = d.id;
        if (evade)
        {
            if (!extra)
            {
                follow = a.id;
                oldTarget = 0;
            }
            return true;
        }
        if (d.mark && d.mark != a.id)
            d.mark = 0;
        bool fell = d.Hit(power);
        if (fell && before == power)
        {
            ++filters;
            if (!extra)
                rift = a.id;
        }
        if (fell && bonus && !extra && d.rank > a.rank)
        {
            follow = a.id;
            oldTarget = id;
        }
        if (mark && !fell)
            d.mark = a.id;
        return true;
    }
    bool Split(Piece &a, Piece &b, Piece &c, int x, int y)
    {
        if (!b.id || !c.id || b.id == c.id || x <= 0 || y <= 0 || x > a.atk - y || !Begin(a))
            return false;
        b.Hit(x);
        c.Hit(y);
        return true;
    }
    bool Specialist(Piece &a, Piece &d)
    {
        int n = a.Power() + 500;
        if (!d.id || !Begin(a))
            return false;
        d.Hit(n);
        return true;
    }
    bool Expose(Piece &a, Piece &d)
    {
        int n = a.Power() / 2;
        if (!d.id || !Begin(a))
            return false;
        if (d.ward)
            --d.ward;
        d.Hit(n);
        return true;
    }
    void Pass(Piece &a)
    {
        if (a.Ready())
            a.stored = 400;
        a.spent = false;
        strikes = chain = follow = rift = 0;
        last = -1;
    }
    bool Redirect(Piece &a, Row &r, int i, int j)
    {
        int n = a.Power();
        if (!Lane(i) || !Lane(j) || Distance(i, j) != 1 || !r.u[i].id || !r.u[j].id || !Begin(a))
            return false;
        Exchange(r.u[i], r.u[j]);
        r.u[j].Hit(n);
        return true;
    }
    bool Heavy(Piece &a, Piece &d, bool precision = false, bool recoil = false)
    {
        int n = a.Power();
        if (!d.id || !Begin(a))
            return false;
        if (precision)
            d.shield = 0;
        int excess = Larger(0, n - d.Left());
        if (d.Hit(n) && !recoil)
            a.shield += excess;
        if (recoil)
            a.Hit(500);
        return true;
    }
    void Expire(Piece &a)
    {
        a.shield = 0;
        if (!a.Left())
            a.id = 0;
    }
    bool Gambit(Piece &a)
    {
        if (!a.Ready() || a.Left() <= 1)
            return false;
        int n = a.Left() - 1;
        a.lost += n;
        a.boost += n;
        return true;
    }
    int Filter(Pile &hand, Pile &deck, int discard)
    {
        if (!filters || !deck.count || discard < 0 || discard >= hand.count)
            return 0;
        Piece incoming = deck.Take(0);
        deck.Add(hand.Take(discard));
        hand.Add(incoming);
        --filters;
        return incoming.id;
    }
    bool Break(Piece &a, int &theater)
    {
        if (!theater || !Begin(a))
            return false;
        theater = 0;
        return true;
    }
    bool Declare(int n)
    {
        if (n < 0 || estimate >= 0)
            return false;
        estimate = n;
        return true;
    }
    bool Risk(Piece &a, Piece &d)
    {
        int n = Power(a, d);
        if (estimate < 0 || !d.id || !Begin(a))
            return false;
        d.Hit(n + (estimate == n ? 400 : 0));
        estimate = -1;
        return true;
    }
    bool Choose(Piece &ally, Piece &foe, bool protect)
    {
        if (!rift || !ally.id || ally.id == rift || (!protect && !foe.id))
            return false;
        if (protect)
        {
            if (ally.ward >= 2)
                return false;
            ++ally.ward;
        }
        else
        {
            foe.Hit(ally.Power());
            ally.Spend();
        }
        rift = 0;
        follow = 0;
        return true;
    }
};

// R71–80.
struct Defense
{
    int owner = 0, borrower = 0, fort = 0, summons = 3, debt = 0, seen[3]{}, count = 0, defeats = 0;
    bool capped = false, main = true;
    static bool Grant(Piece &f)
    {
        if (!f.id || f.ward >= 2)
            return false;
        ++f.ward;
        return true;
    }
    bool Protect(Piece &f, int damage, bool pierce = false, bool resist = false, bool nearby = false)
    {
        int old = f.ward;
        if (f.Hit(resist && pierce ? damage / 2 : damage, pierce))
        {
            ++defeats;
            return true;
        }
        if (old > f.ward && nearby)
            f.Heal(500);
        return false;
    }
    bool Emergency(Piece &f) { return f.Left() == 1 && Grant(f); }
    bool Trade(Piece &f)
    {
        if (!f.ward || !f.lost || !f.id)
            return false;
        --f.ward;
        f.Heal(500);
        return true;
    }
    bool Lend(Piece &a, Piece &b)
    {
        if (!a.id || a.id == b.id || !a.ward || owner || b.ward || !Grant(b))
            return false;
        owner = a.id;
        borrower = b.id;
        --a.ward;
        return true;
    }
    void LoanHit(Piece &f, int amount)
    {
        int prior = f.ward;
        Protect(f, amount);
        if (f.id == borrower && prior > f.ward)
            owner = borrower = 0;
    }
    void Return(Row &row)
    {
        int from = row.Find(owner), to = row.Find(borrower);
        if (to >= 0 && row.u[to].ward)
        {
            --row.u[to].ward;
            if (from >= 0)
                Grant(row.u[from]);
        }
        owner = borrower = 0;
    }
    int Armor(Piece &f, int n, int flat, bool ceiling = false)
    {
        int amount = Larger(0, n - flat);
        if (ceiling && !capped)
        {
            amount = Smaller(amount, f.def / 2);
            capped = true;
        }
        f.Hit(amount);
        return amount;
    }
    void Delay(Piece &f, int n)
    {
        f.delayed += n / 2;
        f.Hit(n - n / 2);
    }
    void EndMain(Piece &f)
    {
        int n = f.delayed;
        f.delayed = 0;
        if (n)
            f.Hit(n);
        main = false;
    }
    void Trailing(Piece &f, int own, int rival)
    {
        f.trailBonus = own < rival ? 400 : 0;
        if (f.Left() == 0)
            f.id = 0;
    }
    bool Fortify(Piece &f)
    {
        if (!f.Ready())
            return false;
        f.Spend();
        fort = 500;
        return true;
    }
    int Direct(int n)
    {
        int loss = Larger(0, n - fort);
        fort = 0;
        return loss;
    }
    void Reflect(Piece &a, Piece &b, int n)
    {
        int absorbed = Smaller(n, b.Left());
        b.Hit(n);
        a.Hit(absorbed / 4);
    }
    void Endure(Piece &a, Piece &b, int n)
    {
        bool stronger = a.Power() > b.Power();
        b.Hit(n);
        if (b.id && stronger)
            b.permanent = Smaller(600, b.permanent + 200);
    }
    bool Rotate(Piece &f)
    {
        if (!main || !f.id || f.rotated || f.Power() == 0)
            return false;
        int delta = f.Power() - f.Left();
        f.power -= delta;
        f.extra += delta;
        f.rotated = true;
        return true;
    }
    bool Target(const Row &r, int i) const
    {
        if (!r.u[i].id)
            return false;
        if (r.u[i].guard)
            for (auto &f : r.u)
                if (f.Left() > r.u[i].Left())
                    return false;
        return true;
    }
    bool Convert(Row &r, int i)
    {
        if (!main || summons <= 0 || r.Count() != 1 || !r.u[i].id)
            return false;
        --summons;
        r.u[i].extra += 500;
        return true;
    }
    int Stand(int id, Piece &f, int n)
    {
        bool fresh = true;
        for (int old : seen)
            if (old == id)
                fresh = false;
        bool third = fresh && count == 2;
        if (fresh && count < 3)
            seen[count++] = id;
        int amount = third ? n / 2 : n;
        f.Hit(amount);
        return amount;
    }
    void Retreat(Piece &f, int n, Pile &hand)
    {
        if (f.id && n >= f.Left() && !f.ward && hand.Add(f))
        {
            ++debt;
            f = {};
        }
        else
            Protect(f, n);
    }
    void Next(Row &row)
    {
        summons = Larger(0, 3 - debt);
        debt = Larger(0, debt - 3);
        main = true;
        capped = false;
        count = 0;
        for (auto &id : seen)
            id = 0;
        for (auto &f : row.u)
            f.rotated = false;
    }
};

// R81–90. Spell slots are separate from fighter slots.
enum class Kind
{
    Numeric,
    Ward,
    Trap,
    Cover,
    Copy
};
struct Spell
{
    int id = 0, series = 1, amount = 1000, age = 0, silence = 0, link = 0;
    Kind kind = Kind::Numeric;
};
struct Magic
{
    Spell slots[3]{};
    int grave = 0, allowance = 3, waiting = 0, heal = 0, shown = 0;
    bool copied = false, redirect = false;
    bool Set(int i, int id, Kind k = Kind::Numeric)
    {
        if (!Lane(i) || slots[i].id || !id)
            return false;
        slots[i].id = id;
        slots[i].kind = k;
        return true;
    }
    bool Legal(int i) const { return Lane(i) && slots[i].id && !slots[i].silence; }
    int Count() const { return !!slots[0].id + !!slots[1].id + !!slots[2].id; }
    void Expire()
    {
        for (auto &s : slots)
            if (s.id)
            {
                ++s.age;
                if (s.silence)
                    --s.silence;
            }
        copied = false;
    }
    void Drop(int i)
    {
        slots[i] = {};
        ++grave;
    }
    bool Reclaim(int i, Spell &back)
    {
        if (!Legal(i) || allowance <= 0 || back.id)
            return false;
        back = slots[i];
        slots[i] = {};
        allowance = 0;
        return true;
    }
    int Value(int i, const Piece &f, bool age = false, bool solo = false, int affinity = 0) const
    {
        if (!Legal(i) || !f.id)
            return 0;
        const auto &s = slots[i];
        if (s.kind == Kind::Ward)
            return 1;
        int n = s.amount + (age && s.age ? 100 : 0) + (solo && Count() == 1 ? 300 : 0);
        return s.series == (affinity ? affinity : f.series) ? n * 105 / 100 : n;
    }
    bool Cast(int i, Row &r, int mask, bool age = false, bool solo = false)
    {
        if (!Legal(i))
            return false;
        auto k = slots[i].kind;
        if (k != Kind::Numeric && k != Kind::Ward)
            return false;
        bool any = false;
        for (int j = 0; j < 3; ++j)
            if ((mask & (1 << j)) && r.u[j].id)
            {
                if (k == Kind::Ward)
                    any |= Defense::Grant(r.u[j]);
                else
                {
                    r.u[j].magic += Value(i, r.u[j], age, solo);
                    any = true;
                }
            }
        if (any)
            Drop(i);
        return any;
    }
    void Trap(int i, Piece &f)
    {
        if (Legal(i) && slots[i].kind == Kind::Trap && f.id && f.Power() > 3500)
        {
            f.penalty += 500;
            Drop(i);
        }
    }
    bool ExchangePower(Piece &a, int n)
    {
        if (!a.id || n <= 0 || n > a.Power())
            return false;
        a.power -= n;
        a.shield += n;
        a.converted += n;
        return true;
    }
    void Cleanse(Piece &f) { f.penalty = 0; }
    bool Suppress(int i)
    {
        if (!Legal(i))
            return false;
        slots[i].silence = 1;
        return true;
    }
    int Aim(const Row &r, int choice)
    {
        if (!redirect)
            return choice;
        int best = -1;
        for (int i = 0; i < 3; ++i)
            if (r.u[i].id && (best < 0 || r.u[i].Left() > r.u[best].Left()))
                best = i;
        if (best < 0)
            return -1;
        redirect = false;
        return Lane(choice) && r.u[choice].Left() == r.u[best].Left() ? choice : best;
    }
    bool Remove(int i)
    {
        if (!Lane(i) || !slots[i].id)
            return false;
        for (int j = 0; j < 3; ++j)
            if (i != j && Legal(j) && slots[j].kind == Kind::Cover)
            {
                Drop(j);
                return true;
            }
        Drop(i);
        return true;
    }
    bool Copy(int i, Piece &f)
    {
        if (copied || !Legal(i) || slots[i].kind != Kind::Numeric || !f.id)
            return false;
        f.magic += Value(i, f) / 2;
        copied = true;
        return true;
    }
    void Schedule(const Piece &f, int amount)
    {
        waiting = f.id;
        heal = amount;
    }
    void AfterBattle(Row &r)
    {
        int i = r.Find(waiting);
        if (i >= 0)
            r.u[i].Heal(heal * 2);
        waiting = heal = 0;
    }
    void Arrival(int i, Piece &f)
    {
        if (Legal(i) && slots[i].kind == Kind::Trap && f.id && f.Cost() == 2)
        {
            f.spent = true;
            Drop(i);
        }
    }
    bool Search(int a, int b, Pile &deck, int pick, Pile &hand)
    {
        if (!Legal(a) || !Legal(b) || a == b || pick < 0 || pick >= deck.count || hand.count >= 48)
            return false;
        Drop(a);
        Drop(b);
        return hand.Add(deck.Take(pick));
    }
    void Dispel(Piece &f) { f.magic = 0; }
    bool Equalize(Piece &a, Piece &b)
    {
        if (!a.id || !b.id || a.id == b.id)
            return false;
        int total = a.Left() + b.Left(), left = (total + 1) / 2, right = total / 2;
        if (left > a.MaxDef() || right > b.MaxDef())
            return false;
        a.lost = a.MaxDef() - left;
        b.lost = b.MaxDef() - right;
        return true;
    }
    int Follow(int i, const Row &r) const { return Legal(i) ? r.Find(slots[i].link) : -1; }
    bool Reveal(const Pile &hand, int pick, int series)
    {
        shown = 0;
        if (pick < 0 || pick >= hand.count || series < 0 || hand.v[pick].series != series)
            return false;
        shown = hand.v[pick].id;
        return true;
    }
};

// R91–100. Derive terrain from printed values. Never multiply an old total.
struct Theater
{
    int series = 1, owner = 0, rounds = 0, draws = 0, publicTop = 0, prior[2] = {-1, -1};
    bool neutral = false, anchor = false, healed = false, paid = false, limited = false, swapped = false,
         rotate = false;
    bool Native(const Piece &f) const
    {
        return f.id && series && !neutral && !f.muted && (f.series == series || f.traveler);
    }
    int DefenseBonus(const Piece &f) const
    {
        return Native(f) && (!rotate || rounds % 2) ? f.Printed(f.def) / 5 : 0;
    }
    int DefenseLeft(const Piece &f) const
    {
        return f.id ? Larger(0, f.MaxDef() + DefenseBonus(f) - f.lost) : 0;
    }
    int Power(const Piece &f) const
    {
        return f.Power() + (Native(f) ? (!rotate || !(rounds % 2) ? f.Printed(f.atk) / 5 : 0)
                            : neutral ? 0
                                      : f.carry);
    }
    void RefreshVenue(Piece &f) const
    {
        if (Native(f))
            f.carry = 0;
        if (!DefenseLeft(f))
            f.id = 0;
    }
    bool Change(int side, int next, const Row &r, bool reward = false)
    {
        if (!next || neutral || (limited && swapped))
            return false;
        if (anchor && side != owner)
        {
            anchor = false;
            return false;
        }
        if (reward && series && owner != side && !paid && r.Matching(next) < 2)
        {
            ++draws;
            paid = true;
        }
        owner = side;
        series = next;
        rounds = 0;
        swapped = true;
        healed = anchor = false;
        publicTop = 0;
        return true;
    }
    void NewTurn() { swapped = false; }
    void Round()
    {
        if (neutral)
            neutral = false;
        else
            ++rounds;
        NewTurn();
    }
    bool Anchor(int side, const Piece &ally)
    {
        if (side != owner || !ally.id || !series || anchor)
            return false;
        anchor = true;
        return true;
    }
    int Scout(const Piece &a, const Piece &rival) const
    {
        return Power(a) + (Native(rival) && rival.series == series ? 300 : 0);
    }
    bool SwapHeld(int side, int &held, const Row &r)
    {
        if (!series || owner != side)
            return false;
        int old = series;
        if (!Change(side, held, r))
            return false;
        held = old;
        return true;
    }
    int Mixed(const Row &r, int i) const
    {
        const auto &p = r.u[i];
        return series && !neutral && !Native(p) && r.Count() == 3 && r.Matching(p.series) == 1 &&
                       r.u[0].series != r.u[1].series && r.u[1].series != r.u[2].series &&
                       r.u[0].series != r.u[2].series
                   ? Smaller(300, p.def / 5)
                   : 0;
    }
    bool Heal(int side, Piece &f)
    {
        if (!series || neutral || side != owner || rounds < 2 || healed || !f.id || !f.lost)
            return false;
        f.Heal(500);
        healed = true;
        return true;
    }
    int Affinity(const Piece &f) const { return neutral ? -2 : series ? series : f.series; }
    int Storm(int side, int lane, const Piece &f)
    {
        int n = Power(f) - (prior[side] == lane ? 400 : 0);
        prior[side] = lane;
        return Larger(0, n);
    }
    void Reveal(const Piece &f, const Pile &deck)
    {
        publicTop = Native(f) && deck.count ? deck.v[0].id : 0;
    }
    bool Retire(int side, Piece &f)
    {
        if (!series || owner != side || neutral || !f.id)
            return false;
        series = 0;
        f.boost += 600;
        return true;
    }
    void Leave(Piece &f) { f.carry = Native(f) ? f.Printed(f.atk) / 10 : 0; }
    void EndBattle(Row &r)
    {
        for (auto &f : r.u)
        {
            f.muted = false;
            f.carry = 0;
        }
    }
    bool Contest(Piece &a, Piece &enemy)
    {
        if (!a.Ready() || !Native(enemy))
            return false;
        a.Spend();
        enemy.muted = true;
        return true;
    }
};
} // namespace RiftTrials

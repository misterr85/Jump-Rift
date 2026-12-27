#include "RiftChallenges.h"
#include <cassert>
#include <cstdio>
using namespace RiftTrials;
int main()
{
    for (int life = 1; life <= 2400; life += 17)
    {
        for (int amount = 0; amount <= 5000; amount += 37)
        {
            auto f = Line();
            f.u[0].def = life;
            assert(f.Pair(0, 1, amount, amount / 2));
            assert(f.u[0].lost + f.u[1].lost == amount);
            assert(f.u[0].Left() + f.u[1].Left() == Larger(0, life + 2000 - amount));
        }
    }
    {
        auto f = Line();
        f.u[0].ward = 1;
        f.u[0].lost = 400;
        f.u[0].spent = true;
        assert(f.Swap(0, 2) && !f.Swap(0, 2) && f.u[2].ward == 1 && f.u[2].lost == 400 && f.u[2].spent);
        f.Snapshot();
        f.Survived();
        f.Survived();
        assert(f.draws == 1);
        f.StartBattle();
        assert(f.Intercept(0, 100) == 1 && f.Intercept(0, 100) == 0);
        f.StartBattle();
        assert(f.Intercept(0, 100) == 1);
    }
    puts("Formation: split conservation, instance state, interception reset, one draw passed");
    {
        auto d = Start();
        d.Next();
        d.hand.Add(Card(13, 4000));
        d.hand.Add(Card(14));
        assert(d.Deploy(0, 0) && d.Deploy(0, 1));
        Pay p;
        p.mask = 3;
        assert(!d.Deploy(0, -1, p) && d.Count() == 2 && d.used == 2 && d.hand.count == 2);
        assert(d.Deploy(0, 0, p) && d.Deploy(0, 2) && d.used == 4 && d.Count() == 2);
        d.hand.Add(Card(15));
        assert(!d.Deploy(0, 1));
    }
    {
        auto d = Start();
        d.hand.v[1].loan = true;
        assert(d.Deploy(1, 0));
        d.ReturnLoans();
        assert(d.hand.count == 2 && !d.Count());
        d.Next();
        assert(d.hand.count == 2);
        d.Redraw();
        assert(d.Rescue());
        assert(!d.Draw() && d.Draw());
    }
    puts("Deployment: fourth action, cancellation, loan return and skipped draw passed");
    {
        Tactics t;
        auto a = Card(1), d = Card(2), e = Card(3);
        assert(!t.Split(a, d, d, 500, 500) && !t.Split(a, d, e, 1200, 801) && !a.spent);
        assert(t.Split(a, d, e, 400, 1600) && a.spent);
        auto w = Card(4);
        w.ward = 1;
        auto q = Card(5);
        assert(t.Strike(q, w) && !t.rift && !t.filters);
    }
    {
        Defense g;
        auto r = Trio();
        auto &a = r.u[0];
        auto &d = r.u[1];
        a.ward = 1;
        assert(g.Lend(a, d));
        g.LoanHit(d, 2000);
        assert(d.Left() == 1 && Defense::Grant(d));
        g.Return(r);
        assert(!a.ward && d.ward == 1);
        a.ward = 1;
        assert(g.Lend(a, r.u[2]));
        a = {};
        g.Return(r);
        assert(!r.u[2].ward);
    }
    {
        Defense g;
        auto r = Trio();
        auto &f = r.u[0];
        f.extra = 100;
        g.Trailing(f, 1000, 1200);
        g.Trailing(f, 1300, 1200);
        assert(f.Left() == 2100);
        f.oath = true;
        f.Spend();
        g.Next(r);
        assert(!f.oath);
    }
    puts("Attacks and defense: illegal splits, exact Ward, spent loans, dead lender and lasting damage "
         "passed");
    {
        Magic m;
        Row r;
        auto g = Start();
        m.Set(1, 7);
        m.Set(2, 8);
        assert(!m.Search(1, 1, g.deck, 0, g.hand) && !m.Search(1, 2, g.deck, 3, g.hand) &&
               m.Count() == 2);
        assert(!m.Cast(1, r, 7) && m.Count() == 2);
        r.Put(0, Card(1));
        r.u[0].ward = 2;
        m.slots[1].kind = Kind::Ward;
        assert(!m.Cast(1, r, 1) && m.Count() == 2);
        assert(m.Copy(2, r.u[0]) && !m.Copy(2, r.u[0]));
        m.Expire();
        assert(m.Copy(2, r.u[0]));
        assert(m.ExchangePower(r.u[0], 400));
        r.u[0].EndTurn();
        assert(!r.u[0].shield && r.u[0].Power() == 3050);
    }
    puts("Magic: atomic search, missing target, full Ward, copy reset and power return passed");
    {
        Theater t;
        Row r;
        auto f = Card(1);
        f.lost = 700;
        for (int n = 0; n < 1000; ++n)
        {
            assert(t.Change(n % 2, 1, r));
            assert(t.Power(f) == 2400 && t.DefenseLeft(f) == 1700);
        }
        t.neutral = true;
        assert(!t.Change(1, 2, r) && t.DefenseLeft(f) == 1300);
        t.Round();
        assert(t.DefenseLeft(f) == 1700);
    }
    puts("Theater: one thousand replacements, suppression and restoration passed");
    Session s;
    s.Move(-1);
    assert(s.index == 179);
    s.Move(1);
    assert(s.index == 0 && !s.Answer(2));
    bool valid = true;
    Simulate(201, false, valid);
    assert(!valid);
    puts("Practice: wraparound, invalid choice and invalid challenge passed");
}

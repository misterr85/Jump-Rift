#pragma once

namespace RiftCombat25
{
    inline constexpr float Contact = .420f;
    inline constexpr float DrainSeconds = .30f;
    inline constexpr float Settled = Contact + DrainSeconds;

    constexpr float Progress(float Elapsed, float Duration)
    {
        return Elapsed <= 0.f ? 0.f : Elapsed >= Duration ? 1.f : Elapsed / Duration;
    }

    constexpr float Drain(float Flight, bool Reduced)
    {
        return Reduced ? (Flight >= Contact ? 1.f : 0.f) : Progress(Flight - Contact, DrainSeconds);
    }

    constexpr float Fold(float Since, bool Static)
    {
        const float T = Static ? 1.f : Progress(Since, .16f);
        return T*T*(3.f-2.f*T);
    }

    template<class Sequence>
    bool Accept(Sequence Incoming, Sequence& Seen)
    {
        if (!Incoming || Incoming <= Seen) return false;
        Seen = Incoming;
        return true;
    }
}

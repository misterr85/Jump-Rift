#pragma once

namespace RiftFamily
{
    enum class ECue : uint8 { Blade, Lance, Volley, Orbit, Shock, Rush, Meteor, Spark };
    // Stable base IDs keep rank variants and localized move names in the same family.
    // Rows are series, columns are characters 00..24 in groups of five.
    inline ECue CueFor(const FString& Id)
    {
        using enum ECue;
        if (Id == TEXT("folio-0")) return Orbit;
        if (Id == TEXT("folio-2")) return Blade;
        if (Id == TEXT("folio-3")) return Spark;
        static constexpr ECue Library[][25] = {
            {Lance,Volley,Spark,Volley,Blade, Shock,Volley,Orbit,Volley,Blade, Orbit,Volley,Spark,Volley,Shock, Lance,Volley,Volley,Volley,Shock, Rush,Orbit,Volley,Rush,Rush},
            {Lance,Blade,Volley,Volley,Orbit, Spark,Volley,Lance,Volley,Volley, Lance,Volley,Blade,Blade,Volley, Orbit,Volley,Blade,Blade,Lance, Volley,Lance,Shock,Rush,Rush},
            {Lance,Lance,Orbit,Lance,Volley, Blade,Lance,Spark,Meteor,Lance, Lance,Spark,Volley,Lance,Rush, Lance,Lance,Orbit,Rush,Shock, Rush,Blade,Lance,Shock,Lance},
            {Orbit,Shock,Orbit,Spark,Volley, Blade,Rush,Volley,Orbit,Meteor, Volley,Blade,Shock,Rush,Lance, Shock,Lance,Volley,Meteor,Rush, Orbit,Volley,Shock,Meteor,Shock},
            {Blade,Shock,Blade,Volley,Blade, Rush,Blade,Spark,Shock,Volley, Shock,Blade,Orbit,Shock,Blade, Blade,Spark,Blade,Lance,Shock, Blade,Blade,Rush,Orbit,Blade},
            {Rush,Blade,Shock,Volley,Rush, Spark,Blade,Orbit,Rush,Blade, Shock,Blade,Blade,Meteor,Shock, Volley,Blade,Shock,Rush,Meteor, Orbit,Volley,Rush,Blade,Lance},
            {Blade,Volley,Orbit,Blade,Spark, Rush,Blade,Lance,Shock,Volley, Orbit,Blade,Shock,Blade,Spark, Volley,Rush,Lance,Blade,Blade, Rush,Rush,Rush,Shock,Orbit},
            {Lance,Blade,Blade,Orbit,Shock, Shock,Blade,Rush,Shock,Shock, Rush,Blade,Orbit,Rush,Meteor, Blade,Orbit,Rush,Orbit,Volley, Blade,Spark,Rush,Lance,Blade},
            {Orbit,Shock,Volley,Spark,Orbit, Meteor,Orbit,Shock,Orbit,Shock, Orbit,Blade,Rush,Rush,Lance, Orbit,Meteor,Lance,Shock,Orbit, Spark,Volley,Shock,Lance,Orbit},
            {Lance,Orbit,Rush,Shock,Blade, Orbit,Blade,Shock,Lance,Lance, Spark,Volley,Spark,Volley,Lance, Rush,Meteor,Blade,Meteor,Blade, Orbit,Lance,Rush,Volley,Rush}
        };
        auto Digit = [](TCHAR Ch) { return Ch >= '0' && Ch <= '9'; };
        if (Id.Len() == 6 && Id[0] == '0' && Digit(Id[1]) && Id[2] == '-' && Id[3] == 'c' && Digit(Id[4]) && Digit(Id[5]))
        {
            const int32 Index = (Id[4] - '0') * 10 + Id[5] - '0';
            if (Index < 25) return Library[Id[1] - '0'][Index];
        }
        static constexpr ECue Crew[] = {
            Shock, Meteor,Volley,Spark,Orbit,Volley, Shock,Spark,Rush,Shock,Rush,
            Rush,Orbit,Shock,Rush,Rush, Rush,Volley,Shock,Shock,Meteor, Meteor
        };
        if (Id == TEXT("crew-05-shim")) return Blade;
        if (Id == TEXT("crew-05-twin-embrace")) return Orbit;
        if (Id == TEXT("crew-lp")) return Volley;
        if (Id == TEXT("crew-scooby")) return Rush;
        if (Id == TEXT("rvs-8509")) return Lance;
        if (Id == TEXT("bungusly-lurking-fisherman")) return Orbit;
        if (Id.StartsWith(TEXT("crew-")) && Id.Len() >= 7 && Digit(Id[5]) && Digit(Id[6]))
        {
            const int32 Index = (Id[5] - '0') * 10 + Id[6] - '0';
            if (Index < int32(UE_ARRAY_COUNT(Crew))) return Crew[Index];
        }
        return Lance;
    }
}

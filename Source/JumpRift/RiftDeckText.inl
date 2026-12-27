// Included once by RiftHUD.cpp. V1 stores one stable ID per line, including
// any rank suffix. Never use translated names or catalog positions on disk.
static FString ExportRiftDeck(const TArray<int32>& Deck, const FRiftDuel& Duel)
{
    if (Deck.Num() < 30 || Deck.Num() > 40) return FString();
    FString Result(TEXT("JUMP RIFT DECK 1\n"));
    for (int32 I = 0; I < Deck.Num(); ++I)
    {
        if (!Duel.Cards.IsValidIndex(Deck[I])) return FString();
        const auto& Card = Duel.Cards[Deck[I]];
        for (int32 J = 0; J < I; ++J)
            if (Duel.Cards[Deck[J]].Base == Card.Base) return FString();
        Result += Card.Id;
        Result += TEXT("\n");
    }
    return Result;
}

static bool ParseRiftDeck(const FString& Text, FRiftDuel& Duel, TArray<int32>& Out, FString& Error)
{
    if (Text.Len() > 16384)
    {
        Error = TEXT("Deck text exceeds 16384 characters.");
        return false;
    }
    // Count raw rows before allocating card entries or resolving any IDs.
    // Blank rows do not count as cards but do count in error locations.
    struct FRow { int32 Start, Length, Line; };
    FRow Rows[40];
    int32 Count = 0, Line = 0;
    int32 Pos = Text.Len() && int32(Text[0]) == 0xfeff ? 1 : 0;
    while (Pos < Text.Len())
    {
        ++Line;
        int32 Start = Pos;
        while (Pos < Text.Len() && Text[Pos] != '\n' && Text[Pos] != '\r') ++Pos;
        int32 End = Pos;
        if (Pos < Text.Len() && Text[Pos++] == '\r' && Pos < Text.Len() && Text[Pos] == '\n') ++Pos;
        while (Start < End && (Text[Start] == ' ' || Text[Start] == '\t')) ++Start;
        while (End > Start && (Text[End - 1] == ' ' || Text[End - 1] == '\t')) --End;
        if (Line == 1)
        {
            if (End - Start != 16 || !Text.Mid(Start, 16).Equals(TEXT("JUMP RIFT DECK 1"), ESearchCase::CaseSensitive))
            {
                Error = TEXT("Line 1 needs JUMP RIFT DECK 1.");
                return false;
            }
            continue;
        }
        if (End == Start) continue;
        if (Count == 40)
        {
            Error = FString::Printf(TEXT("Line %d exceeds the 40 card limit."), Line);
            return false;
        }
        Rows[Count++] = {Start, End - Start, Line};
    }
    if (Count < 30)
    {
        Error = Line ? FString::Printf(TEXT("Found %d cards. Need 30 to 40."), Count)
                     : FString(TEXT("Line 1 needs JUMP RIFT DECK 1."));
        return false;
    }
    TArray<int32> Parsed;
    Parsed.Reserve(Count);
    for (int32 I = 0; I < Count; ++I)
    {
        const FRow& Row = Rows[I];
        bool Valid = Row.Length <= 128;
        int32 BaseLength = Row.Length, Rank = 0;
        for (int32 J = 0; Valid && J < Row.Length; ++J)
        {
            const TCHAR C = Text[Row.Start + J];
            const bool Digit = C >= '0' && C <= '9';
            if (J > BaseLength)
            {
                Valid = Digit && (Rank || C != '0');
                if (Valid) Rank = Rank * 10 + int32(C - '0');
            }
            else if (C == '@')
            {
                BaseLength = J;
                Valid = J > 0 && J + 1 < Row.Length && Row.Length - J <= 3;
            }
            else Valid = Digit || (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || C == '-' || C == '_';
        }
        if (!Valid || (BaseLength < Row.Length && (Rank < 2 || Rank > 30)))
        {
            Error = FString::Printf(TEXT("Line %d needs one valid card ID."), Row.Line);
            return false;
        }
        const FString Id = Text.Mid(Row.Start, BaseLength);
        const int32 Index = Duel.Find(*Id);
        if (!Duel.Cards.IsValidIndex(Index) || Duel.Cards[Index].Base != Index || !Duel.Cards[Index].Id.Equals(Id, ESearchCase::CaseSensitive))
        {
            Error = FString::Printf(TEXT("Line %d has unknown ID %s."), Row.Line, *Id.Left(30));
            return false;
        }
        if (Rank > Duel.Cards[Index].RankLimit())
        {
            Error = FString::Printf(TEXT("Line %d exceeds the rank limit."), Row.Line);
            return false;
        }
        for (int32 J = 0; J < I; ++J)
        {
            if (Parsed[J] == Index)
            {
                Error = FString::Printf(TEXT("Line %d repeats the card on line %d."), Row.Line, Rows[J].Line);
                return false;
            }
        }
        Parsed.Add(Index);
    }
    // Validate the entire list before touching the rank cache. RestoreCard
    // reuses canonical IDs and never changes stock or campaign ownership.
    for (int32 I = 0; I < Count; ++I)
    {
        const FRow& Row = Rows[I];
        if (Row.Length == Duel.Cards[Parsed[I]].Id.Len()) continue;
        const FString Id = Text.Mid(Row.Start, Row.Length);
        const int32 Ranked = Duel.RestoreCard(Id);
        if (!Duel.Cards.IsValidIndex(Ranked) || Duel.Cards[Ranked].Base != Parsed[I] ||
            !Duel.Cards[Ranked].Id.Equals(Id, ESearchCase::CaseSensitive))
        {
            Error = FString::Printf(TEXT("Line %d could not restore the rank."), Row.Line);
            return false;
        }
        Parsed[I] = Ranked;
    }
    Out = MoveTemp(Parsed);
    Error.Reset();
    return true;
}

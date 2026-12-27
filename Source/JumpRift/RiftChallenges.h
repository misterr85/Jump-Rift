#pragma once
#include "RiftLateTrials.h"
namespace RiftTrials {
struct Challenge {const char* question;const char* left;const char* right;const char* metric;int firstValue,secondValue;};
inline constexpr Challenge Challenges[]={
    {"The middle starts at 2,000 DEF. Keep the stronger formation.", "Withdraw both wings", "Withdraw only the left", "Center DEF", 2000, 2250},
    {"A lone fighter gets 400 extra ATK. Maximize its next strike.", "Deploy a partner", "Hold the line alone", "Attack power", 2000, 2400},
    {"The left flank spends its attack to support an ally. Who hits harder?", "Right flank", "Center", "Next ATK", 2400, 2000},
    {"A wounded fighter has Ward and has already acted. Move it to the right.", "Swap before Battle", "Swap during Battle", "Moved DEF", 1500, 0},
    {"Pin a 5,000 DEF defender with both flanks.", "Commit both at once", "Spend one flank first", "Pincer damage", 4000, 0},
    {"The center intercepts once. Hit the left flank for the most damage across two shots.", "Fire 200 then 800", "Fire 800 then 200", "Left damage", 800, 200},
    {"A 1,000 sweep is incoming. Protect the outer lanes.", "Leave center empty", "Fill all three", "Flank DEF", 1500, 1000},
    {"After striking from the left, move into a legal opening.", "Step into center", "Jump to right", "Moved DEF", 2000, 0},
    {"A duelist is in lane 2. Pick a rival for the most power.", "Lane 2", "Lane 1", "Duel ATK", 2300, 2000},
    {"Left support can give up its attack to heal. Each ally is missing 800.", "Heal the right flank", "Heal center", "Recovered DEF", 0, 600},
    {"A full trio rallied once. Retire a fighter and time its replacement.", "Refill next turn", "Refill immediately", "Total rallies", 2, 1},
    {"You need a slot on a full board. When can you retire an ally without a defeat?", "Before deployment", "During Battle", "Slots freed", 1, 0},
    {"Bring a 3,000 ATK reserve into a lane using Relay.", "Replace a spent ally", "Replace a ready ally", "Reserve ATK deployed", 3000, 0},
    {"A challenger draws fire on the left. Restore the widest target choice.", "Keep it left", "Move it to center", "Legal targets", 1, 3},
    {"Center needs 100 of a 600 heal. Both wings need 800. Maximize right DEF.", "Share left", "Share right", "Right DEF", 1200, 1700},
    {"Keep the left flank’s ambush prepared while deploying an ally.", "Use the middle", "Use the far flank", "Ambush ready", 0, 1},
    {"A banner arrived after your veteran. Get its bonus on the right.", "Move the veteran there", "Deploy a new ally there", "Right ATK", 2000, 2200},
    {"Two 2,000 DEF allies split a 2,400 hit. Maximize the weaker survivor.", "Send 1,200 to each", "Send 1,800 to the first", "Lower DEF", 800, 200},
    {"A dodger left the board. Make sure it returns to play after Battle.", "Keep one vacancy", "Fill the vacancy", "Dodger DEF in play", 2000, 0},
    {"Preserve the starting trio for the shared draw.", "Swap two original allies", "Replace one with a copy", "Cards earned", 1, 0},
    {"A two-card opener has one costly character. Which partner unlocks a free redraw?", "2,001 ATK", "2,000 ATK", "Cards replaced", 2, 0},
    {"Both players hold Magic. Who can set it before the first Battle?", "Winner", "Runner-up", "Magic set", 0, 1},
    {"Opening turn, empty rival field. Make a legal play.", "Attack LP directly", "Deploy and trigger support", "Legal actions", 0, 1},
    {"You win the challenge and choose your seat. Get the third opening card.", "Go second", "Go first", "Opening hand", 2, 3},
    {"Maximize next turn’s deployment allowance.", "Skip all summons", "Make one summon", "Next allowance", 4, 3},
    {"A two-tribute unit arrives. Get an immediate attack.", "Pay with two fresh allies", "Include a veteran ally", "Ready attackers", 0, 1},
    {"A veteran survived two enemy Battles. Choose a payment where it counts double.", "Named Ushi twin", "Generic tribute", "Tribute value", 0, 2},
    {"A specialist needs one tribute. Choose a discard.", "Another series", "Same series", "Successful summons", 0, 1},
    {"Only one tribute is available. Get the heavy unit onto the board.", "Use half DEF arrival", "Pay the full price", "Arrival DEF", 2000, 0},
    {"A temporary loan is beside Vash. Which unit can be absorbed?", "Permanent ally", "Loan unit", "DEF absorbed", 2000, 0},
    {"A tribute specialist draws for diverse payment. Pick two donors.", "Different series", "Same series", "Cards drawn", 1, 0},
    {"Which ally passes more remaining DEF to the newcomer?", "1,000 with 500 lost", "2,000 with 1,700 lost", "Inherited DEF", 500, 300},
    {"Choose a tribute for a Ward transfer.", "Ward already spent", "Ward intact", "Inherited Ward", 0, 1},
    {"Deploy the strongest support buff with the first summon.", "Normal summon", "Declare final summon", "Support ATK", 2000, 2500},
    {"A heavy just arrived. When can it pay for the next upgrade?", "Immediately", "Next turn", "Eligible tributes", 0, 1},
    {"Deploy a rank-two 2,000 fighter without allies.", "Keep rank two", "Cap to rank one", "Successful summons", 0, 1},
    {"A 2,000 fighter returns to hand. Which replay stays free?", "Temporary 400 boost", "Permanent rank two", "Free replays", 1, 0},
    {"Keep both allies and all three summons while previewing a heavy.", "Cancel destination", "Confirm payment", "Allies retained", 2, 0},
    {"After two free summons, preserve the last deployment.", "Hold the heavy", "Tribute both for it", "Allowances left", 1, 0},
    {"An empty board needs a defender. Which line puts one in play now?", "Wait for a draw", "Borrow from the deck", "Emergency bodies", 0, 1},
    {"Earn a card filter with 2,400 ATK. Choose a defender.", "2,300 DEF", "2,400 DEF", "Filters earned", 0, 1},
    {"Your scout marked a survivor. Who should follow up?", "The same scout", "A different ally", "Next ATK", 2000, 2300},
    {"A finisher gains half the missing DEF as ATK. Pick a victim.", "Fully healed", "800 DEF missing", "Finisher ATK", 2000, 2400},
    {"A tempo fighter wants the opening bonus.", "Attack first", "Let an ally lead", "Tempo ATK", 2400, 2000},
    {"Split 2,000 printed ATK across two rivals. Choose a valid allocation.", "1,300 + 700", "1,300 + 800", "Combined damage", 2000, 0},
    {"A duel specialist trades direct attacks for extra power.", "Attack a character", "Aim at LP", "Damage delivered", 2500, 0},
    {"The hunter gets a bonus against two-tribute fighters.", "Printed 4,000 ATK", "2,000 plus terrain", "Hunter ATK", 2500, 2000},
    {"A scout faces a protected 2,000 DEF target. Strip Ward without a knockout.", "Hit for 1,000", "Expose for half", "Ward removed", 0, 1},
    {"Earn one more strike by defeating a rival. Your attacker is rank one.", "Defeat rank one", "Defeat rank two", "Extra hits", 0, 1},
    {"Compare a missed attack with a spent one. Carry power into the next Battle.", "Attack before passing", "Pass twice unused", "Stored ATK", 0, 400},
    {"Redirect lane 1 into lane 2 before a 600 hit. Where does damage land?", "Lane 1", "Lane 2", "Damage in that lane", 0, 600},
    {"A 2,400 hit grants temporary DEF equal to overkill.", "Hit 1,600 DEF", "Hit 2,400 DEF", "Temporary DEF", 800, 0},
    {"Take down a 2,000 DEF rival with 400 temporary armor using 2,000 ATK.", "Precision first", "Ordinary hit", "Knockouts", 1, 0},
    {"At 501 DEF, maximize this attack by risking survival.", "Pay down to 1", "Keep DEF", "Bonus ATK", 500, 0},
    {"Both strikes defeat the enemy. Keep your own 500 DEF fighter alive.", "500 recoil strike", "Ordinary strike", "Survivors", 0, 1},
    {"Build the longest cross-series chain over three attacks.", "Fire, Fire, Ice", "Fire, Wind, Ice", "Third hit", 2100, 2200},
    {"Spend your action to remove the Theater while leaving the defender intact.", "Hit defender", "Break Theater", "Venues broken", 0, 1},
    {"A fighter retries only after a miss. Pick the opening result that enables a retry.", "Connect", "Evaded", "Attempts", 1, 2},
    {"Declare ordinary damage before the 400 prediction bonus. Your power is 2,000.", "Declare 2,000", "Declare 2,400", "Total damage", 2400, 2000},
    {"An exact knockout opens a Rift. With another enemy present, maximize extra damage.", "Ally strike", "Seal an ally", "Extra damage", 2000, 0},
    {"Your ally already has one Ward. Which plan ends with the most charges?", "Add a second and try a third", "Spend the first before adding", "Charges", 2, 1},
    {"A double-Warded fighter has exactly 2,000 DEF. Defeat it in one hit.", "Piercing 2,000", "Ordinary 2,000", "Defeats", 1, 0},
    {"Ward just caught a lethal hit. Where should the medic stand?", "Far away", "Adjacent", "Remaining DEF", 1, 501},
    {"A fighter has 1 DEF. When should you apply the emergency shield?", "After healing", "Before healing", "Ward charges", 0, 1},
    {"Survive the next 2,000 hit with 1,000 DEF and one Ward.", "Trade for 500 DEF", "Keep Ward", "Survivors", 0, 1},
    {"A loaned Ward went unused. Who can reclaim it at turn end?", "Replacement", "Original protector", "Returned charges", 0, 1},
    {"Resistance halves a 2,000 piercing hit. Choose the target it still defeats.", "1,000 DEF with Ward", "1,001 DEF with Ward", "Defeats", 1, 0},
    {"Each incoming hit loses 200 damage. Preserve the most DEF.", "Two 500 hits", "One 1,000 hit", "Remaining DEF", 1400, 1200},
    {"Only the first hit is capped at half of 2,000 printed DEF. Maximize survival.", "1,600 then 200", "200 then 1,600", "Remaining DEF", 800, 200},
    {"Defer half a 2,400 hit. Which response saves a 2,000 DEF fighter?", "Wait past Main", "Heal 500 in Main", "Remaining DEF", 0, 100},
    {"An ally has lost 700 DEF. Which LP state grants the comeback boost?", "Regain the lead", "Trail by 100", "Remaining DEF", 1300, 1700},
    {"Your field will be cleared before two direct hits. Prevent the most LP loss.", "Keep the attack", "Forfeit and fortify", "LP saved", 0, 500},
    {"Reflection returns a quarter of absorbed damage. Which hit inflicts more recoil?", "1,600 into 800 DEF", "1,600 into 2,000 DEF", "Reflected damage", 200, 400},
    {"Gain lasting power by surviving four small hits. Choose your opponent.", "3,000 ATK", "1,500 ATK", "Permanent ATK gained", 600, 0},
    {"Your 2,000 ATK specialist has 600 DEF left. Maximize survival.", "Rotate in Main", "Wait until Battle", "Remaining DEF", 2000, 600},
    {"Choose a board where the protected guard can legally be targeted.", "Equal DEF", "Stronger neighbor", "Legal target", 1, 0},
    {"One ally remains. Convert a summon into DEF at the right time.", "Main Phase", "Battle", "Extra DEF", 500, 0},
    {"Two distinct attackers already hit other lanes. Reduce the next 800 hit.", "Repeat attacker 1", "Use attacker 3", "DEF preserved", 0, 400},
    {"Avoid a destruction reward during a lethal hit. The retreat costs one future summon.", "Take the hit", "Retreat", "Cards returned", 0, 1},
    {"A healing oath doubles recovery until the first attack. Time a 400 heal.", "After attacking", "Before attacking", "Restored DEF", 400, 800},
    {"A set 1,000 boost targets another series. When is it stronger?", "Immediately", "After a rival turn", "Magic ATK", 1000, 1100},
    {"Reclaim a set spell by giving up this turn’s remaining summons.", "Keep one allowance", "Spend all summons first", "Spells returned", 1, 0},
    {"A 1,000 spell touches two allies. Which gets the bigger buff?", "Matching series", "Other series", "ATK increase", 1050, 1000},
    {"Gain one save with matching Magic. The spell has a large numeric value.", "Cast Ward", "Cast numeric boost", "Saves granted", 1, 0},
    {"Which confirmation leaves your spell in its original slot?", "A target remains", "Target left play", "Cards still set", 0, 1},
    {"A trap weakens the first attacker above 3,500. Choose the trigger.", "3,500 ATK", "3,501 ATK", "Power removed", 0, 500},
    {"Convert up to 2,000 current ATK into temporary DEF without overdrawing.", "Convert 2,100", "Convert 800", "Protection gained", 0, 800},
    {"Recover suppressed power while retaining 700 accumulated damage.", "Leave penalty", "Cleanse", "Current ATK", 1500, 2000},
    {"A set card is suppressed for a full turn. When is it playable again?", "After expiry", "Immediately", "Playable spells", 1, 0},
    {"Target lane 2 under forced highest-DEF targeting. Which layout lets you choose it?", "All defenders tied", "Lane 2 is wounded", "Lane 2 targeted", 1, 0},
    {"Preserve a set spell against removal. Choose its neighbor.", "Sacrificial cover", "Numeric spell", "Original card intact", 1, 0},
    {"A conjurer has one copy per turn. Which source gives power?", "Numeric boost", "Ward", "Copied ATK", 500, 0},
    {"A delayed 300 heal doubles after Battle. Which fighter receives it?", "Same-lane replacement", "Original survivor", "DEF restored", 0, 600},
    {"A two-tribute summon is coming. Deny its first attack.", "Set a boost", "Set the arrival trap", "Attacks denied", 0, 1},
    {"Search the deck for card 22. Choose the payment.", "Same card twice", "Two different set cards", "Cards found", 0, 1},
    {"Remove only the 500 Magic bonus. Rank and Theater must stay.", "Skip dispel", "Dispel Magic", "Magic removed", 0, 500},
    {"Two allies share 3,001 DEF equally. Give the left ally the extra point.", "Left is primary", "Right is primary", "Left DEF", 1501, 1500},
    {"A prepared boost follows its ally from lane 1 to lane 3. Find it.", "New lane", "Original lane", "Attached spells", 1, 0},
    {"Maximize a solitary Magic bonus on another series.", "Leave other slots empty", "Set a second card", "Boost ATK", 1300, 1000},
    {"Reveal a single character to fund a surprise response from series 1.", "Reveal series 2", "Reveal series 1", "Responses enabled", 0, 1},
    {"A 2,000 DEF fighter has lost 700. Choose a Theater.", "Foreign series", "Home series", "Remaining DEF", 1300, 1700},
    {"After three replacements, protect a printed 2,000 attacker’s home bonus.", "End on foreign terrain", "Keep matching terrain", "Current ATK", 2000, 2400},
    {"Your rival owns the Theater. Match its series to gain the shared buff.", "Use another series", "Match the rival", "Your ATK", 2000, 2400},
    {"A Warded native has 100 DEF left including terrain. Keep it alive.", "Preserve terrain", "Remove home terrain", "Remaining DEF", 100, 0},
    {"Replace an enemy Theater. Choose the series for an underdog draw.", "One allied slot", "Two allied slots", "Bonus draws", 1, 0},
    {"Neutral terrain temporarily suppresses a matching Theater. Time the attack.", "After one round", "Immediately", "ATK", 2400, 2000},
    {"A foreign Theater replaces your own. Choose an attacker.", "Traveler", "Ordinary native", "ATK", 2400, 2000},
    {"Your scout faces a series 1 rival. Trigger the scout bonus.", "Replace with series 3", "Keep rival home terrain", "Scout ATK", 2000, 2300},
    {"An anchor blocks one hostile replacement. Take control.", "Attempt once", "Attempt twice", "Successful swaps", 0, 1},
    {"Exchange a held Theater for the active one. When do you recover the old card?", "Enemy controls it", "You control it", "Old cards returned", 0, 1},
    {"An ally faces foreign terrain. Choose a formation for the capped bonus.", "Three distinct series", "Two matching allies", "Extra DEF", 300, 0},
    {"A rotating Theater begins in offense. When does defense peak?", "Second round", "Opening round", "Bonus DEF", 400, 0},
    {"Earn a free heal after two rounds of control.", "Keep control", "Allow replacement", "DEF restored", 500, 0},
    {"A series 2 specialist receives series 1 Magic on a series 1 Theater. Maximize its boost.", "Borrow Theater affinity", "Printed series", "Magic power", 1050, 1000},
    {"Storm punishes repeating a lane across turns. After lane 1, choose the next strike.", "Repeat lane 1", "Switch to lane 2", "Strike ATK", 1600, 2000},
    {"Reveal the next draw to both seats by summoning on home ground.", "Foreign summon", "Matching summon", "Cards shown", 0, 1},
    {"Choose between a 20% home bonus and a one-turn 600 boost on 2,000 ATK.", "Keep the venue", "Retire the venue", "Immediate ATK", 2400, 2600},
    {"A traveler retains half of a departed bonus. Pick the next terrain.", "Foreign venue", "Matching replacement", "ATK", 2200, 2400},
    {"One replacement per turn is allowed. Make a second legal swap.", "Wait a turn", "Swap again now", "Successful exchanges", 2, 1},
    {"An ally can forfeit its attack to silence one enemy’s terrain bonus. Weaken lane 1.", "Contest lane 1", "Contest lane 2", "Lane 1 ATK removed", 400, 0},
    {"Replace card 9 in your opener. Draw a new card before returning the reject.", "Mulligan card 9", "Keep card 9", "New cards seen", 1, 0},
    {"Complete Discard 5 / Draw 1. How many cards must remain?", "Six", "Five", "Cards moved", 6, 0},
    {"Mill once and restore six cards. When can you mill again?", "Reenter Main", "Next turn", "Successful mills", 1, 2},
    {"Trigger a battle defeat reward from five units.", "Discard the five", "Defeat them in combat", "Combat rewards", 0, 5},
    {"The first card is the one you need. Scout the top six.", "Leave it first", "Move it to sixth", "Wanted cards drawn", 0, 1},
    {"Two Magic cards and three characters were discarded. Use your specialist.", "This turn", "Next turn", "Temporary ATK", 600, 0},
    {"Retrieve a discarded Theater by giving up Battle.", "Act in Main", "Enter Battle first", "Theaters recovered", 1, 0},
    {"Return three free units to deck bottom. Put card 3 first.", "Order 3, 1, 2", "Order 1, 2, 3", "Preferred first draws", 1, 0},
    {"Replace the normal draw with a fallen ally. Conserve your final card.", "Recover ally", "Draw from deck", "Deck remaining", 1, 0},
    {"Leave a fallen card available for a future search.", "Exhaust it now", "Leave it in grave", "Searchable cards", 0, 1},
    {"The last-card attacker grows stronger as the deck shrinks.", "Ten remaining", "Two remaining", "Extra ATK", 200, 1000},
    {"Protect your guardian’s large-deck bonus.", "Keep 19", "Keep 20", "Bonus DEF", 0, 500},
    {"A grave search needs three series. Two are already different.", "Repeat the first", "Add a third series", "Cards retrieved", 0, 1},
    {"Use a ghost before it expires. When is it still present?", "During Main", "After End Turn", "Ghost DEF", 1, 0},
    {"Trade a costly unit for a printed 2,000 ally. It must still be free.", "Rank one", "Rank two", "Valid swaps", 1, 0},
    {"You drew your last card. When can you still enter Battle?", "This turn", "Next empty turn", "Battle available", 1, 0},
    {"A one-turn shield is active on an empty-deck turn. When does it protect you?", "Before expiry", "After the skipped turn", "Shield remaining", 1, 0},
    {"Both decks empty, equal LP. Beat 2,000 surviving DEF.", "Keep 2,000", "Keep 2,001", "Wins", 0, 1},
    {"Extend your draw pile with a hand card.", "Wait for an empty deck", "Return it before exhaustion", "Extra draws funded", 0, 1},
    {"One card fell twice. Pay for a second return only when legal.", "Revive this turn", "Wait one turn", "Successful revivals", 1, 2},
    {"An injured donor has 2,400 ATK and 300 DEF. Maximize the transfer.", "Take the injured donor", "Take a 2,000 / 200 donor", "ATK plus DEF gained", 2700, 2200},
    {"Keep a Ward after raw stat absorption. Who should hold it?", "The receiver", "The donor", "Ward kept", 1, 0},
    {"Only ranked printed ATK transfers. Choose a 2,000 base donor.", "Rank two", "Rank one doubled", "Banked ATK", 2200, 2000},
    {"Vash returns and is replayed after absorbing once. When can he absorb again?", "Following turn", "Same turn", "Absorptions available", 1, 0},
    {"Bait the first teleport with a 300 or 2,000 strike. Preserve lethal power.", "Strongest first", "Weakest first", "Power retained", 300, 2000},
    {"Three occupied lanes grant rewards per committed attack. Pick the higher count.", "One spread", "Two separate spreads", "Attack rewards", 1, 2},
    {"Protect both revived twins from a 2,000 ATK spread.", "Start both on board", "Revive after Fusion falls", "Combined twin DEF", 2000, 4000},
    {"Two defenders each have 900 DEF. Choose a 2,000 ATK line.", "Single hit", "Randy spread", "Knockouts", 1, 2},
    {"The middle unit can teleport during a spread. Preserve its DEF.", "Dodge available", "Dodge spent", "Center DEF", 2000, 1000},
    {"An immune defender blocks your path. Choose the effective removal.", "Battle", "Targeted removal", "Defeats", 1, 0},
    {"Which effect lands on protected Scooby?", "Friendly heal", "Hostile penalty", "Effects resolved", 1, 0},
    {"Save the final draw while recovering a crew ally.", "Use fallen ally", "Deck only", "Deck remaining", 1, 0},
    {"LP selected a recovery target. Avoid wasting the activation.", "Move it before resolution", "Keep the target in place", "Recoveries", 0, 1},
    {"One slot remains. Bring back twin 82.", "Prioritize 81", "Prioritize 82", "Twin 82 in play", 0, 1},
    {"Revival disables abilities. Which twin retains higher base ATK?", "Rank one", "Rank three", "Revived ATK", 2000, 2400},
    {"End Turn while a forced attacker is marked.", "Exhaust it", "Leave it ready", "Pass allowed", 1, 0},
    {"Earn Fusion’s return reward. Pick a target.", "Ordinary unit", "Immune Scooby", "Draw rewards", 1, 0},
    {"Two rivals have equal ATK. Maximize the cost to replay a bounced card.", "Prioritize tribute cost", "Choose first free rival", "Tributes required", 2, 0},
    {"The twins attacked together. When may they fuse again?", "After the cooldown", "Next Main", "Eligible twins", 2, 0},
    {"Search against three 900 DEF defenders. Maximize knockouts.", "Take a lone hitter", "Prefer the sweeper", "Projected defeats", 1, 3},
    {"Reach the fourth completed draw phase. Which draw counts?", "Mill draw", "Regular draw", "RVS eligible", 0, 1},
    {"The rival has four cards in hand and two in play. Maximize the burst.", "Balance to three each", "Keep the 4 and 2 split", "Burst damage", 3000, 4000},
    {"Two bodies and one held card. Which additional zone counts for the burst?", "Graveyard", "Set Magic", "Burst damage", 2000, 3000},
    {"With five cards held and one fielded, balance before RVS arrives.", "Move two cards", "Move one card", "LP saved", 2000, 1000},
    {"You have 800 LP. Maximize a legal payment without losing your last point.", "Pay 799", "Pay 800", "Payment accepted", 799, 0},
    {"Set 9,000 ATK even if Battle is confirmed twice.", "Pay 750 twice", "Pay 500 twice", "Final ATK", 9000, 6000},
    {"Defeat 9,001 DEF with the least safe knockout payment.", "Round up to 751", "Pay 750", "Knockouts", 1, 0},
    {"Plan for a 10,000 incoming hit against a 9,001 target.", "Offense alone", "Include defense", "Surviving DEF", 0, 8},
    {"After 5,000 damage, replace the 750 payment next Battle.", "Pay 750", "Pay 1,000", "Fresh DEF", 9000, 12000},
    {"Keep hand cards after paying 1,000 last Battle. Fatigue is active.", "Pay 1,000 again", "Pay 999", "Cards retained", 2, 3},
    {"Block the boss’s next attack without removing him.", "Suppress once", "Deal 9,000 damage", "Attack prevented", 9000, 0},
    {"Earn a fallen-card reward from a 9,000 hit.", "Attack a normal unit", "Attack immune RVS", "Fall rewards", 1, 0},
    {"Maximize the Water copy pool before the snapshot.", "Expose three rivals", "Expose one rival", "Frozen candidates", 3, 1},
    {"One slot remains. Pick the strongest of three candidates.", "Third at 3,000", "First at 2,000", "Copy ATK", 3000, 2000},
    {"Trigger the boss burst once. Which entry is eligible?", "Generated Water copy", "Original summon", "LP burst", 0, 4000},
    {"Two allied Water supports grant power. Preserve the larger bonus.", "Remove one", "Keep both", "ATK and DEF bonus", 1000, 2000},
    {"Enable immunity without boosting allied stats. Choose the opposing unit.", "Non-Water", "Water", "Protection active", 0, 1},
    {"Get opposing Water below two before casting hostile Magic.", "Cast immediately", "Eliminate support first", "Removal available", 0, 1},
    {"Under the characters-only rule, what protects Bungusly from lethal damage?", "An allied character", "One set Magic", "Boss survives", 1, 0},
    {"A simultaneous lethal sweep removes the last ally. When is Bungusly still present?", "Just after the sweep", "After a follow-up", "Boss survives", 1, 0},
};
inline constexpr int Total=sizeof(Challenges)/sizeof(Challenges[0]);
inline int Simulate(int number,bool b,bool& valid){
    auto verifyTrial=[&](bool pass){if(!pass)valid=false;};
    switch(number){
        case 21: { auto f=Line();f.u[0]={};if(!b)f.u[2]={};return f.Center(); }
        case 22: { b=!b;Formation f;f.Put(0,Card(1));if(b)f.Put(1,Card(2));return f.Lone(0); }
        case 23: { b=!b;auto f=Line();f.Support(0);auto& a=f.u[b?2:1];int n=a.Power();a.Spend();verifyTrial(f.u[0].spent&&!a.boost);return n; }
        case 24: { auto f=Line();f.u[0].lost=500;f.u[0].ward=1;f.u[0].spent=true;f.battle=b;f.Swap(0,2);verifyTrial(!f.Swap(0,2));auto& a=f.u[2];return a.id==1&&a.ward&&a.spent?a.Left():0; }
        case 25: { b=!b;auto f=Line();auto d=Card(4,100,5000);if(!b)f.u[0].Spend();f.Pincer(d);verifyTrial(!b||(f.u[0].spent&&f.u[2].spent));return d.lost; }
        case 26: { auto f=Line();verifyTrial(f.Intercept(0,b?800:200)==1);verifyTrial(f.Intercept(0,b?200:800)==0);return f.u[0].lost; }
        case 27: { auto f=Line();if(!b)f.u[1]={};f.Sweep(1000);return f.u[2].Left(); }
        case 28: { b=!b;Formation f;f.Put(0,Card(1));f.u[0].Spend();int i=b?1:2;f.MoveAfter(0,i);verifyTrial(f.u[f.Find(1)].spent);return f.u[i].Left(); }
        case 29: { auto f=Line();return f.DuelPower(1,b?0:1); }
        case 30: { auto f=Line();int i=b?1:2;f.u[i].lost=800;bool used=f.Donate(0,i);verifyTrial(used==f.u[0].spent);return 800-f.u[i].lost; }
        case 31: { b=!b;auto f=Line();f.Retire(2);f.Join(2,Card(4));f.Retire(2);if(b)f.BeginTurn();f.Join(2,Card(5));return f.rallies; }
        case 32: { auto f=Line();f.battle=b;f.Retire(1);verifyTrial(!f.Retire(0)&&!f.draws);return 3-f.Count(); }
        case 33: { b=!b;auto f=Line();Pile hand;hand.Add(Card(5,3000));f.u[0].spent=b;f.Relay(0,hand);verifyTrial(hand.count||f.u[0].spent);return f.u[0].id==5?f.u[0].Power():0; }
        case 34: { b=!b;auto f=Line();f.u[0].challenger=true;if(!b)f.Swap(0,1);return f.Legal(0,0)+f.Legal(1,0)+f.Legal(2,0); }
        case 35: { auto f=Line();f.u[1].lost=100;f.u[0].lost=f.u[2].lost=800;verifyTrial(f.Share(1,600,b?2:0));return f.u[2].Left(); }
        case 36: { b=!b;Formation f;f.Put(0,Card(1));f.Prepare(0);f.Put(b?1:2,Card(2));return f.u[0].ambush; }
        case 37: { Formation f;f.Join(0,Card(1));auto flag=Card(2);flag.banner=true;f.Join(1,flag);if(b)f.Join(2,Card(3));else{f.Put(2,Card(4));f.Swap(0,2);}return f.u[2].Power(); }
        case 38: { auto f=Line();f.Pair(0,1,2400,b?1800:1200);verifyTrial(f.u[0].lost+f.u[1].lost==2400);return Smaller(f.u[0].Left(),f.u[1].Left()); }
        case 39: { b=!b;auto f=Line();Pile h;f.Dodge(1);if(!b)f.Put(1,Card(4));f.Return(h);verifyTrial(h.count==int(!b));return f.Find(2)>=0?f.u[f.Find(2)].Left():0; }
        case 40: { auto f=Line();f.Snapshot();if(b)f.u[1]=Card(4);else f.Swap(0,2);f.Survived();f.Survived();return f.draws; }
        case 41: { b=!b;auto g=Start();g.hand.v[0].atk=4000;g.hand.v[1].atk=b?2001:2000;g.Redraw();verifyTrial(!g.Redraw()&&g.hand.count==2);return g.draws; }
        case 42: { b=!b;auto g=Start();g.hand.v[0].series=-1;g.SetEarly(!b,0);verifyTrial(!g.used&&g.hand.count==2-int(!b));return !!g.set.id; }
        case 43: { auto g=Start();Pay p;p.finalCall=true;if(!b)return int(g.Direct());g.Deploy(0,0,p);return int(g.u[0].Power()==2500); }
        case 44: { b=!b;auto g=Start(),r=Start();g.ChooseFirst(b,r);verifyTrial(g.hand.count+r.hand.count==5);return g.hand.count; }
        case 45: { b=!b;auto g=Start();if(!b)g.Deploy(0,0);g.Next();verifyTrial(g.Free()>=0);return g.limit; }
        case 46: { auto g=Start();g.Deploy(0,0);g.Deploy(0,1);if(b)g.u[1].joined=0;g.hand.Add(Card(9,4000));Pay p;p.mask=3;p.fresh=true;verifyTrial(g.Deploy(0,0,p));int n=g.u[0].Ready();g.Next();verifyTrial(g.u[0].Ready());return n; }
        case 47: { b=!b;Deployment g;g.Put(0,Card(1));g.u[0].veteran=true;g.Next();g.Next();return g.Value(0,b); }
        case 48: { Deployment g;g.hand.Add(Card(48,2500));g.hand.Add(Card(2,1000,1000,b?1:2));Pay p;p.discard=1;g.Deploy(0,0,p);verifyTrial(g.hand.count==(b?0:2));return g.used; }
        case 49: { Deployment g;g.Put(0,Card(1));g.hand.Add(Card(2,4000,4000));Pay p;p.mask=1;p.discount=!b;if(!g.Deploy(0,0,p))return 0;int n=g.u[0].Left();g.u[0].Heal(2000);verifyTrial(g.u[0].Left()==4000);return n; }
        case 50: { b=!b;Deployment g;g.Put(0,Card(1));g.Put(1,Card(2));g.u[1].loan=!b;verifyTrial(g.CanPay(1)==b);g.Absorb(0,1);g.Next();verifyTrial(g.hand.count==int(!b));return g.u[0].extra; }
        case 51: { Deployment g;g.Put(0,Card(1));g.Put(1,Card(2,2000,2000,b?1:2));g.hand.Add(Card(3,4000));g.deck.Add(Card(4));Pay p;p.mask=3;p.drawDiversity=true;verifyTrial(g.Deploy(0,0,p));return g.draws; }
        case 52: { b=!b;Deployment g;g.Put(0,Card(1,1000,b?1000:2000));g.u[0].lost=b?500:1700;g.hand.Add(Card(2,2500));Pay p;p.mask=1;p.transfer=true;g.Deploy(0,0,p);return g.u[0].extra; }
        case 53: { b=!b;Deployment g;g.Put(0,Card(1));g.u[0].ward=1;if(b)g.u[0].Hit(2000);g.hand.Add(Card(2,2500));Pay p;p.mask=1;p.ward=true;g.Deploy(0,0,p);return g.u[0].ward; }
        case 54: { auto g=Start();Pay p;p.finalCall=b;g.Deploy(0,0,p);verifyTrial(g.Deploy(0,1)!=b);return g.u[0].Power(); }
        case 55: { b=!b;Deployment g;g.Put(0,Card(1));g.Put(1,Card(2));g.hand.Add(Card(3,4000));Pay p;p.mask=3;g.Deploy(0,0,p);verifyTrial(g.u[0].Ready());if(!b)g.Next();return g.Value(0); }
        case 56: { auto g=Start();g.hand.v[0].rank=2;Pay p;p.ceiling=b?1:2;g.Deploy(0,0,p);return g.used; }
        case 57: { auto g=Start();auto& f=g.hand.v[0];if(b)f.rank=2;else f.boost=400;verifyTrial(b||f.Power()==2400);bool ok=g.Deploy(0,0);verifyTrial(!ok||g.u[0].Power()==2000);return int(ok); }
        case 58: { b=!b;Deployment g;g.Put(0,Card(1));g.Put(1,Card(2));g.hand.Add(Card(3,4000));Pay p;p.mask=3;g.Deploy(0,b?-1:0,p);verifyTrial(g.hand.count==int(b));verifyTrial(g.used==int(!b));return int(g.u[0].id==1)+int(g.u[1].id==2); }
        case 59: { auto g=Start();g.Deploy(0,0);g.Deploy(0,1);if(b){g.hand.Add(Card(3,4000));Pay p;p.mask=3;g.Deploy(0,0,p);verifyTrial(g.Count()==1);}return g.limit-g.used; }
        case 60: { auto g=Start();if(b){verifyTrial(g.Rescue()&&!g.Draw());auto copy=g;copy.u[0]={};verifyTrial(!copy.Rescue());}return g.Count(); }
        case 61: { b=!b;Tactics t;auto a=Card(1,2400),d=Card(2,0,b?2300:2400);t.Strike(a,d);auto w=Card(3,0,2400);w.ward=1;a.spent=false;t.Strike(a,w);verifyTrial(w.Left()==1);int earned=t.filters;auto g=Start();if(earned)verifyTrial(t.Filter(g.hand,g.deck,0)==21&&!t.Filter(g.hand,g.deck,0));return earned; }
        case 62: { Tactics t;auto a=Card(1),d=Card(2,0,5000),c=Card(3);t.Strike(a,d,true);int n=t.Power(b?c:a,d);verifyTrial(t.Strike(c,d)&&!d.mark);return n; }
        case 63: { b=!b;Tactics t;auto a=Card(1),d=Card(2);d.lost=800;if(b)d.Heal(800);return t.Power(a,d,true); }
        case 64: { b=!b;Tactics t;auto a=Card(1),d=Card(2),c=Card(3);if(!b)t.Begin(c);return t.Power(a,d,false,true); }
        case 65: { Tactics t;auto a=Card(1),d=Card(2),c=Card(3);t.Split(a,d,c,1300,b?800:700);verifyTrial(a.spent!=b);return d.lost+c.lost; }
        case 66: { b=!b;Tactics t;auto a=Card(1),d=Card(b?2:0,0,3000);t.Specialist(a,d);return d.lost; }
        case 67: { Tactics t;auto a=Card(1),d=Card(2,b?2000:4000);if(b)d.power=400;return t.Power(a,d,false,false,true); }
        case 68: { Tactics t;auto a=Card(1,1000),d=Card(2);d.ward=1;if(b)t.Expose(a,d);else t.Strike(a,d);verifyTrial(d.id&&d.lost==(b?500:1000));return 1-d.ward; }
        case 69: { b=!b;Tactics t;auto a=Card(1,3000),d=Card(2),c=Card(3);d.rank=b?1:2;c.rank=2;t.Strike(a,d,false,true);t.Strike(a,c,false,true);verifyTrial(!t.follow);return t.strikes-1; }
        case 70: { Tactics t;auto a=Card(1);if(!b)t.Begin(a);else t.Pass(a);t.Pass(a);return a.stored; }
        case 71: { b=!b;Tactics t;auto a=Card(4,600);auto r=Trio();t.Redirect(a,r,0,1);verifyTrial(r.u[1].id==1);return r.u[b?0:1].lost; }
        case 72: { b=!b;Tactics t;auto a=Card(1,2400),d=Card(2,0,b?1600:2400);t.Heavy(a,d);int n=a.shield;t.Expire(a);verifyTrial(!a.shield);return n; }
        case 73: { Tactics t;auto a=Card(1),d=Card(2);d.shield=400;t.Heavy(a,d,!b);return !d.id; }
        case 74: { b=!b;Tactics t;auto a=Card(1);a.lost=1499;if(b)t.Gambit(a);verifyTrial(!b||a.Left()==1);return a.boost; }
        case 75: { b=!b;Tactics t;auto a=Card(1),d=Card(2);a.lost=1500;t.Heavy(a,d,false,b);verifyTrial(!d.id&&a.spent);return !!a.id; }
        case 76: { Tactics t;auto a=Card(1),c=Card(2,2000,2000,b?2:1),e=Card(3,2000,2000,3);auto d=Card(5,0,10000);t.Combo(a,d);t.Combo(c,d);int before=d.lost;t.Combo(e,d);return d.lost-before; }
        case 77: { b=!b;Tactics t;auto a=Card(1),d=Card(2);int venue=1;if(b)t.Strike(a,d);else t.Break(a,venue);verifyTrial(a.spent&&(b||d.Left()==2000));return !venue; }
        case 78: { Tactics t;auto a=Card(1),d=Card(2),e=Card(3);t.Strike(a,d,false,false,b);t.Strike(a,e,false,false,true);verifyTrial(!t.follow&&!t.Strike(a,e));return t.strikes; }
        case 79: { Tactics t;auto a=Card(1),d=Card(2,0,4000);t.Declare(b?2400:2000);t.Risk(a,d);return d.lost; }
        case 80: { b=!b;Tactics t;auto a=Card(1),d=Card(2),c=Card(3),e=Card(4),empty=Piece{};t.Strike(a,d);verifyTrial(!t.Choose(c,empty,false));t.Choose(c,e,!b);verifyTrial(!t.rift&&c.ward==int(!b));return e.lost; }
        case 81: { auto f=Card(1);f.ward=1;if(b)f.Hit(2000);verifyTrial(Defense::Grant(f));if(!b)verifyTrial(!Defense::Grant(f));return f.ward; }
        case 82: { b=!b;Defense g;auto f=Card(1);f.ward=2;g.Protect(f,2000,b);verifyTrial(b||f.ward==1);return g.defeats; }
        case 83: { b=!b;Defense g;auto f=Card(1);f.ward=1;g.Protect(f,2000,false,false,!b);return f.Left(); }
        case 84: { Defense g;auto f=Card(1);f.lost=1999;if(!b)f.Heal(500);g.Emergency(f);return f.ward; }
        case 85: { b=!b;Defense g;auto f=Card(1);f.lost=1000;f.ward=1;if(b)g.Trade(f);f.Hit(2000);return !!f.id; }
        case 86: { Defense g;auto r=Trio();r.u[0].ward=1;verifyTrial(g.Lend(r.u[0],r.u[2]));if(!b)r.u[0]=Card(6);g.Return(r);verifyTrial(!r.u[2].ward);return r.u[0].ward; }
        case 87: { Defense g;auto f=Card(1,1000,b?1001:1000);f.ward=1;g.Protect(f,2000,true,true);return g.defeats; }
        case 88: { b=!b;Defense g;auto f=Card(1);int count=b?2:1;for(int i=0;i<count;++i)g.Armor(f,1000/count,200);return f.Left(); }
        case 89: { Defense g;auto f=Card(1);g.Armor(f,b?200:1600,0,true);g.Armor(f,b?1600:200,0,true);return f.Left(); }
        case 90: { Defense g;auto f=Card(1);g.Delay(f,2400);if(b)f.Heal(500);g.EndMain(f);return f.Left(); }
        case 91: { b=!b;Defense g;auto f=Card(1);f.lost=700;g.Trailing(f,900,1000);if(b)g.Trailing(f,1100,1000);verifyTrial(f.lost==700);return f.Left(); }
        case 92: { Defense g;auto f=Card(1);if(b)g.Fortify(f);f={};int first=g.Direct(1000);verifyTrial(g.Direct(1000)==1000);return 1000-first; }
        case 93: { b=!b;Defense g;auto a=Card(1),d=Card(2,0,b?800:2000);g.Reflect(a,d,1600);verifyTrial(d.lost==1600);return a.lost; }
        case 94: { b=!b;Defense g;auto a=Card(1,b?3000:1500),d=Card(2);for(int i=0;i<4;++i)g.Endure(a,d,100);return d.permanent; }
        case 95: { Defense g;auto f=Card(1);f.lost=1400;g.main=!b;g.Rotate(f);verifyTrial(!g.Rotate(f)&&(b||f.Power()==600));return f.Left(); }
        case 96: { b=!b;Defense g;auto r=Trio();r.u[0].guard=r.u[1].guard=true;if(!b)r.u[0].lost=100;verifyTrial(g.Target(r,1));return g.Target(r,0); }
        case 97: { Defense g;Row r;r.Put(0,Card(1));g.main=!b;g.Convert(r,0);verifyTrial(g.summons==(b?3:2));return r.u[0].extra; }
        case 98: { Defense g;auto r=Trio();g.Stand(1,r.u[0],100);g.Stand(2,r.u[1],100);return 800-g.Stand(b?3:1,r.u[2],800); }
        case 99: { b=!b;Defense g;auto r=Trio();Pile h;if(!b)g.Retreat(r.u[1],2000,h);else g.Protect(r.u[1],2000);g.Next(r);verifyTrial(g.summons==(b?3:2)&&g.defeats==int(b));return h.count; }
        case 100: { auto f=Card(1);f.oath=true;f.lost=1000;if(!b)f.Spend();f.Heal(400);if(b)f.Spend();verifyTrial(!f.oath);return 1000-f.lost; }
        case 101: { b=!b;Magic m;m.Set(0,1);auto r=Trio();r.u[0].series=2;if(!b)m.Expire();m.Cast(0,r,1,true);return r.u[0].magic; }
        case 102: { b=!b;Magic m;m.Set(0,1);m.allowance=b;Spell out;m.Reclaim(0,out);verifyTrial(!m.allowance&&m.Count()==int(!b));return !!out.id; }
        case 103: { Magic m;m.Set(0,1);auto r=Trio();r.u[1].series=2;m.Cast(0,r,3);return r.u[b].magic; }
        case 104: { b=!b;Magic m;m.Set(0,1,b?Kind::Ward:Kind::Numeric);m.slots[0].amount=5000;auto r=Trio();m.Cast(0,r,1);return r.u[0].ward; }
        case 105: { b=!b;Magic m;m.Set(2,77);auto r=Trio();if(!b)r.u[1]={};m.Cast(2,r,2);return m.slots[2].id==77; }
        case 106: { Magic m;m.Set(1,8,Kind::Trap);auto a=Card(1,b?3501:3500);m.Trap(1,a);verifyTrial(m.Count()==int(!b));return a.penalty; }
        case 107: { b=!b;Magic m;auto f=Card(1);m.ExchangePower(f,b?2100:800);verifyTrial(f.Power()+f.shield==2000);return f.shield; }
        case 108: { Magic m;auto f=Card(1);f.lost=700;f.penalty=500;if(b)m.Cleanse(f);verifyTrial(f.Left()==1300);return f.Power(); }
        case 109: { Magic m;m.Set(1,42);m.Suppress(1);if(!b)m.Expire();verifyTrial(m.slots[1].id==42);return m.Legal(1); }
        case 110: { b=!b;Magic m;m.redirect=true;auto r=Trio();if(!b)r.u[1].lost=100;int i=m.Aim(r,1);verifyTrial(!m.redirect);return i==1; }
        case 111: { Magic m;m.Set(0,9);m.Set(1,10,b?Kind::Numeric:Kind::Cover);m.Remove(0);verifyTrial(m.grave==1&&m.Count()==1);return m.slots[0].id==9; }
        case 112: { b=!b;Magic m;m.Set(0,1,b?Kind::Numeric:Kind::Ward);m.Set(1,2,Kind::Copy);auto f=Card(1,0,1000,2);m.Copy(0,f);verifyTrial(!m.Copy(0,f)&&!m.Copy(1,f)&&!f.ward);return f.magic; }
        case 113: { b=!b;Magic m;auto r=Trio();m.Schedule(r.u[0],300);if(b)r.u[0]=Card(4);r.u[0].lost=800;m.AfterBattle(r);return 800-r.u[0].lost; }
        case 114: { Magic m;m.Set(0,1,b?Kind::Trap:Kind::Numeric);Deployment g;g.Put(0,Card(1));g.Put(1,Card(2));g.hand.Add(Card(3,4000));Pay p;p.mask=3;verifyTrial(g.Deploy(0,0,p));m.Arrival(0,g.u[0]);verifyTrial(g.Count()==1&&g.u[0].id==3);return g.u[0].spent; }
        case 115: { b=!b;Magic m;m.Set(0,8);m.Set(1,9);auto g=Start();Pile h;m.Search(0,b?0:1,g.deck,1,h);verifyTrial(m.grave==2*h.count&&(!h.count||h.v[0].id==22));return h.count; }
        case 116: { Magic m;Theater t;auto f=Card(1);f.rank=2;f.magic=500;int before=t.Power(f);if(b)m.Dispel(f);verifyTrial(t.Power(f)>=2640);return before-t.Power(f); }
        case 117: { Magic m;auto a=Card(1),c=Card(2);c.lost=999;if(b)m.Equalize(c,a);else m.Equalize(a,c);verifyTrial(a.Left()+c.Left()==3001);return a.Left(); }
        case 118: { b=!b;Magic m;m.Set(0,7);auto f=Line();m.slots[0].link=f.u[0].id;f.Swap(0,2);return m.Follow(0,f)==(b?2:0); }
        case 119: { Magic m;m.Set(0,1);if(b)m.Set(1,2);auto r=Trio();r.u[0].series=2;m.Cast(0,r,1,false,true);return r.u[0].magic; }
        case 120: { Magic m;auto g=Start();g.hand.v[1].series=2;bool ok=m.Reveal(g.hand,b?0:1,1);verifyTrial(g.hand.count==2&&m.shown==(b?11:0));return ok; }
        case 121: { b=!b;Theater t;auto f=Card(1);f.lost=700;if(b)t.series=2;return t.DefenseLeft(f); }
        case 122: { Theater t;Row r;auto f=Card(1);for(int i=0;i<3;++i){t.Change(0,b?1:2,r);verifyTrial(t.Power(f)<=2400);}return t.Power(f); }
        case 123: { b=!b;Theater t;t.owner=1;auto f=Card(1),r=Card(2);if(b)f.series=2;verifyTrial(t.Power(r)==2400);return t.Power(f); }
        case 124: { b=!b;Theater t;auto f=Card(1);f.ward=1;f.lost=2300;if(!b)t.series=2;t.RefreshVenue(f);verifyTrial(f.ward==1);return t.DefenseLeft(f); }
        case 125: { Theater t;t.owner=1;auto r=Trio();r.u[0].series=2;if(b)r.u[1].series=2;t.Change(0,2,r,true);t.Change(1,1,r);t.Change(0,2,r,true);return t.draws; }
        case 126: { b=!b;Theater t;t.neutral=true;auto f=Card(1);if(b)t.Round();verifyTrial(t.series==1);return t.Power(f); }
        case 127: { Theater t;auto f=Card(1);f.traveler=!b;t.series=2;int n=t.Power(f);verifyTrial(f.series==1);return n; }
        case 128: { Theater t;auto f=Card(1,2000,2000,2),d=Card(2);if(!b)t.series=3;return t.Scout(f,d); }
        case 129: { b=!b;Theater t;Row r;verifyTrial(t.Anchor(0,Card(7)));verifyTrial(!t.Change(1,2,r));if(!b)t.Change(1,2,r);return t.owner==1; }
        case 130: { Theater t;Row r;t.owner=b?0:1;int held=2;t.SwapHeld(0,held,r);verifyTrial(held+t.series==3);return held==1; }
        case 131: { Theater t;t.series=4;auto r=Trio();r.u[1].series=2;r.u[2].series=b?2:3;return t.Mixed(r,0); }
        case 132: { b=!b;Theater t;t.rotate=true;auto f=Card(1);if(b)t.Round();verifyTrial(t.Power(f)+t.DefenseLeft(f)==4400);return t.DefenseBonus(f); }
        case 133: { Theater t;auto r=Trio();r.u[0].lost=800;t.Round();if(b)t.Change(1,2,r);t.Round();t.Heal(0,r.u[0]);verifyTrial(!t.Heal(0,r.u[0]));return 800-r.u[0].lost; }
        case 134: { b=!b;Theater t;Magic m;m.Set(0,1);auto f=Card(1,2000,2000,2);int n=m.Value(0,f,false,false,b?t.Affinity(f):0);verifyTrial(f.Cost()==0&&f.series==2);return n; }
        case 135: { b=!b;Theater t;auto f=Card(1,2000,2000,2);t.Storm(0,0,f);t.Round();return t.Storm(0,b?0:1,f); }
        case 136: { Theater t;auto g=Start();auto f=Card(4,2000,2000,b?1:2);t.Reveal(f,g.deck);verifyTrial(g.deck.count==2&&(!t.publicTop||t.publicTop==21));return !!t.publicTop; }
        case 137: { b=!b;Theater t;auto f=Card(1);if(!b)t.Retire(0,f);int n=t.Power(f);f.EndTurn();verifyTrial(!f.boost);return n; }
        case 138: { Theater t;auto r=Trio();auto& f=r.u[0];t.Leave(f);t.series=b?1:2;t.RefreshVenue(f);int n=t.Power(f);t.EndBattle(r);verifyTrial(!f.carry);return n; }
        case 139: { Theater t;t.limited=true;Row r;int held=2;int n=t.SwapHeld(0,held,r);if(!b)t.NewTurn();n+=t.SwapHeld(0,held,r);verifyTrial(held==(b?1:2));return n; }
        case 140: { b=!b;Theater t;auto r=Trio();auto a=Card(4);t.Contest(a,r.u[b?0:1]);verifyTrial(a.spent&&t.Power(r.u[2])==2400);int n=2400-t.Power(r.u[0]);t.EndBattle(r);verifyTrial(t.Power(r.u[0])==2400);return n; }
        case 141: { Stock s;s.Fill(2);s.hand.Add(Card(9));if(!b)s.Mulligan(0);verifyTrial(b||(s.deck.v[1].id==9&&!s.Mulligan(0)));return Locate(s.hand,100)>=0; }
        case 142: { b=!b;Stock s;s.Fill(b?6:5);s.Mill();verifyTrial(s.deck.count==(b?0:5));return s.discard.count+s.hand.count; }
        case 143: { b=!b;Stock s;s.Fill(6);s.Mill();s.Fill(6);if(!b)s.End();else{s.Battle();s.battle=false;}s.Mill();return s.hand.count; }
        case 144: { Stock s;s.Fill(6);if(!b)s.Mill();else for(int j=0;j<5;++j)s.Lose(s.deck.Take(0));verifyTrial(!s.discard.count||!s.defeats);return s.defeats; }
        case 145: { b=!b;Stock s;s.Fill(6);s.Mill(b?5:0);return s.hand.v[0].id==100; }
        case 146: { b=!b;Stock s;s.Fill(6);s.deck.v[1].series=s.deck.v[4].series=-1;s.Mill();if(!b)s.End();return s.GraveAtk(); }
        case 147: { Stock s;s.discard.Add(Card(1,0,0,-2));if(b)s.Battle();s.Keeper(1);verifyTrial(!s.Battle());return s.hand.count; }
        case 148: { b=!b;Stock s;for(int i=1;i<=3;++i)s.fallen.Add(Card(i));if(b)s.Bottom(3,1,2);else s.Bottom(1,2,3);verifyTrial(s.deck.count==3&&!s.fallen.count);s.Draw();return s.hand.v[0].id==3; }
        case 149: { Stock s;s.Fill(1);s.fallen.Add(Card(8));s.Draw(b?0:8);verifyTrial(s.hand.count==1&&!s.Draw());return s.deck.count; }
        case 150: { Stock s;s.fallen.Add(Card(3));if(!b)s.Exhaust(3);s.End();return Locate(s.fallen,3)>=0; }
        case 151: { b=!b;Stock s;s.Fill(b?10:2);return s.LastPower(); }
        case 152: { Stock s;s.Fill(b?20:19);return s.Guardian(); }
        case 153: { b=!b;Stock s;for(int i=1;i<=3;++i)s.fallen.Add(Card(i,1000,1000,i==3&&b?1:i));s.Retrieve(1);return s.hand.count; }
        case 154: { b=!b;Stock s;s.fallen.Add(Card(1));s.Ghost(1);verifyTrial(s.field.u[0].muted&&s.field.u[0].loan);if(!b)s.End();return s.field.u[0].Left(); }
        case 155: { Stock s;s.hand.Add(Card(1,4000));s.fallen.Add(Card(2));s.fallen.v[0].rank=b?2:1;return s.ExchangeHand(0,2); }
        case 156: { b=!b;Stock s;s.Fill(1);s.Draw();if(!b){s.End();s.Draw();}return s.Battle(); }
        case 157: { Stock s;s.shield=1;s.Draw();verifyTrial(s.skipped);if(b)s.End();return s.shield; }
        case 158: { Stock s,q;s.field.Put(0,Card(1,1000,b?2001:2000));q.field.Put(0,Card(2));return s.Tie(q,500,500); }
        case 159: { b=!b;Stock s;s.Fill(b?0:1);s.hand.Add(Card(1));int n=s.deck.count;s.Extend(0);return s.deck.count-n; }
        case 160: { Stock s;int funds=2;s.fallen.Add(Card(1));s.Revive(1,funds);s.fallen.Add(s.field.u[0]);s.field.u[0]={};if(b)s.End();s.Revive(1,funds);verifyTrial(funds==int(!b));return 2-funds; }
        case 161: { Crew g;auto a=Card(1),d=Card(2,b?2000:2400);d.lost=b?1800:1700;g.Absorb(a,d);verifyTrial(!d.id);return a.power+a.extra; }
        case 162: { b=!b;Crew g;auto a=Card(1),d=Card(2);a.ward=b;d.ward=!b;g.Absorb(a,d);return a.ward; }
        case 163: { Crew g;auto a=Card(1),d=Card(2);d.rank=b?1:2;d.power=b?2000:0;g.Absorb(a,d,true);return a.power; }
        case 164: { b=!b;Crew g;auto a=Card(1),d=Card(2);g.Absorb(a,d);a=Card(1);d=Card(3);if(b)g.Next();return g.Absorb(a,d); }
        case 165: { b=!b;Crew g;Row r;r.Put(0,Card(1,2000));r.Put(1,Card(2,300));int i=b?0:g.Weakest(r);r.u[i].Spend();return r.u[1-i].Power(); }
        case 166: { Crew g;auto r=Trio();Pile p;auto a=Card(5,400),c=Card(6,400);g.Spread(a,r,p);verifyTrial(g.rewards==1&&!g.Spread(a,r,p));if(b)g.Spread(c,r,p);return g.rewards; }
        case 167: { b=!b;Crew g;Row r;Pile h;auto a=Card(8);g.fusion=9;g.twin1=1;g.twin2=2;if(!b){r.Put(0,Card(9,0,500));h.Add(Card(1));h.Add(Card(2));}else{r.Put(0,Card(1));r.Put(1,Card(2));}g.Spread(a,r,h);return r.u[0].Left()+r.u[1].Left(); }
        case 168: { Crew g;Row r;r.Put(0,Card(1,0,900));r.Put(1,Card(2,0,900));auto a=Card(3);Pile p;if(b&&g.Forecast(r,a.Power())>=2)g.Spread(a,r,p);else r.u[0].Hit(a.Power());return 2-r.Count(); }
        case 169: { Crew g;g.evader=2;g.dodged=b;auto r=Trio();auto a=Card(5);Pile p;g.Spread(a,r,p);verifyTrial(r.u[0].lost==1000&&r.u[2].lost==1000);return r.u[1].Left(); }
        case 170: { b=!b;Crew g;g.immune=1;Row r;r.Put(0,Card(1));Pile h;if(b&&g.Threat(r)<0)r.u[0].Hit(2000);else g.Bounce(r.u[0],h);verifyTrial(!h.count);return !r.Count(); }
        case 171: { Crew g;g.immune=1;auto d=Card(1);d.lost=700;g.Effect(d,!b);verifyTrial(!d.penalty);return d.lost<700; }
        case 172: { b=!b;Crew g;Stock s;s.Fill(1);if(b)s.fallen.Add(Card(8));Row r;g.Search(s.deck,s.fallen,s.hand,r,3);return s.deck.count; }
        case 173: { b=!b;Crew g;Pile p,h;p.Add(Card(4));if(b)p.Take(0);g.Recover(p,4,h);verifyTrial(g.activated==bool(h.count));return h.count; }
        case 174: { Crew g;auto r=Trio();r.u[1]={};Pile h;h.Add(Card(81));h.Add(Card(82));g.Twins(r,h,b?82:81,b?81:82);verifyTrial(h.count==1);return r.Find(82)>=0; }
        case 175: { b=!b;Crew g;Row r;Pile h;auto f=Card(81);f.rank=b?1:3;h.Add(f);g.Twins(r,h,81,82);verifyTrial(r.u[0].muted);return r.u[0].Power(); }
        case 176: { b=!b;Crew g;auto f=Card(1);f.mark=1;f.spent=b;return !g.Forced(f); }
        case 177: { Crew g;g.immune=5;Pile h;auto f=Card(b?5:2);g.Bounce(f,h);verifyTrial(h.count==g.rewards);return g.rewards; }
        case 178: { b=!b;Crew g;Row r;r.Put(0,Card(1));r.Put(1,Card(2,2000,4000));return r.u[b?g.Threat(r):0].Cost(); }
        case 179: { Crew g;auto a=Card(81),c=Card(82),d=Card(2);g.Combine(a,c,d);g.Next();if(!b)g.Next();verifyTrial(a.spent&&c.spent);return int(g.MayFuse(81))+g.MayFuse(82); }
        case 180: { Crew g;Pile p,h,grave;p.Add(Card(1));p.Add(Card(8));p.Add(Card(9));auto r=Trio();for(auto& f:r.u)f.def=900;int id=g.Search(p,grave,h,r,b?8:0);return id==8?g.Forecast(r,2000):1; }
        case 181: { b=!b;Stock s;s.Fill(10);s.drawPhases=3;if(b)s.Mill();else s.Draw();return Boss{}.Eligible(s); }
        case 182: { Boss g;int n=g.Burst(b?4:3,b?2:3,0,false);verifyTrial(n==g.Burst(0,0,0,false));return n; }
        case 183: { b=!b;Boss g;return g.Burst(1,2,b?0:1,false); }
        case 184: { b=!b;Boss g;int k=g.Shift(5,1,b?2:1);return 5000-g.Burst(5-k,1+k,false,false); }
        case 185: { Boss g;g.lp=800;g.Pay(b?800:799);verifyTrial(g.lp>=1);return g.paid; }
        case 186: { b=!b;Boss g;int n=b?750:500;g.Pay(n);verifyTrial(!g.Pay(n)&&g.lp==20000-n);return g.power; }
        case 187: { Boss g;g.Pay(b?750:g.Plan(9001));verifyTrial(b||g.power==9012);return g.power>=9001; }
        case 188: { Boss g;g.Pay(g.Plan(9001,b?10000:0));g.Hit(10000);return g.power-g.lost; }
        case 189: { b=!b;Boss g;g.Pay(750);g.Hit(5000);g.Next();g.Pay(b?750:1000);return g.power-g.lost; }
        case 190: { Boss g;g.Pay(1000,true);g.Next();g.Pay(b?999:1000,true);return g.held; }
        case 191: { Boss g;g.Pay(750);if(!b)g.suppressed=true;else g.Hit(9000);int n=g.Swing();verifyTrial(g.Swing()==9000);return 9000-n; }
        case 192: { b=!b;Boss g;g.Pay(750);auto f=Card(1,0,9000);return b?f.Hit(9000):g.Hit(9000); }
        case 193: { auto g=Pool();g.enemies=Trio();if(b){g.enemies.u[1]={};g.enemies.u[2]={};}g.Capture();g.Copy(0);g.Capture();return g.count; }
        case 194: { b=!b;auto g=Pool();g.allies.Put(1,Card(7,100,100,9));g.enemies=Trio();g.enemies.u[2].atk=3000;g.Capture();g.Copy(b?2:0);verifyTrial(!g.Copy(1));return g.allies.u[2].Power(); }
        case 195: { b=!b;auto g=Pool();g.enemies.Put(0,Card(9));g.Capture();g.Copy(0);auto f=b?g.allies.u[1]:g.enemies.u[0];return f.muted?0:Boss{}.Burst(4,2,0,false); }
        case 196: { auto g=Pool();g.allies.Put(1,Card(6,0,100,9));g.allies.Put(2,Card(7,0,100,9));if(!b)g.allies.u[1]={};return g.Bonus(); }
        case 197: { b=!b;auto g=Pool();g.enemies.Put(0,Card(2,100,100,b?1:9));verifyTrial(!g.Bonus());return g.Protected(); }
        case 198: { auto g=Pool();g.allies.Put(1,Card(3,0,500,9));int i=g.Priority();if(b&&i>0)g.allies.u[i].Hit(500);return g.Priority()==0; }
        case 199: { auto g=Pool();if(!b)g.allies.Put(1,Card(2));else g.magic=1;g.Sweep(2000);return !!g.allies.u[0].id; }
        case 200: { b=!b;auto g=Pool();g.allies.Put(1,Card(2));g.Sweep(3000);verifyTrial(g.allies.Count()==1);if(!b)g.Sweep(1);return !!g.allies.u[0].id; }
        default:valid=false;return 0;
    }
}
struct Session {
    int index=0,picked=-1,score=0,attempts=0;
    bool seen[Total]{};
    bool mastered[Total]{};
    int pending = 0;

    // Search once around the deck, including the current trial last.
    bool Seek(bool review)
    {
        for (int step = 1; step <= Total; ++step)
        {
            const int target = (index + step) % Total;
            if (review ? (seen[target] && !mastered[target]) : !seen[target])
            {
                Move(step);
                return true;
            }
        }
        return false;
    }
    const Challenge& Current() const {return Challenges[index];}
    void Move(int step){index=((index+step)%Total+Total)%Total;picked=-1;}
    bool Answer(int choice){
        if(choice<0||choice>1||picked!=-1)return false;
        bool valid=true;
        int a=Simulate(index+21,false,valid),b=Simulate(index+21,true,valid);
        if(!valid||a!=Current().firstValue||b!=Current().secondValue)return false;
        picked=choice;
        const bool correct = (b > a) == bool(choice);
        if (!seen[index])
        {
            seen[index] = true;
            ++attempts;
            if (correct) ++score;
            else ++pending;
        }
        else if (correct && !mastered[index])
        {
            --pending;
        }
        // Comparing the other outcome after success never reopens a trial.
        if (correct) mastered[index] = true;
        return true;
    }
};
}

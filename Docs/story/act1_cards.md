# Story cards: drafts for Jaymin to approve

**Status: DRAFTS.** Claude wrote these in Week 4 to replace the `[TODO story]` placeholders. They draw on the
Anansesem tale of how Ananse bought the stories from Nyame and caught Onini with the palm-branch trick,
and on the PRD's act structure: the Prologue's cost is Ntikuma, and Act I's cost is Ananse's good name.
Change anything you like: the text lives in the map scripts (`Tools/maps/*.py`, then rebuild the maps)
and, for the Onini and herald cards, in `Source/Ananse/Enemies/AnanseOnini.cpp` and `AnanseOwuoHerald.cpp`.

## Prologue

| Where | Title | Text |
|---|---|---|
| Start (`Story_Intro`) | The compound of Kweku Ananse | Dusk settles over the village. From the funeral ground beyond the path comes the sound of a drum no living hand is beating. |
| Grave-Keeper (`Story_GraveKeeper`) | The Grave-Keeper | A keeper of the dead bars the way: the graves have woken, and it wants no spider among them. *(then the Grave Slam hint)* |
| Gauntlet (`Story_Gauntlet`) | The funeral ground | Owuo's wraiths pour into the funeral ground. Hold it - the pots of palm oil and the edge of the pit are your friends. |
| Herald arena (`Story_Herald`) | Owuo's herald | Drums sound from the sky road. Owuo, Death himself, has sent his herald for Ntikuma. Stand your ground. |
| Herald, spoken (subtitles) | Owuo's Herald | "Kweku Ananse. Owuo has sent for the boy. Stand aside." / "Strike all you like, spider. Death does not bleed." / "Owuo's house is waiting. The boy comes with me." |
| Scripted loss | Owuo takes Ntikuma | No staff can stop Death's messenger. The herald lifts Ntikuma into the sky, towards the house of Owuo. But a spider's thread reaches anywhere. Ananse will follow. |
| Top of the climb (`Story_End`) | Gate of the Sky Court | At the top of the thread waits Nyame, the Sky God, keeper of every story. Ananse has come to bargain for his son. |

## Act I - The Tano river

| Where | Title | Text |
|---|---|---|
| Start (`Story_Act1`) | Act I - The Tano river | Nyame named his price for the stories: Onini the python, the Mmoboro hornets, Osebo the leopard and Mmoatia. Ananse, laughing, added his own mother. First, Onini. Ananse follows the Tano river to the drowned palm grove. |
| Odenkyem (`Tutorial_Odenkyem`, prompt) | - | Odenkyem the crocodile! Watch his long, low LUNGE - step aside or slip it (Circle / Option). Onini strikes the same way. |
| The grove (`Story_Grove`) | The drowned palm grove | Onini lies coiled in the flooded grove and boasts that nothing in the forest is longer than he is. Ananse has cut a palm branch - and has a question ready. |
| Onini bound | Onini is bound | "Are you longer than this palm branch?" Ananse asked. Onini stretched out along it to prove it, and Ananse tied him fast - only to measure him, of course. The first of Nyame's prices is paid. |
| The cost | The price of a trick | The river people saw the python tied by a lie. "Ananse the cheat," they call him now, and the Tano will remember it. Ananse has Onini for Nyame. His good name stays behind on the riverbank. |
| End of the slice | To be continued | Three prices remain: the Mmoboro hornets, Osebo the leopard and Mmoatia - and the one Ananse added himself. Thank you for playing. |

## Notes for review
- Nyame's list follows the PRD (Onini, Mmoboro, Osebo, Mmoatia) plus Ananse's mother, whom Ananse adds himself.
- The herald's lines are short so they read as subtitles. Speaker names show when Settings > Subtitles is on.
- Twi words used in the cards are explained in the in-game Twi glossary (Settings > Twi glossary). Please check the spellings and meanings with the cultural advisers.

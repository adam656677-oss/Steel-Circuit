"""Writes Data/Campaign/StoryBeats.csv from the confirmed story outline.

Edit the BEATS list here, run `python3 tools/make_story_beats.py`, then re-run
sc_build_all in the editor to reimport the data table.
Order interleaves Andrew's days and Adam's nights on one school-year calendar.
"""
import csv
import pathlib

# (id, order, act, track, kind, edition, title, summary, calendar, flag)
BEATS = [
    # Prologue: two versions of the same meeting.
    ("P0.1", 0, 0, "Prologue", "Cutscene", "FullOnly", "Down South",
     "A wounded soldier walks into the Magnolia General ER with a story about Camp Shelby. Amanda stitches him up; he asks if he can come back.", "Twelve years ago", "MetAmanda"),
    ("P0.1K", 0, 0, "Prologue", "Cutscene", "SchoolOnly", "Mom's Bedtime Story",
     "Amanda tells Andrew the story of the soldier with the worst stitches she ever saw. He has heard it a hundred times.", "Twelve years ago", "MetAmanda"),

    # Act 1: Hawk.
    ("D1.1", 100, 1, "Day", "Tutorial", "Both", "The Garage",
     "A Saturday with Dad building something small. First tutorial: parts, stats, a first test. Dad's hobby bot sits under a sheet. Uncle Darby stays for supper.", "Late August", "GarageTutorialDone"),
    ("D1.2", 110, 1, "Day", "Cutscene", "Both", "Season Kickoff",
     "Mayor Deuce Whitaker announces a record School League purse thanks to new partners. Andrew decides: if he wins, his family can leave.", "Late August", ""),
    ("N1.1", 115, 1, "Night", "Cutscene", "FullOnly", "A Ghost, Part One",
     "Colonel Crane buys a company in a town nobody visits. Behind closed doors the Mayor shakes his hand.", "Late August", "CraneBoughtFactory"),
    ("D1.3", 120, 1, "Day", "Hub", "Both", "The Scrapyard Hornets",
     "Andrew meets Jay, Lucia, Tank, Kenny and Ms. Banks. Wayne's salvage yard and the hardware store lead into Lucia's wiring tutorial.", "September", "WiringTutorialDone"),
    ("N1.2", 125, 1, "Night", "Hub", "FullOnly", "The Factory Floor",
     "Adam, Darby and Terry on shift. Adam quietly fixes Terry's mistake. 'That's why we call you Hawk.' Rumors of layoffs.", "September", ""),
    ("N1.3", 130, 1, "Night", "Cutscene", "FullOnly", "The Nightly Goodbye",
     "Andrew in bed, a kiss for Amanda, 'mind your momma.' Adam decides to climb the Neon League for the Vault's purse.", "September", ""),
    ("N1.4", 140, 1, "Night", "PitFight", "FullOnly", "The Hull",
     "Tier 1 pit fights inside a rusted barge on the Pearl River. Meet Mother Fontaine.", "September", "HullOpened"),
    ("D1.6", 145, 1, "Day", "Cutscene", "Both", "The Morning Handoff",
     "Bruised knuckles. 'I just slept wrong.' Boats on the Pearl River before school. 'I am the luckiest man alive.'", "September", ""),
    ("D1.4", 150, 1, "Day", "SchoolMatch", "Both", "First Matches",
     "Against the Riverside Gators and St. Bartholomew Knights. Jay's coding tutorial introduces assist behaviours.", "October", "CodingTutorialDone"),
    ("N1.5", 155, 1, "Night", "Cutscene", "FullOnly", "A Ghost, Part Two",
     "Crane at an observation window sees a bearded man who moves like someone he buried. The workers call him Hawk. He calls Viktor Lang.", "October", "CraneSuspects"),
    ("D1.5", 160, 1, "Day", "Cutscene", "Both", "The Titans",
     "First look at Preston Whitaker and a bot far too good for a middle school. 'How do they have parts like that?'", "October", ""),
    ("N1.6", 170, 1, "Night", "SetPiece", "FullOnly", "The Alley",
     "Set piece 1. Fontaine's men try to take Hawk's winnings. Adam ends it in seconds, hand-to-hand, holding back. Amanda patches his knuckles.", "October", "HullChampion"),
    ("D1.7", 180, 1, "Day", "SchoolMatch", "Both", "Act 1 Close",
     "The Hornets scrape a win over the Northgate Comets. Kids whisper about an underground fighter called Hawk.", "October", ""),
    ("N1.7", 190, 1, "Night", "Cutscene", "FullOnly", "An Invitation",
     "Rook Delacroix: 'My viewers want to see the Hawk.' Next stop: the Underpass.", "October", ""),

    # Act 2: The Ghost.
    ("D2.1", 200, 2, "Day", "SchoolMatch", "Both", "Rising",
     "Wins over the Delta Mules and Magnolia Muses. Series versus parallel wiring and smarter code.", "November", ""),
    ("N2.1", 205, 2, "Night", "PitFight", "FullOnly", "The Underpass",
     "Tier 2 under the painted bridge, livestreamed by Rook to outside bettors. Hawk's following explodes.", "November", "UnderpassOpened"),
    ("D2.2", 210, 2, "Day", "SchoolMatch", "Both", "The Wreck",
     "A brutal loss to the Titans tears the bot apart. Tank's repair arc. Dad helps Andrew rebuild on a Sunday.", "November", "RepairTutorialDone"),
    ("N2.2", 215, 2, "Night", "Cutscene", "FullOnly", "Terry's Mistake",
     "Terry brags at the diner that he's on Hawk's crew. Rook's people grab him.", "November", ""),
    ("N2.3", 220, 2, "Night", "SetPiece", "FullOnly", "Under the Bridge",
     "Set piece 2. Adam goes in alone and silent through the bridge's underworks and gets Terry out unseen. Handgun carried, rarely drawn.", "November", "TerryRescued"),
    ("D2.3", 225, 2, "Day", "Hub", "Both", "The Clue",
     "Tank finds a Titan part stamped PROTOTYPE - NOT FOR SALE. Lucia proves it breaks league rules.", "December", "FoundPrototypePart"),
    ("N2.4", 230, 2, "Night", "PitFight", "FullOnly", "Midpoint: Proof",
     "Hawk beats Rook's champion. Viktor Lang watches how he moves and calls Crane: 'It's him.'", "December", "ViktorConfirmed"),
    ("D2.4", 235, 2, "Day", "Cutscene", "Both", "Preston",
     "Preston overheard his father on the phone. The rivalry starts to soften.", "December", ""),
    ("N2.5", 240, 2, "Night", "Cutscene", "FullOnly", "Adam's Reveal",
     "Darby sees Viktor on the factory floor. Perry finds Crane Aegis. Flashback: the refused order, the kill team, 'target down.'", "December", "AdamKnowsCrane"),
    ("D2.5", 245, 2, "Day", "Hub", "Both", "Christmas",
     "Home, warm and loud. A strange car parked outside; Dad goes to 'check the mail' for a long time.", "Christmas", ""),
    ("N2.6", 250, 2, "Night", "PitFight", "FullOnly", "The Kiln",
     "Tier 3 dirty fights in the dead foundry. The Harlan twins are smuggling Crane's prototypes.", "January", "KilnOpened"),
    ("D2.6", 255, 2, "Day", "Cutscene", "Both", "The Rigged League",
     "Ms. Banks takes the evidence to the league office and it disappears. The Hornets will win the honest way.", "January", ""),
    ("N2.7", 260, 2, "Night", "SetPiece", "FullOnly", "Adam Sees Them First",
     "Set piece 3. After the Kiln title Adam sends his crew another way and loses the watchers in the dark foundry. Handgun and hand-to-hand.", "February", "KilnChampion"),
    ("D2.7", 270, 2, "Day", "SchoolMatch", "Both", "Act 2 Close",
     "The Hornets clinch a playoff spot. 'Dad, do you know who Hawk is?' 'Lot of fellas called Hawk, buddy.'", "February", ""),
    ("N2.8", 280, 2, "Night", "Cutscene", "FullOnly", "They Know",
     "The safehouse. Perry: 'They know.' Adam: 'Then we finish it. The Vault first. Then home.' He calls Eli about land.", "February", ""),

    # Act 3: Home.
    ("D3.1", 300, 3, "Day", "SchoolMatch", "Both", "Playoffs",
     "Against the Capitol Hill Senators, then a semifinal against St. Bartholomew.", "March", ""),
    ("D3.2", 310, 3, "Day", "Cutscene", "Both", "Preston's Choice",
     "Preston pulls the prototype parts off the Titans' bot himself. 'If we win, we win clean.'", "April", "PrestonClean"),
    ("D3.3", 320, 3, "Day", "SchoolMatch", "Both", "Championship Day",
     "Magnolia Coliseum: Hornets versus Titans, both bots clean. The Hornets win. 'Now we can leave.'", "May", "SchoolLeagueChampion"),
    ("D3.4", 330, 3, "Day", "Cutscene", "Both", "That Night",
     "'Dad, did you see?' 'I saw, buddy. Best thing I ever saw.'", "May", ""),
    ("N3.1", 335, 3, "Night", "Cutscene", "FullOnly", "The Goodbye, One More Time",
     "Andrew asleep with the trophy on his nightstand. A kiss for Amanda. The door closes.", "May", ""),
    ("N3.2", 340, 3, "Night", "PitFight", "FullOnly", "The Vault",
     "Tier 4 beneath the data center: Viktor Lang's pit. Hawk wins the Neon League and slips the money to Darby.", "May", "NeonLeagueChampion"),
    ("N3.3", 345, 3, "Night", "Cutscene", "FullOnly", "Darby at the Door",
     "Amanda, terrified it's the night. 'He's okay. He wanted me to bring you this.' Darby stops himself, then goes back for Adam.", "May", ""),
    ("N3.4", 350, 3, "Night", "Cutscene", "FullOnly", "The Plan",
     "Adam buys the land and the house. 'You and Andrew go ahead. I have one last score to settle.'", "May", ""),
    ("D3.5", 355, 3, "Day", "Cutscene", "Both", "Moving Day",
     "A new house far away near Eli. Uncle Darby drives them; Dad will come later. Goodbyes to the Hornets, Preston included.", "May", ""),
    ("N3.5", 360, 3, "Night", "Cutscene", "FullOnly", "The Buried Man",
     "Adam opens the safehouse. The full arsenal comes out. 'Now it's time to make sure no one will ever hurt my family.'", "May", "ArsenalUnlocked"),
    ("D3.6", 365, 3, "Day", "Hub", "Both", "The New House",
     "Eli welcomes them. Uncle Darby suddenly has to go. 'You're in good hands with Eli.'", "May", ""),
    ("N3.6", 370, 3, "Night", "SetPiece", "FullOnly", "The Doorsteps",
     "Set piece 4, the finale. The Hull, the Underpass, the Kiln, Darby arrives, the Vault, City Hall, Colonel Crane. Handguns, shotguns and rifles.", "May", "DoorstepsDone"),
    ("N3.7", 380, 3, "Night", "Cutscene", "FullOnly", "Now It's Time to Go Home",
     "The cover comes off the 1968 Camaro. Darby rides shotgun into the sunset.", "May", ""),
    ("D3.7", 390, 3, "Day", "Cutscene", "Both", "The Camaro",
     "A '68 Camaro pulls up the new drive: Dad and Uncle Darby. Andrew finds the box with the dog tag and the unit patch. Father and son start a new bot.", "June", "CampaignComplete"),
    ("N3.8", 400, 3, "Night", "Cutscene", "FullOnly", "Post-Credits",
     "One of the bosses he thought he killed is still alive: Crane.", "", "SequelHook"),
]

COLUMNS = ["Name", "Order", "Act", "Track", "Kind", "Edition", "Title", "Summary", "CalendarLabel", "Map", "GrantsFlag", "BeatId"]


def main():
    out = pathlib.Path(__file__).resolve().parent.parent / "Data" / "Campaign" / "StoryBeats.csv"
    ids = [b[0] for b in BEATS]
    assert len(ids) == len(set(ids)), "duplicate beat id"
    with out.open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f, quoting=csv.QUOTE_MINIMAL, lineterminator="\n")
        w.writerow(COLUMNS)
        for bid, order, act, track, kind, edition, title, summary, cal, flag in BEATS:
            w.writerow([bid, order, act, track, kind, edition, title, summary, cal, "", flag, bid])
    print(f"wrote {len(BEATS)} beats to {out}")


if __name__ == "__main__":
    main()

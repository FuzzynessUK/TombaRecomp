from BaseClasses import Tutorial
from worlds.AutoWorld import WebWorld

from . import constants


class APQuestWebWorld(WebWorld):
    game = constants.GAME
    theme = "grass"

    TUTORIAL_NAME = "Multiworld Setup Guide"
    DESCRIPTION = "A guide to setting up Tomba! Recomp (the Archipelago edition of the Tomba! recompilation) for MultiWorld."

    setup_en = Tutorial(
        TUTORIAL_NAME,
        DESCRIPTION,
        "English",
        "setup_en.md",
        "setup/en",
        ["FuzzynessUK"],
    )

    setup_fr = Tutorial(
        TUTORIAL_NAME,
        DESCRIPTION,
        "French",
        "setup_fr.md",
        "setup/fr",
        ["FuzzynessUK"],
    )

    tutorials = [setup_en, setup_fr]

    bug_report_page = "https://github.com/FuzzynessUK/TombaRecomp/issues"

# Tomba! Recomp APWorld

The Archipelago world for **Tomba! Recomp**, the Archipelago edition of the
[Tomba! recompilation](https://github.com/FuzzynessUK/TombaRecomp). It is maintained by FuzzynessUK; report problems
on the [Tomba! Recomp issue tracker](https://github.com/FuzzynessUK/TombaRecomp/issues).

It is a modified version of [Tomba! Archipelago](https://github.com/T4g1/ArchipelagoTomba) v1.6.1 by T4g1 and
bosshunter, the BizHawk world (the game "Tomba!"). The logic, locations and much of the notes below are theirs;
this edition changes the game name, the client (built into the recomp instead of BizHawk), the inventory, the
100 Year Old Chest and Ready Set Go rules, the popups and more. Problems with this edition are not theirs to fix.

The notes below are from the original world.

## Technical stuff

The game is patched at run time because:
* It's cool
* I wanted to
* It removes some complexity for end-user

## Locations and checks

* Once an event is cleared: Known location related to that event are automatically checked
* Once a flag in game is set indicating something that was picked up, corresponding locations are checked
* Finaly, when an item is inserted in the player inventory, the corresponding location is also checked

## Known limitations

* Baron is not randomized: There are too much event linked to that dog, it would remove too much content
* Furious Tornado is not randomized: There is an event on the Mailbox closely related to that item and it cause too much trouble to randomize it
* Frog and Blue powder are not randomized
* You can walk in the Masakari River if Archipelago send you that way (getting Fuel Bar before learning how to swim), in that case, you will receive a free Charity Wing to get out.

## References

* https://docs.google.com/spreadsheets/d/1eImavd7tPoulWOoT0km9wRioWRnIiDSCMftlX3A6swk/edit?usp=sharing
* https://github.com/hansbonini/psx_tomba
* https://docs.google.com/spreadsheets/d/1Ox03xmqWjtua23k9BP_nXFVbgvh-ot8RoQxDIXw4kFk/edit?usp=sharing
* https://www.deviantart.com/vgcartography/gallery

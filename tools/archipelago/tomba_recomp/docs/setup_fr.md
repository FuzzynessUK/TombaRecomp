# Guide d'installation de Tomba! Recomp

Tomba! Recomp est l'édition Archipelago de la recompilation de Tomba! : une version PC native de Tomba! (USA)
avec le client Archipelago intégré. Vous n'avez besoin ni de BizHawk, ni de RetroArch, ni d'un client séparé.

Ce monde est basé sur [Tomba! Archipelago](https://github.com/T4g1/ArchipelagoTomba) v1.6.1 de T4g1 et bosshunter,
la version BizHawk, qui correspond au jeu « Tomba! ». Cette édition est le jeu « Tomba! Recomp » : les deux peuvent
être installés côte à côte.

## Logiciels requis

- [Archipelago](https://github.com/ArchipelagoMW/Archipelago/releases) 0.6.7 ou plus récent.
- Depuis les [versions de Tomba! Recomp](https://github.com/FuzzynessUK/TombaRecomp/releases/latest) :
  - `TombaRecomp-USA-Archipelago-Windows.zip` : le jeu, avec le client et les mods recommandés.
  - `tomba_recomp.apworld` : ce monde.
- Votre propre copie officielle de Tomba! (USA), SCUS-94236, sous forme de paire .BIN + .CUE. Les autres régions,
  les images ISO ou CHD et les disques modifiés ne sont pas pris en charge. La communauté Archipelago ne peut pas
  vous la fournir.
- Windows 10 ou 11, 64 bits.

## Installation

1. Extrayez le ZIP dans son propre dossier et gardez tous les fichiers ensemble.
2. Lancez `TombaRecomp.exe` et choisissez votre `Tomba! (USA).cue` quand il vous le demande (le `.bin` doit être à
   côté).
3. Installez l'apworld : double-cliquez sur `tomba_recomp.apworld`, ou copiez-le dans le dossier `custom_worlds`
   d'Archipelago.

## Créer un fichier de configuration (.yaml)

- Utilisez la [page des options](https://fuzzynessuk.github.io/TombaRecomp/), qui explique chaque option, ou
- utilisez `Tomba.yaml` fourni avec la version et remplacez `name:` par le nom de votre slot, ou
- utilisez l'`Options Creator` du lanceur d'Archipelago et choisissez Tomba! Recomp.

Un YAML pour cette édition contient `game: Tomba! Recomp`. Placez-le dans le dossier `Players` d'Archipelago.

## Générer et héberger une partie

1. Avec vos fichiers de configuration dans le dossier `Players`, lancez le lanceur d'Archipelago et choisissez
   `Generate`.
2. Envoyez le résultat du dossier `output` sur [Archipelago : Host Game](https://archipelago.gg/uploads), ou cliquez
   sur `Host` dans le lanceur pour l'héberger localement.

## Rejoindre une partie MultiWorld

1. Dans le lanceur du jeu, appuyez sur **Archipelago**.
2. Saisissez l'adresse du serveur (par exemple `archipelago.gg:12345`), le nom de votre slot et le mot de passe
   s'il y en a un.
3. Appuyez sur **Launch**. Les objets arrivent et les vérifications sont envoyées pendant que vous jouez.

## Problèmes et retours

Signalez les problèmes de cette édition sur le [suivi des problèmes de Tomba! Recomp](https://github.com/FuzzynessUK/TombaRecomp/issues),
et non aux auteurs du monde BizHawk d'origine.

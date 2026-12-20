# OpenDemolition — Guide de jeu

**[Jeu en ligne](#jouer-à-deux-en-réseau)** · [English](../README.md) · [Télécharger la version 0.2.0](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.2.0/OpenDemolition-v0.2.0-source.zip) · [Dernière version](https://github.com/CodaLilitari/OpenDemolition/releases/latest) · [Installation](play.md) · [Commandes](controls.md)

Pour jouer à **Star Wars: Demolition** sur PC, il vous faut votre propre image du disque Dreamcast **US V1.001** au format CHD ou GDI.

## Préparer la première partie

Décompressez **OpenDemolition-v0.2.0-source.zip** dans un nouveau dossier. Les archives automatiques de GitHub omettent les outils Katana indispensables à l’installation.

Il vous faut **Python 3.10 ou plus récent avec Tk 8.6** et une carte graphique compatible **OpenGL 3.3**. Certains CHD nécessitent aussi libFLAC.

| Système | Outils nécessaires | Lancement depuis le dossier décompressé |
| --- | --- | --- |
| Windows x64 | LLVM Clang, outils de compilation C++ de Visual Studio, SDK Windows et [SDL3](https://github.com/libsdl-org/SDL/releases) pour développeurs (`VC`). Vous pouvez aussi utiliser MinGW-w64 GCC 64 bits avec SDL3 `mingw`. | Double-cliquez sur `OpenDemolition.pyw`. |
| Linux | GCC ou Clang, `pkg-config` et le paquet de développement SDL3. Selon la distribution, installez aussi `python3-tk`. | Exécutez `python3 OpenDemolition.pyw`. |

1. Cliquez sur **Browse** à côté de **Disc image** pour choisir votre fichier. Avec un GDI, gardez toutes les pistes ensemble.
2. Sous **Player folder**, gardez le dossier proposé ou choisissez un dossier vide en dehors des sources et de tout dépôt Git.
3. Si le lanceur demande SDL3, ouvrez **Build settings**. Sous **SDL3 development folder**, choisissez le dossier décompressé contenant `include` et `lib` pour la version VC ou `x86_64-w64-mingw32` pour MinGW. Validez avec **Done**.
4. Réglez **Render scale** et **Display mode**, puis cliquez sur **Set up & play**. La première compilation peut prendre plusieurs minutes.

[![Choix de l’image du disque et du dossier d’installation sous Windows](screenshots/setup.png)](play.md)

**Hors ligne**, choisissez **Yes** pour créer une sauvegarde sur la carte mémoire (VMU). Pour rejouer, ouvrez `OpenDemolition.pyw` en gardant l’image du disque au même endroit.

## Jouer à deux en réseau

Chacun voit le même [écran partagé](screenshots/online-windows.jpg). Les essais ont porté sur deux instances du jeu sur une même machine. Le fonctionnement entre deux PC reste à confirmer.

1. Utilisez la même version et les mêmes options de jeu. Fermez le jeu et ouvrez `Setup.pyw` (`python3 Setup.pyw` sous Linux). Repérez [**Player folder**](screenshots/setup-player.png) et ouvrez ce dossier. Sous Windows, tapez `powershell` dans la barre d’adresse de l’Explorateur et appuyez sur **Entrée**. Sous Linux, ouvrez un terminal dans ce dossier.
2. **Le joueur 1 (hôte)** communique son adresse en privé. Sur le même réseau, utilisez son IPv4 locale. Sous Windows, `ipconfig` l’affiche sous la carte réseau active. Par Internet, utilisez son IPv4 publique. Au besoin, l’hôte redirige le port UDP `7845` du routeur vers son PC. `127.0.0.1` désigne votre propre ordinateur.
3. **Le joueur 1** lance sa commande et attend. **Le joueur 2** remplace `192.168.1.23` par l’adresse de l’hôte, garde `:7845` et lance sa commande.

| Système | Le joueur 1 héberge la partie | Le joueur 2 rejoint la partie |
| --- | --- | --- |
| Windows PowerShell | `.\OpenDemolition.exe --host 7845 --input-delay 4` | `.\OpenDemolition.exe --join 192.168.1.23:7845` |
| Linux | `./OpenDemolition --host 7845 --input-delay 4` | `./OpenDemolition --join 192.168.1.23:7845` |

**Une fois la connexion établie**, la VMU est désactivée. L’hôte choisit **Yes** pour continuer **sans sauvegarder** (flèche gauche, puis `J` ou bouton A). Il choisit ensuite **2 PLAYER GAMES → Battle Versus**, l’arène et son pilote. Le joueur 2 choisit le sien. Le jeu attribue la seconde manette automatiquement. Le joueur 1 joue à gauche et le joueur 2 à droite.

## Commandes et mises à jour

Utilisez les flèches pour conduire, le clic gauche pour le laser et le clic droit pour l’arme ramassée. **F10** libère la souris. Le dossier du jeu contient vos [commandes](controls.md) dans `controls.txt` et vos sauvegardes VMU dans `saves/`.

La recherche automatique est désactivée par défaut. Sauvegardez et quittez le jeu, puis ouvrez `Setup.pyw` et choisissez **Check now**. **Install & play** installe la [mise à jour](play.md#updates) dans un autre dossier et copie vos commandes, vos réglages et vos sauvegardes VMU. Les sauvegardes rapides restent avec l’ancienne version.

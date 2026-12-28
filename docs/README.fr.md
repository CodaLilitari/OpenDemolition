# OpenDemolition — Portage natif en C

**[Jeu en ligne](#jouer-à-deux-en-réseau)** · [English](../README.md) · [Télécharger la version 0.5.0](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.5.0/OpenDemolition-v0.5.0-source.zip) · [Dernière version](https://github.com/CodaLilitari/OpenDemolition/releases/latest) · [Installation](play.md) · [Commandes](controls.md)

**[Télécharger l’APK de test pour Android (ARM64)](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.5.0-android-preview.1/OpenDemolition-android-arm64-debug.apk)** · [Guide d’installation en anglais](https://github.com/CodaLilitari/OpenDemolition/releases/tag/v0.5.0-android-preview.1)

Cette version se joue uniquement hors ligne. Il vous faut Android 9 ou une version ultérieure, OpenGL ES 3.0 et une image CHD de votre propre disque Dreamcast US V1.001 enregistrée sur l’appareil. Les essais sur téléphone et tablette restent à faire.

**Windows et Linux.** La v0.5.0 compile par défaut [le jeu en C](native.md). Dans **Setup → Enhancements**, vous pouvez choisir un pack de textures local et activer séparément les améliorations de l’image, du son et des vidéos. La [version recompilée de référence](play.md#recompiled-reference) se construit à part.

Pour jouer à **Star Wars: Demolition** sur PC, il vous faut votre propre image du disque Dreamcast **US V1.001** au format CHD ou GDI.

## Préparer la première partie

Décompressez tout le contenu de **OpenDemolition-v0.5.0-source.zip** dans un nouveau dossier. Le menu **Online** est inclus. Les archives automatiques **Source code** de GitHub ne contiennent pas Katana.

**Vous utilisez une version entre la v0.2.0 et la v0.4.0 ?** Sauvegardez et quittez le jeu. Ouvrez `Setup.pyw` et choisissez **Check now → Install & play** pour transférer les commandes et les sauvegardes VMU. Pour une installation manuelle, décompressez la v0.5.0 dans un nouveau dossier, ouvrez son `Setup.pyw` et choisissez un dossier vide dans **Player folder**. L’ancien dossier conserve le programme précédent.

Il vous faut **Python 3.10 ou plus récent avec Tk 8.6** et une carte graphique compatible **OpenGL 3.3**. Certains CHD nécessitent aussi libFLAC.

| Système | Outils nécessaires | Lancement depuis le dossier décompressé |
| --- | --- | --- |
| Windows x64 | LLVM Clang, outils de compilation C++ de Visual Studio, SDK Windows et [SDL3](https://github.com/libsdl-org/SDL/releases) pour développeurs (`VC`). Vous pouvez aussi utiliser MinGW-w64 GCC 64 bits avec SDL3 `mingw`. | Double-cliquez sur `OpenDemolition.pyw`. |
| Linux | GCC ou Clang, `pkg-config` et le paquet de développement SDL3. Selon la distribution, installez aussi `python3-tk`. La v0.3.0 ne se compilait pas avec GCC. Si c’était votre cas, téléchargez la v0.5.0 et recommencez l’installation. | Exécutez `python3 OpenDemolition.pyw`. |

1. Sous **Disc image**, cliquez sur **Browse** et sélectionnez votre fichier. Gardez toutes les pistes du GDI ensemble.
2. Pour une première installation, gardez le dossier proposé sous **Player folder**.
3. Si nécessaire, indiquez dans **Build settings** le dossier SDL3 contenant `include` et `lib` pour VC ou `x86_64-w64-mingw32` pour MinGW. Validez avec **Done**.
4. Réglez l’affichage et cliquez sur **Set up & play**. La compilation prend quelques minutes.

[![Choix de l’image du disque et du dossier d’installation sous Windows](screenshots/setup.png)](play.md)

**Hors ligne**, choisissez **Yes** pour créer une sauvegarde sur la carte mémoire (VMU). Pour rejouer, ouvrez `OpenDemolition.pyw` en gardant l’image du disque au même endroit.

## Jouer à deux en réseau

Tous les joueurs doivent avoir la même version native. La v0.5.0 ne peut pas rejoindre les parties des anciennes versions ou de la version recompilée. À trois ou quatre, réglez **PLAYERS** dans **Host Game**, puis sélectionnez **MULTI PLAYER GAMES** une fois tout le monde connecté. Les [essais en écran partagé](online.md#in-game-online-menu) ont eu lieu sur une même machine. Le jeu entre deux PC reste à confirmer.

Le joueur 1 (l’hôte) communique en privé son IPv4 locale si vous êtes sur le même réseau ou son IPv4 publique si vous jouez par Internet. Dans ce dernier cas, l’hôte devra peut-être rediriger le port UDP `7845` du routeur vers son PC. `127.0.0.1` désigne votre propre ordinateur.

1. Dans le menu principal, les deux joueurs choisissent [**Online**](screenshots/online-main.png), juste sous **Multi Player Games**.
2. **Le joueur 1** choisit [**Host Game**](screenshots/online-host.png), laisse les réglages tels quels, puis valide avec **Host Game**. Le jeu redémarre. L’écran peut rester noir jusqu’à la connexion du joueur 2.
3. **Le joueur 2** choisit [**Join Game**](screenshots/online-join.png), saisit uniquement l’adresse IPv4 de l’hôte dans **Host IP** et `7845` dans **Port**, puis valide avec **Join Game**.

**Rollback** est activé d’office pour les deux joueurs. Le jeu continue sans attendre l’autre PC et se corrige quand l’autre joueur fait quelque chose d’inattendu. Si l’image hésite avec un joueur éloigné, l’hôte peut passer **Input Delay** à 3 ou 4.

Naviguez avec les flèches et validez avec **Entrée**. À la manette, **A** active la saisie. Choisissez le chiffre avec gauche ou droite, puis modifiez-le avec haut ou bas. **A** valide, **B** annule.

En ligne, la VMU est désactivée. L’hôte choisit **Yes** pour continuer **sans sauvegarder** (gauche, puis `J` ou **A**), puis **2 PLAYER GAMES → Battle Versus** et l’arène. Chacun choisit son pilote. Le joueur 1 joue à gauche et le joueur 2 à droite.

### Autre méthode en ligne de commande

Fermez le jeu. Dans `Setup.pyw`, repérez [**Player folder**](screenshots/setup-player.png). Ouvrez PowerShell ou un terminal dans ce dossier. L’hôte lance sa commande et attend. Le joueur 2 remplace `192.168.1.23` par l’IPv4 de l’hôte en conservant `:7845` dans la [commande de connexion](online.md).

| Système | Héberger | Rejoindre |
| --- | --- | --- |
| Windows PowerShell | `.\OpenDemolition.exe --host 7845 --input-delay 2 --rollback 8` | `.\OpenDemolition.exe --join 192.168.1.23:7845 --rollback 8` |
| Linux | `./OpenDemolition --host 7845 --input-delay 2 --rollback 8` | `./OpenDemolition --join 192.168.1.23:7845 --rollback 8` |

Une fois connectés, suivez les mêmes étapes pour lancer la partie.

## Commandes et mises à jour

Utilisez les flèches pour conduire, le clic gauche pour le laser et le clic droit pour l’arme ramassée. **F10** libère la souris. Le dossier du jeu contient vos [commandes](controls.md) dans `controls.txt` et vos sauvegardes VMU dans `saves/`.

Hors ligne, **F5** enregistre la partie au prochain point compatible et **F9** recharge `states/quick-native.state`. Pour garder votre progression lors d’une mise à jour, sauvegardez sur la VMU depuis le menu du jeu.

Pour les prochaines [mises à jour](play.md#updates), sauvegardez et quittez le jeu. Ouvrez `Setup.pyw`, puis choisissez **Check now** et **Install & play**. La recherche automatique est désactivée par défaut.

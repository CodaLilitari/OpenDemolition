# OpenDemolition — Portage natif en C

**[Jeu en ligne](#jouer-à-deux-en-réseau)** · [English](../README.md) · [Dernière version](https://github.com/CodaLilitari/OpenDemolition/releases/latest) · [Guide complet en anglais](play.md) · [Commandes](controls.md)

Pour jouer à **Star Wars: Demolition**, il vous faut votre propre image du disque Dreamcast **US V1.001** au format CHD ou GDI, et rien d’autre : depuis la v0.5.1, ni Python ni compilateur.

## Téléchargement

| Votre système | OpenDemolition v0.7.0 |
| --- | --- |
| **Windows** 10 ou 11, 64 bits | **[OpenDemolition-v0.7.0-windows-x64.zip](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/OpenDemolition-v0.7.0-windows-x64.zip)** |
| **Linux** 64 bits, à partir de 2022 (Ubuntu 22.04 ou plus récent) | **[OpenDemolition-v0.7.0-linux-x64.tar.gz](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/OpenDemolition-v0.7.0-linux-x64.tar.gz)** |
| **macOS** 11 ou plus récent, puce Apple ou Intel (personne n’y a encore joué) | **[OpenDemolition-v0.7.0-macos-universal.tar.gz](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/OpenDemolition-v0.7.0-macos-universal.tar.gz)** |

## Préparer la première partie

1. Décompressez le tout dans un dossier à vous, dans Documents par exemple. Vos sauvegardes y resteront.
2. Ouvrez **OpenDemolition**. Windows et macOS ne connaissent pas le programme et [demandent d’abord](play.md#if-your-system-does-not-know-the-program). Sous Windows, choisissez **Informations complémentaires**, puis **Exécuter quand même**.
3. Cliquez sur **Browse** et sélectionnez votre image, ou déposez-la sur la fenêtre. Gardez toutes les pistes du GDI ensemble. Le programme la vérifie et la laisse où elle est.
4. Réglez **Render scale**, **Picture** et **Display mode**, puis cliquez sur **Play**. **Hors ligne**, choisissez **Yes** pour créer une sauvegarde sur la carte mémoire (VMU).

[![Fenêtre de démarrage avec l’image du disque, la taille de l’image, les améliorations et Play](screenshots/start.png)](play.md#the-start-window)

Ensuite, **OpenDemolition** lance directement le jeu. Pour revenir à cette fenêtre, ouvrez **OpenDemolition-Setup**. Dans **Enhancements**, vous pouvez activer séparément les améliorations de l’image, du son et des vidéos et choisir un pack de textures.

**Vous avez une version compilée sur votre ordinateur (v0.5.0 ou plus ancienne) ?** La nouvelle vous propose de copier vos sauvegardes la première fois que vous cliquez sur **Play**. Vous pouvez aussi continuer comme avant : `Setup.pyw → Check now → Install & play`. Pour [compiler le jeu vous-même](play.md#build-it-yourself), prenez le [ZIP du code source](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/OpenDemolition-v0.7.0-source.zip).

**Android.** Il existe un [APK de test (ARM64)](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.5.0-android-preview.1/OpenDemolition-android-arm64-debug.apk), uniquement hors ligne, pour Android 9 ou une version ultérieure avec OpenGL ES 3.0. Les essais sur téléphone et tablette restent à faire. [Guide d’installation en anglais](https://github.com/CodaLilitari/OpenDemolition/releases/tag/v0.5.0-android-preview.1)

## Nouveautés de la v0.7.0

- **Votre propre vue en ligne.** En ligne, vous voyez votre propre vue sur tout l’écran et entendez ce qui vous entoure. **F8** montre les vues de tous. À plusieurs sur un même ordinateur, l’écran reste partagé.
- **Vos propres commandes.** **Controls**, dans la fenêtre de démarrage, ouvre maintenant une page : cliquez sur un champ, puis appuyez sur la touche, le bouton de la souris ou celui de la manette que vous voulez y mettre, même pendant que le jeu tourne. [Détails en anglais](controls.md#changing-them)
- **Les menus à la souris.** Pointez pour choisir et cliquez pour valider, partout dans le jeu. Le clic droit revient en arrière, et les noms se tapent au clavier. **Échap** met la partie en pause et, dans les menus, revient en arrière. Cette touche ne quitte le jeu que depuis le titre et le menu principal.
- **Plus rapide que la console.** 60 images par seconde aussi à trois ou quatre joueurs, et environ trois secondes des menus à l’arène au lieu de neuf ou plus.

## Jouer à deux en réseau

Tous les joueurs doivent avoir la même version et le même des deux jeux. La v0.7.0 ne joue qu’avec la v0.7.0. À trois ou quatre, réglez **PLAYERS** dans **Host Game**, puis sélectionnez **MULTI PLAYER GAMES** une fois tout le monde connecté. Les [essais en écran partagé](online.md#in-game-online-menu) ont eu lieu sur une même machine. Le jeu entre deux PC reste à confirmer.

Le jeu donne au joueur 1 (l’hôte) l’adresse à communiquer en privé aux autres. Si vous jouez par Internet, son routeur doit les laisser entrer. Le jeu peut le lui demander.

1. Dans le menu principal, les deux joueurs choisissent [**Online**](screenshots/online-main.png), juste sous **Multi Player Games**.
2. **Le joueur 1** choisit [**Host Game**](screenshots/online-host.png), laisse les réglages tels quels, puis valide avec **Host Game**. Le jeu redémarre et affiche [une page d’attente](screenshots/online-waiting.png) jusqu’à la connexion du joueur 2.
3. **Le joueur 1** envoie l’adresse au joueur 2. Sur le même réseau, c’est celle du haut. Pour jouer par Internet, choisissez **Ask the router** : le routeur laisse entrer les autres tant que vous jouez. **Copy the address** copie ensuite l’adresse à envoyer. Si le routeur refuse, activez **UPnP** dans ses réglages ou redirigez vous-même le port UDP `7845` vers votre PC. [Plus de détails en anglais](online.md#connecting-over-the-internet)
4. **Le joueur 2** choisit [**Join Game**](screenshots/online-join.png), colle l’adresse avec **Ctrl+V** ou la saisit, puis valide avec **Join Game**.

**Rollback** est activé d’office pour les deux joueurs. Le jeu continue sans attendre l’autre PC et se corrige quand l’autre joueur fait quelque chose d’inattendu. Si l’image hésite avec un joueur éloigné, l’hôte peut passer **Input Delay** à 3 ou 4.

Utilisez la souris, ou naviguez avec les flèches et validez avec **Entrée**. À la manette, **A** active la saisie. Choisissez le chiffre avec gauche ou droite, puis modifiez-le avec haut ou bas. **A** valide, **B** annule.

En ligne, la VMU est désactivée. L’hôte choisit **Yes** pour continuer **sans sauvegarder** (gauche, puis `J` ou **A**), puis **2 PLAYER GAMES → Battle Versus** et l’arène. Chacun choisit son pilote et voit sa propre vue sur tout l’écran.

### Autre méthode en ligne de commande

Fermez le jeu. Ouvrez son dossier avec **Game folder** dans **OpenDemolition-Setup**, puis PowerShell ou un terminal dans ce dossier. L’hôte lance sa commande et attend. Le joueur 2 remplace `192.168.1.23` par l’IPv4 de l’hôte en conservant `:7845` dans la [commande de connexion](online.md).

| Système | Héberger | Rejoindre |
| --- | --- | --- |
| Windows PowerShell | `.\OpenDemolition.exe --host 7845 --input-delay 2 --rollback 8` | `.\OpenDemolition.exe --join 192.168.1.23:7845 --rollback 8` |
| Linux, macOS | `./OpenDemolition --host 7845 --input-delay 2 --rollback 8` | `./OpenDemolition --join 192.168.1.23:7845 --rollback 8` |

Une fois connectés, suivez les mêmes étapes pour lancer la partie.

## Commandes et mises à jour

Utilisez les flèches pour conduire, le clic gauche pour le laser et le clic droit pour l’arme ramassée. Pour les changer, choisissez **Controls** dans **OpenDemolition-Setup**. Le dossier du jeu contient vos [commandes](controls.md) dans `controls.txt` et vos sauvegardes VMU dans `saves/`.

Hors ligne, **F5** enregistre la partie au prochain point compatible et **F9** recharge `states/quick-native.state`. Pour garder votre progression lors d’une mise à jour, sauvegardez sur la VMU depuis le menu du jeu.

Pour les prochaines [mises à jour](play.md#updates), sauvegardez, quittez le jeu et décompressez la nouvelle version par-dessus l’ancien dossier. Vos sauvegardes, vos commandes et vos réglages restent, car ils ne sont pas dans le téléchargement.

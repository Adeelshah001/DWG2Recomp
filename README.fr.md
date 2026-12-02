> [!NOTE]
> **Transparence sur l'utilisation de l'IA :** ce projet de recompilation a été développé entièrement à l'aide de l'IA.

<p align="center">
  <img src="assets/logo.png" alt="Dynasty Warriors: Gundam 2" width="700">
</p>
<p align="center"><a href="README.md">English</a> · <strong>Français</strong> · <a href="README.de.md">Deutsch</a> · <a href="README.it.md">Italiano</a> · <a href="README.es.md">Español</a> · <a href="README.ja.md">日本語</a></p>
<p align="center">Une recompilation de Dynasty Warriors: Gundam 2 pour PC Windows.</p>
<p align="center"><a href="https://github.com/Adeelshah001/DWG2Recomp/releases/latest"><strong>Télécharger la dernière version</strong></a></p>
<p align="center"><a href="https://ko-fi.com/adeelshah"><img src="kofi-banner.png" alt="Me soutenir sur Ko-fi" width="300"></a></p>

## Fonctionnalités

- **Menu Recomp :** s'ouvre avec L2, LT, le pavé tactile de la manette PS5 ou F1. Mettez le jeu en pause, reprenez la partie ou confirmez le redémarrage ou la sortie du jeu depuis le menu superposé.
- **Options graphiques :** changement de résolution à la volée (720p, 1440p et 2160p), curseur de champ de vision jusqu'à +100 %, VSync et compteur de FPS. L'affichage au-delà de 60 FPS est expérimental.
- **Contrôles personnalisés :** réaffectation des commandes et affichage d'icônes de boutons pour huit types de périphériques au maximum (PS3, PS4, PS5, Xbox 360, Xbox One, Xbox Series, Switch, clavier).
- **Mode Turbo :** option Turbo (+10 %) ajoutée dans la rubrique **Performance** du menu Recomp. Elle augmente la vitesse des combats de 10 % tout en conservant la vitesse normale du son, des menus, des vidéos (FMV) et des cinématiques déclenchées sous certaines conditions. Remarque : ce mode est très expérimental et n'a pas encore fait l'objet de tests approfondis sur l'ensemble des missions, des cinématiques et des chronomètres.
- **Langues :** anglais, français, allemand, italien et espagnol. Changez la langue dans le menu Recomp. Après confirmation, le message **Redémarrage requis** s'affiche, puis le jeu redémarre directement dans la langue choisie.
- **Choix de la langue des voix :** [image ISO japonaise requise] Placez l'image ISO japonaise dans le dossier `game`. Vous pourrez alors sélectionner les voix japonaises (redémarrage requis). Les vidéos (FMV) japonaises sont également disponibles via un téléchargement supplémentaire directement depuis le menu Recomp.

## Aperçu des fonctionnalités

<table>
  <tr>
    <th width="50%">Quitter le jeu depuis l'écran-titre</th>
    <th width="50%">Menu Recomp</th>
  </tr>
  <tr>
    <td width="50%"><img src="assets/features/quit-game.png" alt="Confirmation de sortie du jeu" width="100%"></td>
    <td width="50%"><img src="assets/features/graphics-options.png" alt="Paramètres graphiques en jeu" width="100%"></td>
  </tr>
  <tr>
    <th colspan="2">Champ de vision : de la valeur par défaut à +100 % (+50 % affiché)</th>
  </tr>
  <tr>
    <td colspan="2"><img src="assets/features/fov.gif" alt="Démonstration du curseur de champ de vision" width="100%"></td>
  </tr>
</table>

## Configuration requise

- Windows 10 ou 11, 64 bits.
- Un processeur x86-64-v3 et un GPU compatible DirectX 12.
- Votre propre **image ISO originale de la version américaine pour Xbox 360** de Dynasty Warriors: Gundam 2, obtenue légalement. Les images d'autres régions et les images modifiées ne sont pas prises en charge par cette version.
- Un dossier local accessible en écriture, avec suffisamment d'espace pour les données importées du jeu et les fichiers temporaires d'installation.

Aucun fichier du jeu n'est inclus. Il n'est pas nécessaire d'installer séparément des outils de développement ou un SDK. La configuration matérielle minimale reste à déterminer par des tests de performances.

## Démarrage rapide

1. Téléchargez **DWG2Recomp.zip** depuis la [dernière version](https://github.com/Adeelshah001/DWG2Recomp/releases/latest).
2. Extrayez l'intégralité du ZIP dans un dossier accessible en écriture. Conservez tous les fichiers ensemble.
3. Vous pouvez placer votre ISO Xbox 360 USA compatible dans le dossier **game**, puis lancer **DWG2R.exe**. Si aucune ISO compatible n'y est trouvée, l'installation vous demandera de la sélectionner.
4. Attendez la fin de l'importation et de la préparation initiales. Les lancements suivants réutilisent le jeu préparé.
5. Appuyez sur **L2**, **LT** ou **F1** pour ouvrir le menu Recomp.

Sauvegardez via les menus du jeu avant de quitter ou de redémarrer. Les sauvegardes et paramètres restent dans votre installation locale. À partir de la v0.8.2, utilisez **Menu Recomp > Rechercher des mises à jour**. Les versions antérieures utilisent **Help > Check for Updates**. Sauvegardez votre progression avant d'accepter la fermeture et l'installation. Les mises à jour compatibles conservent l'exécutable préparé ou réutilisent les éléments compilés en cache. Les changements de compilateur ou d'interfaces partagées peuvent nécessiter une préparation plus complète.

## Compilation à partir du code source

Le lanceur, la couche hôte, les scripts et les correctifs du SDK sont tous disponibles ici. **Aucun contenu du jeu n'est inclus ni nécessaire dans une copie de travail du dépôt** : l'exécutable du jeu est généré sur la machine qui dispose d'une ISO compatible.

- [BUILDING.md](BUILDING.md) - chaîne d'outils, version imposée du SDK ReXGlue et trois modes de compilation (lanceur seul, environnement d'exécution local, paquet destiné aux joueurs).
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) - fonctionnement conjoint de la recompilation, du cache de préparation et du système de mise à jour.
- [AGENTS.md](AGENTS.md) - les mêmes informations organisées pour les assistants de programmation IA.

Conservez votre ISO USA obtenue légalement hors de Git. N'ajoutez pas au dépôt les données du jeu, le code généré du jeu, les objets compilés, les caches, les sauvegardes ou les journaux.

## Fork, compilation et publication de vos propres mises à jour

1. **Créer un fork et le cloner.** Sélectionnez **Fork** sur GitHub et clonez votre fork. Partez de `main` pour le code actuel ou d'un tag de version pour une version précise.
2. **Compiler et tester.** Suivez [BUILDING.md](BUILDING.md). Le lanceur se compile sous Windows sans SDK ni fichiers du jeu. Pour les modifications du code natif, utilisez la version imposée du SDK ReXGlue, la chaîne d'outils documentée et votre propre copie compatible Xbox 360 USA. Testez dans une installation séparée avec une copie d'une sauvegarde du jeu.
3. **Diriger le système de mise à jour vers votre fork.** Dans [launcher/UpdateService.cs](launcher/UpdateService.cs), définissez `UpdateService.Repository` sur `your-account/your-fork`, mettez à jour la version du lanceur pour votre publication et recompilez. Fournissez d'abord ce lanceur configuré aux testeurs afin que **Rechercher des mises à jour** consulte les versions de votre fork.
4. **Créer le paquet et publier.** Suivez [la procédure de compilation du paquet destiné aux joueurs](BUILDING.md#path-3--player-package) pour assembler les fichiers de préparation portables. Utilisez le ZIP de la version du projet d'origine comme référence pour la structure et le manifeste de mise à jour. Le processus complet de création des paquets de publication est actuellement réservé aux responsables du projet ; assembler la capsule seule ne produit donc pas un ZIP utilisable par le système de mise à jour. Publiez une version GitHub sur votre fork avec un tag plus récent que la version du fork installée et joignez exactement un fichier ZIP complet destiné aux joueurs nommé `DWG2Recomp.zip` ou `DWG2Recomp-<version>-player.zip`. Pour utiliser le canal de mise à jour par défaut, ne cochez pas l'option de préversion GitHub. Incluez le code source correspondant du projet et les mentions de licence, sans inclure les fichiers du jeu ni le code généré du jeu. Testez **Rechercher des mises à jour** depuis une ancienne version de votre fork avant de la partager.

## Contribuer

Les signalements de bugs, corrections et nouvelles fonctionnalités sont les bienvenus ; lisez d'abord [CONTRIBUTING.md](CONTRIBUTING.md). En bref : n'incluez aucun contenu du jeu dans le dépôt, préservez le fonctionnement des sauvegardes et paramètres existants des joueurs et indiquez clairement ce que vous avez testé sur du matériel réel.

## Licence

Le code source propre à ce projet (couche hôte, lanceur, scripts et correctifs du SDK) est distribué sous la licence **GNU General Public License v3.0** ; voir [LICENSE](LICENSE). C'est la même licence que celle des autres projets de recompilation Xbox 360 sur lesquels repose ce travail.

Réalisé avec [ReXGlue](https://github.com/rexglue/rexglue-sdk), qui repose sur [Xenia](https://github.com/xenia-project/xenia). Les composants tiers fournis conservent leurs propres licences (BSD-3-Clause, MIT et autres) ; voir les [mentions de licence](THIRD_PARTY_LICENSE.txt). Ces mentions sont obligatoires et s'appliquent à toute version que vous distribuez.

Il s'agit d'un projet de fans non officiel. Le jeu original, le logo et les marques appartiennent à leurs ayants droit respectifs. Ce projet n'accorde aucun droit sur le contenu original du jeu et ne distribue ici ni code, ni ressources, ni exécutables du jeu.

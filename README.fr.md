# Time Remainder

[English](README.md) · [Русский](README.ru.md) · [Deutsch](README.de.md) · **Français** · [Español](README.es.md) · [简体中文](README.zh-CN.md) · [日本語](README.ja.md)

Une petite application de minuteurs pour Windows. À l'heure prévue, un minuteur peut jouer un son, exécuter une commande, afficher une notification ou ouvrir une fenêtre qui attend votre réponse.

L'interface repose sur [chrome_gui](https://github.com/L0LC0D3/chrome_gui). Le programme tient dans un seul fichier, `TimeRemainder.exe`, sans rien à installer.

## Premier démarrage

Au premier lancement (tant qu'il n'existe pas de fichier de données), le programme demande la langue puis présente les écrans principaux. La visite se termine par un minuteur d'essai de 10 secondes, au choix. **Passer** ou Échap la quitte à tout moment, et **Réglages → Revoir la présentation** la relance.

## Utilisation

1. Appuyez sur **Nouveau minuteur**.
2. Choisissez dans **Quand** : après un délai, à une date, chaque jour, certains jours ou en boucle.
3. Choisissez les actions, puis appuyez sur **Enregistrer et démarrer**.

L'interrupteur d'une carte arrête ou relance le minuteur. Cliquez sur la carte pour le modifier ou le supprimer. **Plus d'options** regroupe le volume, les répétitions, le message, le mode d'exécution de la commande et le dossier de travail.

Après la fermeture de la fenêtre, le programme reste dans la zone de notification et les minuteurs continuent. Pour quitter, choisissez **Quitter** dans le menu de l'icône.

| Touche | Action |
| --- | --- |
| Ctrl+N | Nouveau minuteur |
| Ctrl+S | Enregistrer |
| F5 | Tester le minuteur en cours de modification |
| Échap | Arrêter le son, ou revenir en arrière |

## À savoir

- Les minuteurs ne sortent pas l'ordinateur de veille. Un minuteur manqué s'exécute dès que le programme le constate, sauf si **Rattraper si manqué** est désactivé (au-delà de 90 secondes de retard, il est considéré comme manqué).
- Sons : quatre sonneries intégrées, ou votre propre fichier WAV, MP3, WMA, AAC, FLAC ou MIDI. Voir plus bas ce qui se passe en cas de panne du son.
- Les commandes s'exécutent avec vos droits, via l'invite de commandes, PowerShell ou directement.
- 150 minuteurs au maximum.

## Si le son ne fonctionne pas

Le programme essaie plusieurs méthodes l'une après l'autre :

1. Le fichier est lu par Media Foundation, ou comme simple WAV, puis envoyé à la sortie classique de Windows (waveOut) ou directement au moteur audio (WASAPI).
2. En cas d'échec, l'ancienne interface multimédia de Windows (MCI) joue le fichier. Elle dispose de cinq secondes pour répondre, pour qu'un pilote bloqué ne fige pas les minuteurs.
3. Si le fichier ne peut pas du tout être lu, une alarme intégrée le remplace.
4. Si rien ne peut être joué, le son d'avertissement de Windows est demandé, une notification s'affiche et le bouton de la barre des tâches clignote. Un minuteur réglé pour sonner jusqu'à l'arrêt ouvre une fenêtre.

Le son commence environ trois quarts de seconde après le déclenchement : une amorce inaudible laisse aux sorties en veille, comme un casque Bluetooth, le temps de se réveiller, pour que le début ne soit pas coupé. La lecture par MCI n'a pas d'amorce.

L'**Historique** indique la méthode utilisée et ce qui a échoué. Au plus les cinq premières minutes d'un fichier sont chargées en mémoire ; les fichiers plus longs sont lus par MCI.

## Données

Les réglages et les minuteurs sont enregistrés dans `time_remainder.ini`, à côté du programme, et le journal dans `time_remainder.log`. Si ce dossier n'est pas accessible en écriture, ils vont dans `%APPDATA%\TimeRemainder`. Ce fichier contient des commandes qui seront exécutées : conservez-le là où vous seul pouvez écrire.

Ligne de commande : `--data <dossier>` utilise un autre dossier de données, et `--minimized` démarre dans la zone de notification.

## Langues

L'anglais, le russe, l'allemand, le français, l'espagnol, le chinois simplifié et le japonais sont intégrés. La langue se choisit au premier démarrage et se change à tout moment dans la liste **Réglages → Langue**, immédiatement et sans redémarrage. Les traductions n'ont pas été relues par des locuteurs natifs.

Pour ajouter une langue ou modifier un texte, placez à côté du programme un fichier UTF-8 tel que `lang\uk.lang`, puis redémarrez :

```
_name = Українська
_locale = uk-UA
cmd_new_timer = Новий таймер
```

Les clés sont la première colonne de [src/core/strings.inc](src/core/strings.inc). Ce qui manque s'affiche en anglais. Conservez `{0}` et `{1}` là où le texte anglais les contient.

## Compilation

Nécessite Visual Studio avec C++ (compilé avec Visual Studio 2026) et CMake.

```powershell
./build.ps1
```

Le script compile le programme, lance les tests et place le résultat dans `dist\`.

## Organisation

| Chemin | Contenu |
| --- | --- |
| `src/core` | Planification, stockage, langues, commandes, son |
| `src/ui` | Les écrans et la visite du premier démarrage |
| `tests` | Tests de `src/core` |
| `third_party/chrome_gui` | chrome_gui (MIT), avec un correctif noté dans `VENDORED.txt` |

## Licence

MIT, voir [LICENSE](LICENSE). chrome_gui, dans `third_party/chrome_gui`, est aussi sous licence MIT et conserve [sa propre licence](third_party/chrome_gui/LICENSE).

# KeyBacklight Sync

Français | [English](README.en.md)

Rétroéclairage du clavier synchronisé sur la luminosité de l'écran interne,
minuteur d'extinction sur inactivité et icône de zone de notification, pour
Lenovo IdeaPad sous Windows 11. Développé et testé sur un IdeaPad Pro 5 16APH8
(83AR) : le pilotage du rétroéclairage a été validé **uniquement sur le
clavier interne de ce modèle** (les claviers externes, USB ou Bluetooth, ne
sont pas pilotés par `EnergyDrv`).

## Fonctionnalités

- **Suivi écran → clavier** : lit la luminosité de l'écran interne et applique
  au clavier l'un des 3 niveaux matériels (Éteint, Niveau 1, Niveau 2) selon
  3 plages configurables. Par défaut : ≤ 25 % → éteint, 25–60 % → niveau 1,
  > 60 % → niveau 2.
- **Interface graphique native Win32/GDI+** reprenant les principes de
  SoundIconHider : thème `Auto` / `Clair` / `Sombre` avec couleur
  d'accentuation Windows, adaptation aux DPI par moniteur, mémorisation de la
  position, réglages par utilisateur dans `HKCU`, aucun droit administrateur.
  La fenêtre est redimensionnable et affiche une barre de défilement verticale
  quand l'écran est plus bas que sa hauteur par défaut (694 DIP).
- **Réglage direct de la luminosité de l'écran interne** (− / + par pas de 5 %)
  et **choix manuel du rétroéclairage clavier** (utilisé quand le suivi est
  désactivé).
- **Minuteur d'extinction** : éteint le clavier après un délai configurable
  sans frappe (5 à 600 s, pas de 5 s) et le rallume à la première touche.
  Option **« La souris compte comme activité »** (activée par défaut) : les
  mouvements de souris, clics et molette remettent aussi le compteur à zéro et
  rallument le clavier.
- **Gestion suspendue quand l'écran interne est fermé** : le pilotage du
  rétroéclairage du clavier n'est actif que capot ouvert. À la fermeture, la
  gestion s'arrête (hooks clavier/souris retirés, aucun ordre envoyé au
  clavier) ; à la réouverture, le niveau correspondant aux réglages courants
  est appliqué à nouveau. L'état du capot est indiqué dans l'interface (carte
  État : `Capot` / `Clavier : Suspendu`, sous-titre du suivi) et par
  `KeyBacklightSyncCli.exe status`.
- **Icône de zone de notification** : clic gauche = ouvrir la fenêtre ; clic
  droit = menu (Ouvrir, Suivi écran → clavier, Minuteur d'extinction,
  Luminosité de l'écran 25/50/75/100 %, Rétroéclairage du clavier
  Éteint/Niveau 1/Niveau 2, Quitter). Fermer la fenêtre (X) laisse
  l'application dans la zone de notification.
- **Démarrage avec Windows** (`HKCU\...\Run` avec `--tray`), instance unique
  (une deuxième exécution rouvre la fenêtre existante).
- **Multilingue français / anglais** : segment `Auto` / `FR` / `EN` dans la
  carte **Langue** (`Language` dans HKCU), commande
  `KeyBacklightSyncCli.exe language auto|fr|en`, clé `Language` incluse dans
  l'export/import. `Auto` suit la langue d'affichage de Windows. Le changement
  est appliqué à chaud à la fenêtre, à l'icône de notification, aux dialogues
  d'export/import et à la sortie de la CLI.
- **Tout est accessible en ligne de commande** via `KeyBacklightSyncCli.exe`
  (console) : état, ouverture/fermeture, activation, seuils, plages, niveaux,
  luminosité écran, thème, langue, démarrage avec Windows, export/import,
  auto-contrôle.
- **Export / import des paramètres** dans un fichier texte `.ini` (boutons
  « Exporter… » / « Importer… » dans la carte **Paramètres** de l'interface, ou
  commandes `export` / `import` de la CLI). L'import affiche d'abord un aperçu
  (valeur actuelle → nouvelle valeur) et permet de choisir les paramètres à
  importer avant validation.
- **Interface en deux pages** : la page **Réglages principaux** (suivi écran →
  clavier, minuteur, clavier manuel, démarrage avec Windows, état) est affichée
  par défaut ; la page **Réglages secondaires** regroupe thème, langue,
  paramètres, diagnostic, réinitialisation et À propos.
- **Numéro de version et page À propos** : version affichée dans le titre de la
  fenêtre, la carte **À propos**, le panneau modal **À propos de KeyBacklight
  Sync** (nom, version, description, licence GPL-3.0-or-later, copyright, lien
  cliquable vers le dépôt et vers la release si une version plus récente est
  disponible, remerciements, statut de mise à jour, boutons **Vérifier les
  mises à jour** et **Fermer**, menu tray, `KeyBacklightSyncCli.exe about`),
  `version`/`--version` et `status` en CLI. Même présentation et mêmes boutons
  dans TraySlim et WindowShadowTuner. Panneau utilisable au clavier :
  Tab/Maj+Tab entre les liens et boutons, Entrée/Espace pour activer, Échap
  pour fermer, anneau de focus visible (focus initial sur **Fermer**).
- **Réinitialisation** : bouton **Réinitialiser…** (confirmation) et commande
  `reset [--yes|-y]` pour rétablir les valeurs par défaut, y compris le
  démarrage avec Windows et la position mémorisée de la fenêtre.
- **Diagnostic** : carte **Diagnostic** (mode WMI événements/repli 1 s/
  indisponible, EnergyDrv, dernière erreur) et lignes dédiées dans `status`
  (disponibilité WMI, EnergyDrv, dernière erreur WMI, écriture HKCU ou hook
  clavier).
- **Vérification opt-in des mises à jour** : bouton dans la page À propos ou
  commande `update-check` (API GitHub Releases via WinHTTP, aucun appel
  automatique en arrière-plan) ; si une version plus récente est trouvée, la
  CLI affiche le lien vers la release et le panneau À propos propose ce lien
  cliquable.

## Utilisation

```powershell
cd bin

.\KeyBacklightSync.exe              # interface graphique + icône de notification
.\KeyBacklightSync.exe --tray       # démarre directement en zone de notification
.\KeyBacklightSync.exe --selfcheck  # auto-contrôle (logique + sonde matérielle en lecture seule)
```

Choisir un niveau dans « Rétroéclairage du clavier » du menu tray bascule en
mode manuel (`SyncEnabled=0`) ; cocher « Suivi écran → clavier » réactive le
suivi. Dans la carte **Paramètres** de la fenêtre, **Exporter…** ouvre la
boîte de dialogue d'enregistrement (`*.ini`) ; **Importer…** choisit le fichier
puis affiche une fenêtre listant chaque paramètre présent avec sa valeur
actuelle et sa nouvelle valeur (`actuel → nouveau`), des cases à cocher (toutes
cochées par défaut, bouton **Tout cocher / Tout décocher**) et les boutons
**Importer la sélection** / **Annuler**. Seuls les paramètres cochés sont
appliqués. La fenêtre d'aperçu, le message de confirmation et les erreurs
d'export/import sont dessinés avec le thème courant (sombre ou clair) et la
couleur d'accentuation, comme la fenêtre principale ; la hauteur de la fenêtre
s'adapte au nombre de paramètres présents, et cocher aucune case affiche un
avertissement intégré à la fenêtre.

### Ligne de commande (`KeyBacklightSyncCli.exe`)

```powershell
cd bin

.\KeyBacklightSyncCli.exe status
.\KeyBacklightSyncCli.exe start                     # démarre en zone de notification
.\KeyBacklightSyncCli.exe open                      # ouvre la fenêtre (ou démarre l'application)
.\KeyBacklightSyncCli.exe quit

.\KeyBacklightSyncCli.exe sync on|off               # suivi écran → clavier
.\KeyBacklightSyncCli.exe mouse on|off              # la souris compte comme activité
.\KeyBacklightSyncCli.exe timer on|off              # minuteur d'extinction
.\KeyBacklightSyncCli.exe delay 15                  # délai d'inactivité (5 à 600 s, pas de 5)
.\KeyBacklightSyncCli.exe threshold low 30          # seuil bas ou haut (0 à 100 %, pas de 5)
.\KeyBacklightSyncCli.exe threshold high 60
.\KeyBacklightSyncCli.exe map low|mid|high 0|1|2    # niveau clavier de chaque plage
.\KeyBacklightSyncCli.exe level 2                   # niveau manuel (désactive le suivi, comme le menu tray)
.\KeyBacklightSyncCli.exe brightness                # lit la luminosité de l'écran interne
.\KeyBacklightSyncCli.exe brightness 45             # règle en valeur absolue (0 à 100)
.\KeyBacklightSyncCli.exe brightness +5             # ou en relatif (+N / -N)
.\KeyBacklightSyncCli.exe theme auto|light|dark     # thème de l'interface
.\KeyBacklightSyncCli.exe language auto|fr|en       # langue (auto = langue de Windows)
.\KeyBacklightSyncCli.exe autostart on|off          # démarrage avec Windows
.\KeyBacklightSyncCli.exe export C:\chemin\KeyBacklightSync.ini
.\KeyBacklightSyncCli.exe import C:\chemin\KeyBacklightSync.ini --dry-run   # aperçu seul
.\KeyBacklightSyncCli.exe import C:\chemin\KeyBacklightSync.ini             # aperçu, choix, confirmation
.\KeyBacklightSyncCli.exe import C:\chemin\KeyBacklightSync.ini --all --yes
.\KeyBacklightSyncCli.exe import C:\chemin\KeyBacklightSync.ini --only TimerSeconds,ThreshHigh --yes
.\KeyBacklightSyncCli.exe version                   # numéro de version
.\KeyBacklightSyncCli.exe about                     # informations sur l'application
.\KeyBacklightSyncCli.exe reset --yes               # rétablit les valeurs par défaut
.\KeyBacklightSyncCli.exe update-check              # vérifie les mises à jour (opt-in)
.\KeyBacklightSyncCli.exe selfcheck
.\KeyBacklightSyncCli.exe help
```

`import` affiche toujours l'aperçu numéroté (`[n] libellé (Clé) : actuel →
nouveau`), puis :
- en interactif : demande `a` (tout), `q` (annuler) ou des numéros séparés
  par des espaces/virgules, réaffiche les paramètres retenus, puis demande
  confirmation `[o/N]` ;
- avec `--only Clé1,Clé2` (ou plusieurs arguments après `--only`) : ne retient
  que ces clés, puis demande confirmation sauf si `--yes` ;
- avec `--all` : sélectionne tout, puis demande confirmation sauf si `--yes` ;
- avec `--yes` / `-y` seul : importe tout sans confirmation ;
- avec `--dry-run` / `--preview` : valide aussi `--only` / `--all`, affiche
  l'aperçu (et les paramètres retenus s'ils sont précisés) puis s'arrête sans
  rien écrire.

- Si `KeyBacklightSync.exe` tourne, chaque réglage est appliqué à chaud dans
  l'instance résidente (interface, icône de notification et matériel mis à
  jour immédiatement).
- S'il ne tourne pas, la CLI enregistre le réglage dans `HKCU` et applique
  immédiatement le niveau clavier correspondant (ou la luminosité écran) ; le
  suivi continu et le minuteur ne s'activent qu'au démarrage de l'application
  (`start`, `open` ou démarrage avec Windows).
- Codes de retour : `0` succès, `1` erreur (commande/argument invalide,
  matériel indisponible, écriture impossible). Sortie UTF-8 / Unicode.

## Fonctionnement

- **Luminosité écran** : WMI `root\wmi`. Le processus s'abonne aux événements
  `__InstanceModificationEvent WITHIN 1 WHERE TargetInstance ISA
  'WmiMonitorBrightness'` : le service WMI surveille et ne réveille
  l'application que lorsque la valeur change (simple resynchronisation toutes
  les 5 min, repli en interrogation toutes les 1 s si l'abonnement échoue,
  nouvel essai d'abonnement toutes les 60 s). Réglage via
  `WmiMonitorBrightnessMethods.WmiSetBrightness`, différé par
  message posté (un appel COM sortant est interdit pendant un appel Windows
  d'entrée/synchronisation).
- **Rétroéclairage clavier** : interface `\\.\EnergyDrv` du pilote Lenovo ACPI
  Virtual Power Controller (`ACPIVPC`), IOCTL `0x83102144`, valeurs `0x00033`
  (éteint), `0x10033` (niveau 1), `0x20033` (niveau 2), d'après la
  rétro-ingénierie de gonwan (`ideapad-keyboard-backlight`). Sonde lecture
  seule : capability `0x01` / statut `0x32`. Le mode EC « auto » (`0x30033`)
  n'est pas exposé : il dépend d'un capteur de lumière ambiante absent de ce
  modèle (ToF seulement).
- **Minuteur** : hook clavier global `WH_KEYBOARD_LL` (uniquement quand le
  minuteur est actif) et entrée brute souris `RegisterRawInputDevices`
  (`RIDEV_INPUTSINK`, messages `WM_INPUT`, sans hook souris global ; uniquement
  si le minuteur et `MouseActivity` sont actifs). Un timer unique à échéance
  dynamique (`SetTimer` reprogrammé) ne réveille le thread que pour la fin du
  délai d'inactivité, le contrôle de secours du thème (60 s, seulement quand la
  fenêtre a été créée ; en tray, le thème est relu à la réouverture) ou la
  resynchronisation WMI (5 min) — aucun tick périodique. Toute action dans
  l'interface ou le menu tray remet aussi le compteur à zéro et rallume le
  clavier. Si le hook clavier ne peut pas être installé, l'extinction
  automatique par le minuteur est suspendue (pour ne pas laisser le clavier
  éteint sans moyen de le rallumer), l'interface l'indique et l'installation
  est retentée toutes les 5 s ; l'enregistrement de l'entrée brute souris est
  également retenté s'il échoue.
- **Création paresseuse de l'interface** : en démarrage `--tray`, la fenêtre
  cachée ne crée ni polices ni les 36 contrôles enfant ; ils ne sont
  construits qu'à la première ouverture de la fenêtre (`EnsureGuiCreated`),
  puis détruits à la fermeture vers le tray (`DestroyGui`). Fenêtre cachée,
  `Refresh` ne met à jour que l’infobulle ; les noms accessibles et le titre ne
  sont reconstruits que lorsque la langue ou les interrupteurs changent.
- **Capot / écran interne** : notification d'alimentation
  `GUID_LIDSWITCH_STATE_CHANGE` (`RegisterPowerSettingNotification`, message
  `WM_POWERBROADCAST` `PBT_POWERSETTINGCHANGE`, donnée `0` = fermé, `1` =
  ouvert). L'état initial est lu par une fenêtre sonde temporaire
  (`QueryLidState`, attente maximale 200 ms) : Windows envoie immédiatement
  l'état courant à l'enregistrement. Capot fermé ou état inconnu :
  `ApplyKbdLevel`, `EngineTick` et les applications directes de la CLI ne
  touchent pas au clavier, le minuteur d'inactivité n'est plus programmé et les
  hooks ne sont pas installés. Si l'abonnement échoue ou si l'état est
  inconnu, `OnTimer` réinterroge le capot toutes les 5 s. À l'ouverture, le
  compteur d'inactivité repart de zéro et le niveau désiré est réappliqué.
  `KeyBacklightSyncCli.exe status` affiche `Capot (écran interne) : ouvert`,
  `fermé — gestion du clavier suspendue` ou `état inconnu`.
- **Réglages** : `HKCU\Software\KeyBacklightSync` — `SyncEnabled`, `ThreshLow`,
  `ThreshHigh`, `LevelLow`, `LevelMid`, `LevelHigh`, `TimerEnabled`,
  `TimerSeconds`, `MouseActivity`, `ManualLevel`, `GuiTheme` (0 auto, 1 clair,
  2 sombre), `Language` (0 auto, 1 français, 2 anglais), `GuiX`, `GuiY`.
  Les modifications GUI/CLI sont sérialisées par le mutex nommé
  `Local\KeyBacklightSyncConfig` ; l'interface n'applique un réglage que si son
  écriture dans `HKCU` a réussi (sinon message d'erreur et rechargement de la
  configuration réellement enregistrée).
- **Langue** : `Language` dans HKCU — `0` auto (langue d'affichage Windows :
  français si `PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_FRENCH`, sinon
  anglais), `1` français, `2` anglais. Tous les textes visibles (fenêtre,
  tray, dialogues thémés d'export/import, erreurs, aide et sortie de la CLI,
  `--selfcheck`) sont choisis par paires `T(fr, en)`. Le changement est
  appliqué à chaud par `ReloadFromRegistry` + `Refresh` (titre, noms
  accessibles des contrôles, infobulle, repeint) ; `KeyBacklightSyncCli.exe`
  relit `Language` à chaque exécution.
- **Export / import** : fichier texte ASCII/UTF-8 `clé=valeur` avec section
  `[KeyBacklightSync]` : `SyncEnabled`, `LevelLow`, `LevelMid`, `LevelHigh`,
  `ThreshLow`, `ThreshHigh`, `TimerEnabled`, `TimerSeconds`, `MouseActivity`,
  `ManualLevel`, `GuiTheme`, `Language`. `ParseImportFile` lit et valide tout le fichier
  sans écrire et prépare l'aperçu (valeurs actuelles et nouvelles valeurs
  effectives après normalisation) ; `ApplyImportSelection` n'écrit que les
  paramètres cochés/choisis, valide via la normalisation puis passe par le
  même rechargement à chaud que la CLI (ou applique directement le niveau
  clavier si l'application n'est pas lancée). Les deux seuils forment une paire
  liée : dès que l'un figure dans le fichier, les deux sont présentés et
  appliqués ensemble (la normalisation peut ajuster l'autre). L'export est
  atomique (fichier `.tmp` voisin puis remplacement). Les clés inconnues sont
  ignorées, une valeur invalide annule tout l'import. Le démarrage avec Windows (`Run`)
  n'est pas exporté. L'interface utilise deux fenêtres modales dessinées en
  GDI+ avec `g.theme` (mode sombre/clair + accent) et le titre sombre DWM :
  la fenêtre d'aperçu (`KeyBacklightSyncImportWindow`, cases et boutons
  owner-draw, `IDC_IMPORT_TOGGLE` / `IDC_IMPORT_ROW_BASE` dans
  `src\Resource.h`) et une fenêtre de message générique
  (`KeyBacklightSyncMessageWindow`) pour les confirmations et erreurs
  d'export/import.
- **Ligne de commande** : `KeyBacklightSyncCli.exe` (même source compilée en
  sous-système console ; COM/WMI n'est initialisé que par les commandes qui en
  ont besoin) écrit les réglages dans `HKCU` puis envoie
  `kMsgReload` (`SendMessageTimeout`, 3 s) à la fenêtre résidente de
  `KeyBacklightSync.exe` qui recharge la configuration et l'applique à chaud
  (même chemin que l'interface : hooks, matériel, tray, thème) ; si elle ne
  répond pas, la CLI affiche un avertissement indiquant que le réglage sera
  pris en compte à son redémarrage. `open`/`quit` envoient
  `kMsgShow`/`kMsgQuit`. Sans instance résidente, la
  CLI lit la luminosité via WMI et applique directement le niveau clavier
  (`\\.\EnergyDrv`) ; `open` relance `KeyBacklightSync.exe`.

## Compilation

```bat
build.cmd
```

Prérequis : Visual Studio 2019 Build Tools (MSVC 14.29 x64, `vcvars64.bat`) ou
version ultérieure (détection automatique par `vswhere`), Windows SDK
10.0.19041 ou ultérieur ; dernière norme C++ stable du compilateur (`/std:c++23`
ou `/std:c++23preview` avec un Visual Studio récent, repli `/std:c++20`). Sorties dans
`bin\` : `KeyBacklightSync.exe` (interface + tray, sous-système Windows) et
`KeyBacklightSyncCli.exe` (ligne de commande, sous-système console). Les binaires
précompilés ne sont pas versionnés dans le dépôt : ils sont publiés dans les
assets des GitHub Releases. Le numéro de version vient des tags Git `vX.Y.Z` :
`tools\version.ps1` génère `build\Version.generated.h` au build (en CI, depuis
la version calculée ; en local, dernier tag avec suffixe `-dev`/`-dirty` si
HEAD n'est pas exactement sur un tag). Aucun fichier de version n'est commité.
Fermer l'application avant de recompiler (l'exécutable en cours est verrouillé).

À chaque push sur `main` touchant `src/`, `build.cmd`, `tests/`, `tools/` ou
`.github/workflows/release.yml`, GitHub Actions
(`.github/workflows/release.yml`) recompile les deux exécutables, exécute
`KeyBacklightSyncCli.exe selfcheck` et les tests CLI/GUI (`tests\smoke-cli.ps1`,
`tests\smoke-gui.ps1`). Si le push modifie `src/` ou `build.cmd`, le workflow
calcule la version patch suivante à partir du dernier tag `vX.Y.Z`, recompile
avec cette version, vérifie que le binaire annonce bien la version du tag, puis
publie automatiquement une release taguée avec les binaires, `SHA256SUMS.txt`
et l’archive portable `KeyBacklightSync-vX.Y.Z-win64.zip`. Un push limité aux
tests, aux outils ou au workflow exécute donc les tests sans publier de
release ; un push qui ne modifie que la documentation ne déclenche rien. Les
pull requests exécutent le build, le selfcheck et les tests CLI/GUI sans
publier de release, avec un jeton en lecture seule. Le workflow peut aussi être
lancé manuellement. `actions/checkout` est épinglé à une version précise (SHA)
et Dependabot propose ses mises à jour chaque semaine.

## Limites connues

- Le clavier n'a que 3 états discrets : la correspondance se fait par seuils.
- Seule la dalle interne est gérée (WMI) ; les écrans externes ne le sont pas.
- Le firmware éteint le clavier après ~15 s sans frappe, sans réglage
  accessible. Le minuteur de l'application éteint et rallume à la frappe ou à
  l'activité souris ; il ne désactive pas cet éteint automatique matériel.
- L'entrée brute souris reçoit un message `WM_INPUT` par événement souris de
  la session quand l'option est active (traitement minimal : un horodatage) ;
  les messages `WM_INPUT` ne sont plus envoyés quand l'option ou le minuteur
  sont désactivés (enregistrement retiré).
- Le suivi de la luminosité par événements WMI dépend du service WMI ; en cas
  d'échec de l'abonnement, le repli automatique interroge WMI toutes les 1 s
  (comportement de la version précédente, non testé en conditions réelles).
- Les mesures de CPU basses sont limitées par le quantum du compteur de temps
  processeur de Windows (~15,6 ms) : « 0 ms sur 45 s » signifie « moins d'un
  quantum sur 45 s ».
- Mémoire en mode tray : tant que la fenêtre n'a jamais été ouverte, les
  contrôles n'existent pas ; après fermeture (X), les contrôles et polices sont
  détruits (`DestroyGui`) et le working set est trimé par
  `SetProcessWorkingSetSize`. Ils sont recréés à la réouverture de la fenêtre ;
  la mémoire privée peut rester réservée par le tas et le processus (plusieurs
  Mo) même lorsque le working set est bas.
- Si le processus est tué brutalement pendant que le minuteur a éteint le
  clavier, le rétroéclairage peut rester éteint : relancer l'application ou
  appuyer sur `Fn + Espace`.
- Multilingue : seuls le français et l'anglais sont disponibles ; le mode
  `Auto` en anglais (Windows d'affichage non français) n'a pas été testé sur un
  Windows réellement anglais (équivalent au mode `EN`). La fenêtre principale
  mesure 694 DIP de haut par défaut (page Réglages principaux ; la page
  Réglages secondaires en fait 472), avec redimensionnement et défilement
  vertical automatique sur les écrans plus bas.
- Le suivi continu et le minuteur d'extinction ne fonctionnent que si
  `KeyBacklightSync.exe` tourne (zone de notification) ; sans instance résidente,
  la CLI enregistre les réglages et applique seulement le niveau clavier ou la
  luminosité immédiats.
- `--selfcheck` (et `KeyBacklightSyncCli.exe selfcheck`) écrit sur la console dans
  la page de code ANSI : les accents peuvent être remplacés lors d'une
  redirection.
- CLI non testée sous `cmd.exe` ni dans un terminal autre que PowerShell 7 /
  Windows Terminal ; seules `export` et `import` prennent un chemin de fichier
  en argument.
- Export/import : le démarrage avec Windows n'est pas inclus ; les valeurs hors
  pas de 5 (seuils, délai) sont arrondies par la normalisation ; un fichier
  UTF-16 (Bloc-notes « Unicode ») n'est pas reconnu (utiliser ANSI/UTF-8).
- Les fenêtres d'aperçu d'import et de message d'export/import sont dessinées
  avec le thème actif au moment de leur ouverture (un changement de thème par
  la CLI pendant qu'elles sont ouvertes n'est pas répercuté en direct) ; les
  autres messages d'erreur de l'application (échec d'autostart) restent des
  `MessageBox` natives.
- `import` interactif attend la saisie sur l'entrée standard (terminal ou
  réponses piped, par exemple « 1 3 » puis « o ») ; pour un usage non
  interactif, utiliser `--yes` avec `--only` ou `--all`.
- Pilotage testé **uniquement sur le clavier interne du Lenovo IdeaPad Pro 5
  16APH8 (83AR)** ; les claviers externes (USB/Bluetooth) ne sont pas gérés
  (l'interface `\\.\EnergyDrv` cible le clavier interne Lenovo). Non testé :
  autres modèles IdeaPad/ThinkBook, autres claviers.
- Gestion capot fermé : la fermeture physique du capot n'a pas été testée
  (comportement validé par simulation interne temporaire du message de capot,
  retirée ensuite) ; si Windows n'envoie pas d'état de capot (pas de dispositif
  capot ou abonnement refusé), la gestion du clavier reste suspendue et l'état
  est réinterrogé toutes les 5 s. Un changement d'état pendant une session
  verrouillée/hibernation n'est pas testé spécifiquement.
- Testé uniquement sur IdeaPad Pro 5 16APH8 (83AR), Windows 11 26H2, DPI 125 %.
  Non testé : redémarrage complet de Windows / ouverture de session réelle,
  autre compte utilisateur, autres modèles IdeaPad/ThinkBook, écrans de DPI
  différents.

## Fichiers

```
build.cmd                  compilation des deux exécutables (icône incluse dans la GUI)
src\common\KeyBacklightSync.h      types, constantes et déclarations partagées
src\common\UpdateCheck.cpp/.h      vérification opt-in des mises à jour (WinHTTP)
src\common\KeyBacklightSyncVersion.h version (KEYBACKLIGHTSYNC_VERSION, depuis Version.generated.h)
src\common\Resource.h              identifiants des contrôles du dialogue d'import
src\core\Core.cpp            configuration, import/export, thème, WMI, EnergyDrv, moteur
src\gui\Ui.cpp               tray, dessin, disposition, rafraîchissement, contrôles
src\gui\Window.cpp           dialogues, commandes, fenêtre et boucle de messages
src\cli\Cli.cpp              interface en ligne de commande (KEYBACKLIGHTSYNC_CLI)
src\main\Main.cpp            auto-contrôle et points d'entrée
src\KeyBacklightSync.rc      ressource icône
src\KeyBacklightSync.ico     icône multi-tailles (16 à 256 px)
assets\appicon.png         source 1024 px
tools\make_icon.py         régénère appicon.png et le .ico (Pillow)
tools\version.ps1          génère build\Version.generated.h depuis les tags Git / APP_VERSION
.github\workflows\release.yml  compilation, selfcheck, tests CLI et release automatique
.github\dependabot.yml     mises à jour hebdomadaires des GitHub Actions
tests\smoke-cli.ps1        tests de fumée CLI (version, help, dry-run, --only, export)
tests\smoke-gui.ps1        tests de fumée GUI (tray, pages, redimensionnement/défilement, import CLI/GUI, reset, fermeture, réouverture)
README.md                  documentation en français (par défaut)
README.en.md               documentation en anglais
LICENSE                    GPL-3.0
CHANGELOG.md               historique, limites et tests (français)
CHANGELOG.en.md            historique, limites et tests (anglais)
```

## Remerciements

KeyBacklight Sync n'existerait pas sans les projets et travaux suivants :

- **[gonwan/ideapad-keyboard-backlight](https://github.com/gonwan/ideapad-keyboard-backlight)**
  et son article [« Keyboard Backlight Control on Lenovo Ideapad & Xiaoxin
  Models »](https://gonwan.com/2025/04/11/keyboard-backlight-control-on-lenovo-ideapad-xiaoxin-models) :
  rétro-ingénierie de l'interface `\\.\EnergyDrv` du pilote Lenovo
  (`IOCTL 0x83102144`, valeurs des niveaux, requêtes capability/status), qui
  rend possible le pilotage du rétroéclairage clavier sur les IdeaPad.
- **Pilote Linux `ideapad-laptop`** et les travaux de **Rong Zhang** sur le
  mode « auto » du rétroéclairage clavier (correctifs « Fully support auto kbd
  backlight », discussions LKML) : ils ont documenté que ce mode est piloté
  par l'EC à partir du capteur de lumière ambiante, ce qui a permis de
  l'écarter en connaissance de cause sur ce modèle sans ALS.
- **[Pillow](https://python-pillow.org/)** : génération de l'icône via
  `tools\make_icon.py`.

## Licence

Copyright © 2026 Jean-Cyril Poiraud <jclgms@gmail.com>.

GPL-3.0-or-later (`LICENSE`).

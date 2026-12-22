# Changelog — KeyBacklight Sync

Français | [English](CHANGELOG.en.md)

Toutes les dates sont au format AAAA-MM-JJ.

> **Convention** : dans chaque version, la rubrique **« Erreurs et problèmes »**
> apparaît en premier (✅ corrigé, ⚠️ limite ouverte, ❌ non testé).

## ⚠️ Problèmes connus (état actuel)

- ❌ **Non testé** : redémarrage complet de Windows et ouverture de session
  réelle (clé Run avec `--tray` vérifiée, lancement `--tray` et instance unique
  testés).
- ❌ **Non testé** : autres modèles Lenovo (IdeaPad/ThinkBook) et autre compte
  utilisateur.
- ❌ **Non testé** : changement de DPI à chaud / écrans multiples (DPI 125 %
  validé).
- ⚠️ **Extinction matérielle ~15 s** sans frappe non désactivable : le
  minuteur de l'application la complète sans la supprimer.
- ⚠️ **Entrée brute souris** `WM_INPUT` (quand minuteur + option souris
  actifs) : un message par événement souris de la session, traitement minimal ;
  non mesuré sur souris très haute fréquence (1000 Hz).
- ⚠️ **Événements WMI** : le suivi de luminosité dépend de l'abonnement
  `__InstanceModificationEvent` ; repli automatique en interrogation 1 s non
  testé en conditions réelles.
- ⚠️ **Mesure CPU** : quantum du compteur processeur Windows (~15,6 ms).
- ⚠️ **Tueur de processus** pendant l'extinction par minuteur : le clavier
  peut rester éteint (relancer l'application ou `Fn + Espace`).
- ⚠️ **3 niveaux discrets** uniquement (Éteint / Niveau 1 / Niveau 2), pas de
  variation continue ; mode EC « auto » non exposé (pas de capteur de lumière
  ambiante sur ce modèle).
- ⚠️ **Écrans externes** non gérés (WMI cible la dalle interne).
- ⚠️ **Sortie `--selfcheck`** en page de code ANSI : accents remplacés quand
  la sortie est redirigée.
- ⚠️ **CLI** : le suivi continu et le minuteur ne tournent que si
  `KeyBacklightSync.exe` est lancé ; sans instance résidente la CLI enregistre les
  réglages et n'applique que le niveau clavier / la luminosité immédiats.
- ❌ **CLI non testée** sous `cmd.exe` ni un autre terminal que PowerShell 7 /
  Windows Terminal.
- ⚠️ **Export/import** : le démarrage avec Windows n'est pas exporté ; les
  fichiers UTF-16 ne sont pas reconnus (ASCII/UTF-8 uniquement) ; seuils et
  délai hors pas de 5 arrondis.
- ⚠️ **Import** : aperçu et choix obligatoires dans la GUI (fenêtre modale
  dessinée avec le thème actif) ; en CLI `import` interactif attend une saisie
  terminal/pipe, sinon utiliser `--yes` avec `--only`/`--all`.
- ⚠️ **Fenêtres modales export/import** : thème figé à l'ouverture ; les autres
  erreurs de l'application (échec d'autostart) restent des `MessageBox`
  natives.
- ⚠️ **Gestion du rétroéclairage conditionnée au capot** : active uniquement
  écran interne ouvert et connu ; fermeture physique du capot non testée
  (validée par simulation interne temporaire retirée ensuite) ; capot inconnu
  ou abonnement en échec = gestion suspendue et état réinterrogé toutes les 5 s.
- ⚠️ **Clavier** : pilotage testé uniquement sur le clavier interne du Lenovo
  IdeaPad Pro 5 16APH8 (83AR) ; les claviers externes ne sont pas pilotés.
- ⚠️ **Multilingue** : français et anglais seulement ; le mode `Auto` en
  anglais n'est pas testé sur un Windows d'affichage anglais (équivalent au
  mode `EN`) ; fenêtre principale 694 DIP par défaut (page Réglages
  principaux), redimensionnable et défilante sur les écrans plus bas.

## 2026-12-23 - Version 1.0.10 : panneau À propos utilisable au clavier

### Corrections

- **Panneau À propos** : navigation clavier complète — Tab/Maj+Tab entre le
  lien du dépôt, le lien de release (quand il est présent), « Vérifier les
  mises à jour » et « Fermer », Entrée/Espace pour activer, Échap pour fermer,
  anneau de focus visible ; focus initial sur **Fermer**, qui ignore le lien de
  release absent et le bouton de vérification pendant la vérification.

### Tests

- `build.cmd` OK ; `KeyBacklightSyncCli.exe selfcheck` OK ; `tests\smoke-cli.ps1`
  OK ; `tests\smoke-gui.ps1` étendu (panneau À propos : Tab ne ferme pas, Échap
  et Entrée sur **Fermer** ferment) OK ; vérification visuelle de l'anneau de
  focus (DPI 125 %, thème sombre).

## 2026-12-22 - Version 1.0.9 : corrections d’audit

### Corrections

- **Timer en tray** : l’horodatage du contrôle thème avance à chaque échéance
  même quand l’interface n’est pas créée ; plus de reprogrammation toutes les
  20 ms après 60 s en tray.
- **Panneau À propos depuis le tray** : polices créées temporairement si
  l’interface n’existe pas (et thème recalculé), puis libérées à la fermeture.
- **Configuration** : `PersistFields` libère le verrou
  `Local\KeyBacklightSyncConfig` avant d’afficher l’erreur ; les lectures au
  démarrage (et celles de `reset`, `import`, `brightness`) sont protégées par
  `ConfigLock`.
- **Réinitialisation** : efface aussi la clé Run de démarrage avec Windows et
  `GuiX`/`GuiY` (position mémorisée).
- **Import GUI** : le message de confirmation est formaté après rechargement de
  la langue.
- **Mises à jour** : erreurs renvoyées par code et formatées en français/anglais
  (`erreur réseau`, `réponse invalide`, `HTTP N`) au lieu d’un texte anglais.
- **CLI** : `CliPrint`/`CliError` n’ont plus de limite de 1024 caractères ;
  écriture de configuration mutualisée (`CliEditConfig`) pour les commandes
  sync/mouse/timer, delay, threshold, map et level.
- **Nettoyage** : constante de message et identifiants de ressources inutilisés
  supprimés ; helpers communs pour les boîtes de dialogue de fichiers et les
  boutons owner-draw ; `ExtractReleaseTag` refuse les parties de version vides
  (`v1..2`).
- **CI** : les push touchant `tests/**`, `tools/**` ou le workflow lancent le
  build et les tests ; la release automatique reste limitée aux changements de
  `src/**` ou `build.cmd` (ou lancement manuel).

### Tests

- `build.cmd` OK ; `selfcheck` OK (dont tag `v1..2` refusé et messages d’erreur
  de mise à jour) ; `tests\smoke-cli.ps1` OK.
- `tests\smoke-gui.ps1` étendu : import GUI complet (sélecteur de fichier
  natif, paire de seuils liée, avertissement si sélection vide, application et
  confirmation), reset vérifiant l’effacement de l’autostart et de
  `GuiX`/`GuiY` (valeur Run sauvegardée/restaurée).
- Mesure tray après correction : 0,078 s de CPU pour 85 s de vie (stable après
  le seuil de 60 s), contre 0,98 s pour 185 s avant correction.

## 2026-12-22 - Version 1.0.8 : thème non relu en tray

### Corrections

- **Thème** : le contrôle de secours toutes les 60 s (`RefreshTheme`) est
  ignoré tant que l'interface n'est pas créée (application en tray) ; le thème
  système et l'accent sont relus une fois à la réouverture de la fenêtre
  (`EnsureGuiCreated`). `WM_SETTINGCHANGE` reste actif.

### Tests

- `build.cmd` OK ; `KeyBacklightSyncCli.exe selfcheck` OK ;
  `tests\smoke-cli.ps1` OK ; `tests\smoke-gui.ps1` OK.

## 2026-12-22 - Version 1.0.7 : version par tags, CI sans commit de version, sources rangées

### ⚠️ Erreurs et problèmes

- ⚠️ **Tags locaux absents** : sur un clone sans `git fetch --tags`, la version
  locale retombe sur `1.0.0-dev-dirty` (ou `X.Y.Z-dev-dirty` si un tag
  antérieur existe) ; la CI (`fetch-depth: 0`) injecte toujours la version
  propre du tag. `tests\smoke-cli.ps1` et `tests\smoke-gui.ps1` acceptent le
  suffixe `-dev`/`-dirty`.
- ⚠️ **Toolchain locale** : Visual Studio 2019 Build Tools (MSVC 14.29) ne
  supporte que C++20 ; `/std:c++23` (ou `/std:c++23preview` sur MSVC récent)
  est sélectionné automatiquement quand `VCToolsVersion` le permet, sinon
  repli `/std:c++20` (testé sur cette machine).
- ⚠️ **update-check** : réseau requis, appel uniquement sur action explicite
  (CLI `update-check` ou bouton dans À propos) ; aucun téléchargement.
- ⚠️ **Non testé** : build CI réel sur runner GitHub (workflow validé par
  relecture et simulation locale de `APP_VERSION`) et GUI sur écrans/DPI
  autres que ceux de cette session.

### Nouveautés

- **Version par tags Git** : `tools\version.ps1` génère
  `build\Version.generated.h` (`APP_VERSION` en CI ; sinon dernier tag avec
  suffixe `-dev`/`-dirty`), `src\common\KeyBacklightSyncVersion.h` le consomme ;
  plus de numéro édité à la main ni de commit automatique de version.
- **CI réécrite** (`.github\workflows\release.yml`) : push sur `main` touchant
  `src/**` ou `build.cmd` (et lancement manuel) → calcul du patch suivant,
  build avec `APP_VERSION`, vérification que `version` correspond au tag, puis
  tag et release `gh release create --target <sha>` avec binaires,
  `SHA256SUMS.txt` et archive portable ; pull requests → build + selfcheck +
  tests CLI/GUI sans release ; actions épinglées SHA, Dependabot inchangé.
- **C++** : `build.cmd` sélectionne `/std:c++23` ou `/std:c++23preview` selon
  le compilateur, avec repli `/std:c++20` ; détection VS via `vswhere` et repli
  VS 2019 Build Tools.
- **Sources rangées** : `src\common\` (`KeyBacklightSync.h`, `Resource.h`,
  `UpdateCheck.*`, `KeyBacklightSyncVersion.h`), `src\core\Core.cpp`,
  `src\gui\Ui.cpp` et `Window.cpp`, `src\cli\Cli.cpp`, `src\main\Main.cpp` ;
  `UpdateCheck` reçoit le nom d'application et le dépôt en paramètres.
- **Tests** : selfcheck étendu (comparaison de versions avec suffixe `-dev`,
  extraction du tag, réponse sans tag et tag invalide) ; tests de fumée CLI/GUI
  acceptant les versions `-dev`/`-dirty`.
- **Documentation** : `README.md`/`README.en.md` mis à jour (version/CI/C++/
  fichiers) ; `AGENTS.md` consolidé (règles communes, sans lien vers
  `AGENTS.en.md` supprimé) ; `CHANGELOG.md`/`CHANGELOG.en.md` mis à jour.
- **Panneau À propos harmonisé** : fenêtre modale structurée (titre, version,
  description, licence GPL-3.0-or-later, copyright, lien vers le dépôt
  cliquable, remerciements, statut de mise à jour, lien cliquable vers la
  release si une version plus récente est trouvée, bouton « Vérifier les mises
  à jour » grisé pendant la vérification, bouton **Fermer** accentué, coins
  arrondis, icône, Échap/Entrée pour fermer) alignée sur TraySlim et
  WindowShadowTuner ; la commande `update-check` affiche aussi le lien vers la
  release ; `BuildAboutText()` (CLI/selfcheck) inclut les remerciements.

### Tests

- `build.cmd` OK (repli C++20) ; `KeyBacklightSyncCli.exe selfcheck` OK ;
  `tests\smoke-cli.ps1` OK ; `tests\smoke-gui.ps1` OK ; vérification visuelle du
  panneau À propos (DPI 125 %, thème sombre).

## 2026-12-22 - Version 1.0.6 : corrections d'audit

### Corrections

- **Défilement** : le contenu qui défile est masqué sous la barre de pages et
  les contrôles sont découpés à la zone située sous cette barre ; plus de
  cartes ni de boutons qui remontent derrière les onglets sur un petit écran.
- **Démarrage** : la deuxième instance attend jusqu’à 20 s la fenêtre de la
  première (sondage WMI lent au démarrage) au lieu de 2 s.
- **WMI** : le nouvel essai d’abonnement recrée aussi la connexion WMI
  (`Shutdown` puis `Init`) au lieu de réutiliser un proxy éventuellement mort.
- **Configuration** : lectures multi-clés de `ReloadFromRegistry` et `status`
  protégées par `ConfigLock`.
- **Mises à jour** : vérification WinHTTP déplacée dans un thread court ; la
  fenêtre reste réactive et le résultat est posté à la boîte modale.
- **Fenêtre** : taille minimale de 400 × 240 DIP pour garder les contrôles
  utilisables.
- **CLI** : `help`/`version` insensibles à la casse ; l’import recharge la
  langue avant d’afficher son message final.
- **Nettoyage** : noms de contrôles centralisés, bascules sync/minuteur
  partagées entre fenêtre et tray, métriques de lignes partagées entre
  disposition et peinture, déclarations en double et commentaires périmés
  supprimés.
- **Tests** : smoke GUI protégé contre une instance déjà ouverte (PID vérifié),
  redimensionnement + défilement + changement de page, import CLI réel avec
  contrôle de langue ; smoke CLI : `VERSION`/`HELP` en majuscules ; `selfcheck`
  vérifie l’extraction du tag de release.

## 2026-12-22 — Version 1.0.5 : interface en deux pages

### Changements

- **Navigation** : deux boutons segmentés en haut de la fenêtre —
  **Réglages principaux** (page par défaut : suivi écran → clavier, minuteur,
  clavier manuel, démarrage avec Windows, état) et **Réglages secondaires**
  (thème, langue, paramètres, diagnostic, réinitialisation, À propos).
- **Mise en page** : seuls les cartes et contrôles de la page active sont
  disposés et visibles ; `Layout` masque les contrôles de l’autre page ;
  peinture et barre de défilement s’adaptent à la page ; hauteur par défaut
  ramenée à 694 DIP (472 DIP pour la page secondaire).
- **Tests** : le smoke GUI vérifie la page initiale, le basculement vers la
  page secondaire (contrôles visibles/masqués) et le retour à la page
  principale (36 contrôles au total).

## 2026-12-22 — Version 1.0.4 : reset, diagnostic, mises à jour, archive et modules

### Ajouts

- **Réinitialisation** : carte **Réinitialiser** dans la fenêtre (confirmation)
  et commande CLI `reset [--yes|-y]` ; restaure réglages, thème, langue et
  diagnostic par défaut avec rollback en cas d’échec.
- **Diagnostic** : carte **Diagnostic** (mode WMI événements/repli 1 s/
  indisponible, EnergyDrv, dernière erreur WMI/HKCU/hook clavier) et lignes
  dédiées dans `status` ; code d’erreur persisté dans `LastError`.
- **Page À propos** : boutons **Page du projet** (ouvre GitHub) et **Vérifier
  les mises à jour** ; commande CLI `update-check` (WinHTTP, opt-in, aucun
  appel automatique) avec comparaison sémantique testée par `--selfcheck`.
- **Archive portable** : le workflow publie `KeyBacklightSync-vX.Y.Z-win64.zip`
  (exécutables, README FR/EN, licence, sommes SHA-256).
- **Tests** : smoke GUI étendu au basculement minuteur (écriture HKCU + nom
  accessible), à `threshold`, `reset --yes` et à la sauvegarde/restauration du
  registre ; smoke CLI existant conservé.
- **Modules** : le fichier source unique `src\KeyBacklightSync.cpp` est découpé
  en `KeyBacklightSync.h`, `Core.cpp`, `Ui.cpp`, `Window.cpp`, `Cli.cpp`,
  `Main.cpp` et `UpdateCheck.cpp`, compilés ensemble par `build.cmd`.

## 2026-12-22 — Corrections d'audit final (affichage, transactions, version, CI)

### Corrections

- **Rafraîchissement à l’affichage** : `Refresh(bool forceGui)` contourne le test
  de visibilité depuis `WM_SHOWWINDOW`, ce qui met à jour les noms accessibles
  et le titre dès l’ouverture et après recréation de l’interface ; le doublon
  d’invalidation de `RefreshTheme` est supprimé.
- **Version** : le workflow commite `src\KeyBacklightSyncVersion.h` avec le tag
  de la release (message `[skip ci]`) s’il diffère, puis pointe la release sur
  ce commit ; le dépôt, les tags et les binaires publiés restent alignés.
- **Transactions registre** : `PersistFields` sauvegarde et restaure les
  valeurs en cas d’échec ; `ApplyImportSelection` restaure aussi la
  configuration, le thème et la langue si une écriture ultérieure échoue.
- **Lectures verrouillées** : `ExportSettingsFile` et `ParseImportFile`
  prennent `ConfigLock` pour lire un snapshot cohérent.
- **Tests GUI** : ajout de `tests\smoke-gui.ps1` (démarrage tray 0 contrôle,
  ouverture 33 contrôles, titre versionné, nom accessible rafraîchi, fermeture
  avec destruction, réouverture avec recréation) exécuté par la CI.
- **CI** : permissions séparées en deux jobs — `build` en lecture seule pour
  les pull requests, `release` en écriture pour les pushes/dispatch.
- **Nettoyage** : suppression du `HBRUSH cardBrush` jamais utilisé
  (`CreateThemeBrushes` et ses appels) ; documentation mémoire ajustée
  (working set trimé, mémoire privée réservée par le tas).

## 2026-12-22 — Optimisations interface et mémoire (version 1.0.2)

### Optimisations

- **Fenêtre cachée** : `Refresh` ne fait plus que mettre à jour l’infobulle
  (et l’icône tray si besoin) quand la fenêtre n’est pas visible ; `WM_SHOWWINDOW`
  force un rafraîchissement complet à l’affichage.
- **Noms accessibles découplés** : les 33 noms de contrôles et le titre ne sont
  reconstruits que lorsque la langue ou les interrupteurs changent
  (`NamesState`), plus à chaque variation de luminosité ; les enfants ne sont
  réinvalidés que si leur dessin change, sinon seule la fenêtre est repeinte.
- **Moins d’allocations** : titre formaté dans un tampon de pile, infobulle
  construite dans des chaînes réutilisées (`g.trayTip`/`g.lastTrayTip`) et
  `Shell_NotifyIcon(NIM_MODIFY)` évité quand le texte n’a pas changé.
- **Mémoire en tray** : à la fermeture (X), `DestroyGui` détruit les contrôles
  et polices puis les pages résidentes sont trimées ; l'interface est
  recréée à la réouverture (`EnsureGuiCreated`). `WM_DPICHANGED` ne recrée les
  polices que si l'interface est créée.

## 2026-12-22 — Numéro de version et page À propos

### Ajouts

- **Version** : `src\KeyBacklightSyncVersion.h` (`KEYBACKLIGHTSYNC_VERSION`,
  actuellement `1.0.1`) ; affichée dans le titre de la fenêtre, la carte
  **À propos**, la boîte **À propos de KeyBacklight Sync**, `status` CLI,
  `version`/`--version`/`-v` et `about`. Le workflow réécrit l’en-tête avec le
  tag de la release avant compilation.
- **Page À propos** : nouvelle carte **À propos** dans la fenêtre principale
  (hauteur par défaut portée à 942 DIP, défilement conservé), bouton
  **À propos…**, entrée dans le menu tray et boîte modale thémée bilingue
  (description, version, licence GPL-3.0-or-later, URL du dépôt).
- **CLI et tests** : commandes `about` et `version` dans l’aide ; auto-contrôle
  vérifiant la présence de la version dans le texte À propos ; tests de fumée
  CLI étendus à `version` et `about`.

## 2026-12-21 — Renommage en KeyBacklight Sync

### Changements

- **Renommage complet** : l'application, les exécutables
  (`bin\KeyBacklightSync.exe`, `bin\KeyBacklightSyncCli.exe`), les sources
  (`src\KeyBacklightSync.cpp`, `.rc`, `.ico`), la macro CLI
  (`KEYBACKLIGHTSYNC_CLI`), la clé `HKCU\Software\KeyBacklightSync`, le mutex
  `Local\KeyBacklightSync`, les classes de fenêtres, la valeur d'autostart
  `KeyBacklightSync`, le format d'import/export (`[KeyBacklightSync]`, fichier
  `KeyBacklightSync.ini`), les releases et la documentation passent de
  BacklightSync à KeyBacklight Sync.
## 2026-12-22 — Corrections d'audit (verrou, WMI, CI, tests, ménage)

### Corrections

- **Verrou de configuration** : `ConfigLock` vérifie l'acquisition
  (`WAIT_OBJECT_0`/`WAIT_ABANDONED`) et ne libère le mutex que s'il le possède ;
  GUI et CLI refusent l'écriture en cas d'échec d'acquisition.
- **Écritures registre** : `SaveConfig` sauvegarde les anciennes valeurs et les
  restaure si une écriture échoue en cours de route ; `ApplyImportSelection`
  n'écrit `GuiTheme` et `Language` que s'ils sont présents et sélectionnés.
- **WMI** : abonnement retenté toutes les 60 s en cas d'échec (`Unsubscribe`,
  `Init`, `Subscribe`) ; `eventWindow_` est atomique et `Unsubscribe` est
  appelé dans `WM_DESTROY` ; le boilerplate `Read`/`Write` est factorisé dans
  `QueryFirstInstance`.
- **Interface** : message d'erreur si l'écriture de luminosité WMI échoue ou
  est indisponible ; message de confirmation d'import construit avant le
  rechargement de la langue ; noms accessibles des lignes d'import enrichis de
  `actuel → nouveau`.
- **CLI** : `--only` s'arrête devant toute option commençant par `-` (donc
  `-y` fonctionne) ; le parsing de sélection est extrait dans
  `SelectImportKeys` et testé par `--selfcheck`.
- **Tests** : 6 nouveaux contrôles dans `--selfcheck` (valeurs invalides,
  fichier sans clé reconnue, cas valides, sélection par clé et par numéro) et
  `tests\smoke-cli.ps1` exécuté par le workflow (dry-run, `--only`, `-y`,
  export atomique).
- **CI** : déclenchement `pull_request` pour tester aussi les mises à jour
  Dependabot ; release uniquement hors PR ; `bin\` retiré du dépôt et ignoré,
  les binaires restent publiés dans les Releases avec `SHA256SUMS.txt`.
- **Ménage** : suppression du paramètre mort `preview` et de l'import local
  dans `tools\make_icon.py` et des pragmas de bibliothèques dupliqués
  (`build.cmd` conserve la liste).

## 2026-12-21 — Documentation bilingue, releases automatiques et mise à jour de la stack

### Changements

- **Documentation bilingue** : `README.md`, `CHANGELOG.md` et `AGENTS.md` en
  français par défaut, avec versions anglaises `README.en.md`,
  `CHANGELOG.en.md`, `AGENTS.en.md` et liens de langue en tête de chaque
  fichier.
- **Binaires publiés** : `bin\KeyBacklightSync.exe` et `bin\KeyBacklightSyncCli.exe`
  suivis dans le dépôt ; chaque release GitHub publie les deux exécutables et
  `SHA256SUMS.txt`.
- **Workflow de release** : `.github/workflows/release.yml` déclenché par les
  pushes sur `main` touchant `src/` ou `build.cmd` (ou manuellement), avec
  compilation, exécution de `KeyBacklightSyncCli.exe selfcheck` avant publication,
  version patch incrémentée depuis le dernier tag `vX.Y.Z`, et aucune release
  si le commit est déjà tagué.
- **Stack** : compilation en C++20 (`/std:c++20`, appels GDI+
  `FillRectangle` explicitement typés `INT`), `actions/checkout` épinglé sur
  `v7.0.1` (SHA `3d3c42e5aac5ba805825da76410c181273ba90b1`), Dependabot
  hebdomadaire pour les GitHub Actions, détection de Visual Studio via
  `vswhere` dans `build.cmd`.
- **Dépôt GitHub** : releases `v1.0.0` et `v1.0.1` publiées, topics ajoutés.

## 2026-12-21 — Corrections d'audit (import, persistance, CLI, capot, petits écrans)

### ✅ Erreurs et problèmes corrigés

- ✅ **Import partiel des seuils** : `ParseImportData`/`ApplyImportToConfig`
  traitent les deux seuils comme une paire liée ; si l'un figure dans le
  fichier, les deux sont présentés (cases GUI liées, `--only` CLI) et
  appliqués ensemble, conformément à l'aperçu. Un seuil non sélectionné n'est
  plus modifié à l'insu de l'utilisateur.
- ✅ **Échecs d'écriture HKCU ignorés** : l'interface et le menu tray passent
  par `PersistField`/`PersistFields` (sous verrou) ; en cas d'échec, message
  d'erreur et rechargement de la configuration réellement enregistrée. Les
  groupes de réglages liés (niveau manuel + arrêt du suivi) sont écrits
  ensemble.
- ✅ **Fenêtre trop haute sur petits écrans** : style redimensionnable
  (`WS_THICKFRAME`, `WS_MAXIMIZEBOX`), hauteur bornée à la zone de travail au
  démarrage, barre de défilement verticale automatique (`WM_VSCROLL`,
  molette) et mise en page décalée par `g.scrollY`.
- ✅ **Hooks clavier/souris en échec silencieux** : si le hook clavier n'est pas
  installé, le minuteur n'éteint plus le clavier (aucun moyen de le rallumer
  serait disponible), l'interface l'indique et `UpdateHooks` est retenté toutes
  les 5 s ; l'enregistrement de l'entrée brute souris est aussi retenté.
- ✅ **Concurrence CLI/GUI** : cycle lecture-modification-écriture protégé par
  `ConfigLock` (`Local\KeyBacklightSyncConfig`) dans les commandes CLI et les
  écritures GUI/import ; plus de perte de réglage entre deux commandes
  simultanées.
- ✅ **Capot sans repli** : `QueryLidState` attend au maximum 200 ms ; capot
  inconnu ou abonnement en échec = gestion du clavier suspendue et
  réinterrogation toutes les 5 s (`kLidPollMs`) ; les hooks et applications
  directes CLI exigent un capot connu et ouvert.
- ✅ **`import --dry-run`** : `--only`/`--all` sont validés avant l'arrêt de
  l'aperçu ; une clé inconnue renvoie toujours le code 1, et les paramètres
  retenus sont affichés.
- ✅ **CLI** : `CliEnv` (COM/WMI) n'est construit que pour `status`,
  `brightness` et l'application directe avec suivi actif ; `CliNotifyReload`
  signale un avertissement si l'interface résidente ne répond pas.
- ✅ **Instance unique** : le deuxième lancement attend jusqu'à 2 s la fenêtre
  de la première instance avant de quitter.
- ✅ **Démarrage avec Windows** : `RunEntryExists` compare la commande
  enregistrée au chemin courant (`"...\KeyBacklightSync.exe" --tray`).
- ✅ **Export atomique** : écriture dans `<fichier>.tmp`, `FlushFileBuffers`
  puis `MoveFileExW(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`.
- ✅ **Code mort et duplication** : suppression de `kWindowTitle`,
  `Engine::kbdCapability`, `ImportDialogContext::okButton`/`cancelButton`,
  `ThemedMessageContext::okButton` ; factorisation de
  `TrimText`/`ParseIntText`, `GetAdjustForDpi`, `ComputePopupPlacement` et
  `RunModalPopup`.
- ✅ **Auto-contrôle** : `--selfcheck` couvre en plus l'import partiel des
  seuils (`ThreshLow=90` → 90/95, `ThreshHigh=15` → 25/30, aucun seuil
  sélectionné = inchangé).

### Tests effectués

- `build.cmd` : compilation GUI + CLI sans erreur ni avertissement.
- `KeyBacklightSyncCli.exe selfcheck` : 14 contrôles logiques OK, sondes WMI et
  EnergyDrv OK (écran 40 %, clavier niveau 2).
- CLI : `import --dry-run --only Bidule` → code 1 ; `--dry-run --only ThreshLow`
  → aperçu 25/60 → 90/95, paramètres retenus (2), aucune écriture ; import réel
  → `ThreshLow=90`, `ThreshHigh=95` ; `sync off` et `timer off` lancés en
  parallèle → les deux réglages enregistrés ; export atomique (pas de `.tmp`
  résiduel, fichier remplacé).
- GUI (écran 2560×1600, DPI 125 %) : 32 contrôles créés, fenêtre 593×1128 px
  sans barre de défilement à la taille par défaut ; redimensionnée à 600 px de
  haut → barre de défilement active (page 553, position max 522), `SB_BOTTOM`
  et molette vérifiés par capture d'écran (carte État visible) ; clic sur
  Minuteur et Seuil bas → écriture HKCU vérifiée puis valeurs restaurées.
- Instance résidente relancée en `--tray`, configuration utilisateur restaurée
  (Sync=1, 25/60, niveaux 1/2/0, minuteur 30 s, souris, manuel 1, thème auto).
- Non testé : fermeture physique du capot, échec réel de
  `SetWindowsHookEx`/`RegisterPowerSettingNotification`, Windows en anglais,
  autres DPI/écrans.

## 2026-12-21 — Optimisation (création paresseuse, resynchronisation espacée)

### ⚠️ Erreurs et problèmes

- ⚠️ **Mesure** : quantum du compteur processeur Windows (~15,6 ms) ; un écart
  ponctuel de 31–47 ms sur 30 s avait été observé avant optimisation (lors
  d'une resynchronisation WMI ou d'un événement externe), puis 0 ms sur 45 s
  après.
- ⚠️ **Limite ouverte** : après une première ouverture de la fenêtre puis un
  masquage, les 32 contrôles/polices restent alloués (mémoire privée ~3,5 Mo,
  working set trimé ~1,6 Mo) ; seule une session n'ayant jamais ouvert la
  fenêtre reste à 0 contrôle (WS ~0,4–1,2 Mo, privé ~2,6 Mo).
- ⚠️ **Handles noyau** : inchangés (~214–217, dominés par WMI/COM) ; les
  économies portent sur les objets GDI/USER et le processeur de démarrage.

### Changements

- **Création paresseuse de l'interface** : `EnsureGuiCreated()` (appelée par
  `ShowMainWindow` ou dans `WM_CREATE` si `--tray` n'est pas demandé) crée
  brosse, polices, contrôles et disposition au premier affichage seulement ;
  `RefreshTheme` ne fait rien tant que l'interface n'est pas créée ;
  `Refresh` reste sans effet sur les contrôles absents. Le moteur, l'icône de
  notification, le menu tray et la CLI fonctionnent sans interface créée.
- **Réveils espacés** : resynchronisation WMI portée de 30 s à 5 min
  (`kScreenResyncMs = 300000`) et contrôle de secours du thème de 10 s à 60 s
  (`kThemeCheckMs = 60000`) ; `WM_SETTINGCHANGE` et les événements WMI restent
  immédiats.

### Mesures (IdeaPad Pro 5 16APH8, `--tray`, config : minuteur 30 s, souris)

| Indicateur | Avant | Après |
|---|---|---|
| CPU du processus à t+3 s | 93,8 ms | 62,5 ms |
| CPU sur 45 s en tray | jusqu'à 31–47 ms ponctuels / 30 s | 0 ms mesuré (45 s) |
| Working set à t+3 s | 0,37 Mo | 0,36 Mo |
| Working set après 30–45 s | 3,03 Mo | 1,19–1,21 Mo |
| Mémoire privée | 2,66–2,68 Mo | 2,50–2,61 Mo |
| Contrôles enfant en tray | 32 | 0 (créés à la 1re ouverture) |

### Tests effectués

- Démarrage `--tray` (CLI `start`) : 0 contrôle enfant, clavier niveau 2
  (écran 40 %, plage milieu = 2), WS 0,36 Mo, privé 2,61 Mo, CPU 62,5 ms.
- Sans interface créée : `brightness 25` → événement WMI → clavier niveau 1
  (plage basse) ; `brightness 40` → niveau 2, après ouverture.
- `open` : création de 32 contrôles + fenêtre visible, `Suivi écran → clavier
  (activé)` et `Langue française` présents ; `language en` → titre
  « KeyBacklightSync — keyboard backlight », « Screen → keyboard sync (on) »,
  « English language » ; `language auto` → retour français.
- Masquage X : fenêtre invisible, WS 1,64 Mo (privé 3,5 Mo après création de
  l'interface) ; `open` → réouverture visible ; `quit` → processus terminé.
- Suivi 45 s en tray, échantillonnage 1 s : aucun delta CPU > 0,5 ms, luminosité
  constante 40 %, WS final 1,2 Mo, privé 2,5 Mo, 8 threads.
- Configuration utilisateur restaurée (Language supprimée, GuiX/GuiY
  supprimées) et application relancée.

## 2026-12-21 — Multilingue français / anglais

### ⚠️ Erreurs et problèmes

- ⚠️ **Limite ouverte** : seuls le français et l'anglais sont disponibles ;
  en mode `Auto`, la langue anglaise (`GetUserDefaultUILanguage()` non
  français) n'a pas été testée sur un Windows d'affichage anglais (validée via
  le mode `EN`).
- ⚠️ **Fenêtre agrandie** : 865 DIP de haut au lieu de 798 pour la nouvelle
  carte « Langue ».
- ⚠️ **Thème/dialogues** : les fenêtres modales export/import restent dans la
  langue active à leur ouverture (un changement via la CLI pendant qu'elles
  sont ouvertes n'est pas répercuté).
- ❌ **Non testé** : textes anglais tronqués sur des DPI/tailles extrêmes
  (capture 125 % contrôlée) ; autres langues.

### Ajouts

- **Moteur de langue** : `g_langMode` (0 auto, 1 fr, 2 en), `g_english`,
  `T(fr, en)`, `ResolveEnglish` (`GetUserDefaultUILanguage`/`LANG_FRENCH`),
  `LoadLanguageFromRegistry` (`Language` dans HKCU). Tables localisées
  `kLevelNames` / `kLevelInlineNames` / `kLevelSegmentNames` et
  `kSettingLabels` (mêmes indexations qu'avant).
- **Interface** : carte **Langue** (`Auto` / `FR` / `EN`, sous-titre
  « Français (choix manuel) » / « Anglais (choix manuel) » / « Suit la langue
  de Windows » et équivalents anglais), appliquée à chaud : titre de fenêtre,
  textes peints, segments, noms accessibles de tous les contrôles, infobulle
  et menu tray, dialogues d'export/import et messages thémés, erreurs.
- **CLI** : `language auto|fr|en`, aide `help` traduite, `status` avec ligne
  `Langue`/`Language`, tous les messages/erreurs/prompts/preview et
  `selfcheck` traduits ; `export`/`import` incluent la clé `Language`
  (aperçu, sélection, validation 0..2).
- Documentation (`README.md`) : fonctionnalité, commande, fonctionnement,
  limites et clé d'export.

### Tests effectués

- CLI : `language en` → sortie anglaise ; `status` anglais (Capot/Lid,
  clavier interne, seuils, minuteur, souris, mode manuel, thème, langue,
  autostart) ; `help` anglais ; erreurs anglaises (`Invalid delay ...`) ;
  `language auto` → `Langue : auto (français)` sur Windows français ;
  `language fr`/`en` ; `export` contient `Language=2` et l'en-tête anglais ;
  `import --dry-run` anglais puis français après `language fr` ; erreur
  d'import anglaise (`Invalid value for TimerSeconds ...`).
- GUI : bascules par clic sur les segments — `French language` →
  `Language=1`, titre français, nom accessible « Suivi écran → clavier
  (activé) » ; `Langue anglaise` → `Language=2`, titre anglais, nom
  « Screen → keyboard sync (on) » ; `Language auto` → `Language=0`, retour au
  français (Windows français) ; capture d'écran complète en anglais contrôlée
  (aucune troncature).
- Dialogue d'import en anglais (fichier `TimerSeconds=25`) : titre
  `KeyBacklightSync — Import settings`, ligne `Inactivity delay [TimerSeconds] :
  30 s → 25 s`, boutons `Deselect all` / `Import selected` / `Cancel`,
  hauteur adaptée à 1 ligne (capture), message de succès anglais, import
  appliqué (`TimerSeconds=25`, clavier niveau 2).
- Configuration utilisateur restaurée en fin de tests.

## 2026-12-21 — Gestion du clavier suspendue capot fermé

### ⚠️ Erreurs et problèmes

- ⚠️ **Limite ouverte** : la fermeture physique du capot n'a pas été testée
  (test par simulation interne temporaire du message de capot, code retiré
  avant la compilation finale) ; couvercle ouvert validé par la sonde réelle.
- ⚠️ **Limite ouverte** : si Windows ne fournit pas d'état de capot (pas de
  dispositif capot ou notification perdue), le capot est considéré ouvert ;
  comportement non testé en session verrouillée / hibernation.
- ⚠️ **Limite ouverte** : le pilotage n'a été testé que sur le **clavier
  interne du Lenovo IdeaPad Pro 5 16APH8 (83AR)** ; les claviers externes ne
  sont pas gérés (EnergyDrv cible le clavier interne).
- ❌ **Non testé** : fermeture/ouverture réelle du capot avec écran externe
  (clamshell), autres modèles.

### Ajouts

- **Détection du capot** : `QueryLidState` (fenêtre sonde temporaire +
  `RegisterPowerSettingNotification` sur `GUID_LIDSWITCH_STATE_CHANGE` :
  l'état courant est délivré immédiatement) et enregistrement permanent dans
  la fenêtre principale (`WM_POWERBROADCAST` / `PBT_POWERSETTINGCHANGE`,
  `OnLidStateChanged`). État ajouté à `Engine` (`lidOpen`, `lidKnown`) et à
  `UiState`.
- **Gestion conditionnée** : `ApplyKbdLevel`, `EngineTick`, la programmation
  du minuteur d'inactivité (`ScheduleNextTimer`) et `UpdateHooks` (hook
  clavier et entrée brute souris) ne sont actifs que capot ouvert ; aucun
  ordre `EnergyDrv` n'est envoyé capot fermé. À l'ouverture, remise à zéro du
  compteur d'inactivité et réapplication du niveau désiré. La CLI sans
  instance résidente vérifie aussi le capot avant toute application directe
  du niveau clavier (`CliWriteConfigAndApply`, `brightness`).
- **Interface** : carte État `Écran` / `Capot` (`Ouvert`/`Fermé`) / `Clavier`
  (`Suspendu` capot fermé) / `Suivi` / `Minuteur` / `EnergyDrv clavier` ;
  sous-titre du suivi « Écran interne fermé : gestion du clavier suspendue. » ;
  infobulle tray « gestion suspendue (écran interne fermé) ».
- **CLI** : `status` affiche `Capot (écran interne) : ouvert` ou
  `fermé — gestion du clavier suspendue`, et `Clavier interne` au lieu de
  `Clavier`.
- **Documentation** : README précise que le pilotage est testé uniquement sur
  le clavier interne du Lenovo IdeaPad Pro 5 (83AR), et le fonctionnement du
  verrouillage par capot.

### Tests effectués

- Sonde réelle : fenêtre sonde Python puis `KeyBacklightSyncCli.exe status`
  → `Capot (écran interne) : ouvert` ; lancement GUI → état initial ouvert,
  clavier niveau 2 (écran 40 %, plage moyenne = 2).
- Simulation interne temporaire capot fermé (message `WM_APP+8`, retiré
  ensuite) : clavier reste au niveau 2 ; `brightness 25` (qui aurait dû donner
  niveau 1) → clavier reste 2 ; `level 0` (mode manuel) → registre
  `Sync=0 Manual=0`, clavier reste 2 ; capture d'écran : sous-titre
  « Écran interne fermé : gestion du clavier suspendue. », État `Capot Fermé`,
  `Clavier Suspendu`.
- Réouverture simulée → niveau manuel 0 appliqué (clavier 0) ; `level 2` →
  clavier 2 ; `sync on` à 25 % (plage basse = 1) → clavier 1 ; retour écran
  40 % → clavier 2.
- Compilation finale sans le crochet de simulation ; configuration utilisateur
  restaurée ; application relancée.

## 2026-12-21 — Fenêtre d'import au thème clair/sombre

### ⚠️ Erreurs et problèmes

- ⚠️ **Corrigé — message de confirmation invisible et bloquant** : la fenêtre
  modale `KeyBacklightSyncMessageWindow` était créée sans `ShowWindow` ; le fil
  principal restait bloqué dans sa boucle modale sans rien afficher (détecté au
  test : `visible=False`). → `EnableWindow(owner, FALSE)` + `ShowWindow` +
  `UpdateWindow` + `SetForegroundWindow` avant la boucle, restauration du
  propriétaire après.
- ⚠️ **Limite ouverte** : le thème est figé à l'ouverture des fenêtres modales
  (un changement de thème par la CLI pendant qu'elles sont ouvertes n'est pas
  répercuté).
- ⚠️ **Limite ouverte** : les autres erreurs de l'application (échec
  d'autostart) restent des `MessageBox` natives.
- ❌ **Non testé** : DPI autres que 125 %, écrans multiples pour ces fenêtres.

### Changements

- **Aperçu d'import** : remplacement de la boîte de dialogue native
  `IDD_IMPORT_PREVIEW` (contenu clair, hauteur fixe 11 lignes) par une fenêtre
  modale dessinée en GDI+ avec `g.theme` (fond, cartes, accent, textes) et le
  titre sombre DWM : `KeyBacklightSyncImportWindow` (`ImportWndProc`,
  `ShowImportDialog`, `DrawImportCheckRow`, `DrawDialogButton`). Cases à cocher
  owner-draw avec coche accentuée, boutons owner-draw (primaire accentué),
  hauteur dynamique selon le nombre de paramètres présents, avertissement
  « Sélectionnez au moins un paramètre à importer. » intégré à la fenêtre
  (plus de `MessageBox`), `Échap`/fermeture = annulation.
- **Messages d'export/import** : fenêtre modale générique
  `KeyBacklightSyncMessageWindow` (`MessageWndProc`, `ShowThemedMessage`) pour
  les confirmations et erreurs d'export/import (largeur 500 DIP, texte mesuré
  avec `DrawText` + `DT_CALCRECT`, bouton OK owner-draw, erreurs en rouge) ;
  remplace `ShowInfo`/`ShowError` dans ces deux flux.
- `src\KeyBacklightSync.rc` revient à la seule icône ; `src\Resource.h` ne garde
  que `IDC_IMPORT_TOGGLE` et `IDC_IMPORT_ROW_BASE`.

### Tests effectués

- Thème sombre (`GuiTheme=2`) + import : aperçu sombre (capture : fond 28/28/28,
  cases accentuées, boutons sombres), **Tout décocher** puis **Importer la
  sélection** → avertissement rose affiché, fenêtre maintenue ouverte ;
  cocher `ThreshHigh` + `TimerSeconds` → import → message de confirmation
  sombre visible (capture), registre `T=25/70`, `Timer=1/45`, autres valeurs
  inchangées ; clic OK ferme le message.
- Thème clair (`GuiTheme=1`) + import : aperçu clair (capture), **Annuler** →
  fenêtre fermée, registre inchangé.
- Export en thème sombre : dialogue d'enregistrement → fichier créé → message
  de confirmation sombre visible et fermé par OK.
- CLI inchangée (`--dry-run`, `--only`, `--all --yes`) ; configuration
  utilisateur restaurée en fin de tests.

## 2026-12-21 — Aperçu et sélection à l'import

### ⚠️ Erreurs et problèmes

- ⚠️ **Corrigé — `--only Clé1,Clé2` en PowerShell** : la virgule non quotée
  est découpée en plusieurs arguments par PowerShell (`Option inconnue :
  ThreshHigh`). → `--only` consomme désormais tous les arguments suivants
  jusqu'à la prochaine option `--` ; `--only A,B`, `--only A B` et
  `--only "A,B"` fonctionnent.
- ⚠️ **Limite ouverte** : la fenêtre d'aperçu GUI est une boîte de dialogue
  native (titre sombre, contenu clair) de hauteur fixe prévue pour 11
  paramètres (lignes vides si le fichier en contient moins).
- ⚠️ **Limite ouverte** : `import` interactif nécessite un terminal ou des
  réponses piped ; pour les scripts, utiliser `--yes` avec `--only`/`--all`.
- ❌ **Non testé** : saisie interactive dans un vrai terminal clavier (tests
  via entrée piped) ; thème clair de la fenêtre d'aperçu.

### Ajouts

- **Modèle d'import en deux temps** (`ParseImportFile` / `ApplyImportSelection`
  partagés GUI/CLI) : lecture + validation sans écriture, aperçu des valeurs
  `actuelle → nouvelle` (nouvelles valeurs effectives après normalisation),
  puis écriture des seuls paramètres sélectionnés.
- **Interface graphique** : boîte de dialogue `IDD_IMPORT_PREVIEW`
  (`src\KeyBacklightSync.rc`, `src\Resource.h`, `ImportDialogProc`) après le choix
  du fichier — une case à cocher par paramètre présent avec
  `libellé [Clé] : actuel → nouveau`, bouton **Tout cocher / Tout décocher**,
  boutons **Importer la sélection** / **Annuler**, refus si aucune case n'est
  cochée, message de confirmation avec le nombre de paramètres importés.
- **CLI** : `import <fichier>` affiche l'aperçu numéroté, propose `a`, `q` ou
  des numéros, réaffiche les paramètres retenus puis demande confirmation
  `[o/N]` ; options `--dry-run`/`--preview`, `--only Clé1,Clé2`,
  `--all`, `--yes`/`-y` ; aide `help` mise à jour ; lecture clavier/pipes via
  `CliReadLine` (`ReadConsoleW` ou `ReadFile` + UTF-8).

### Tests effectués

- CLI (instance résidente masquée) :
  - `--dry-run` : aperçu 11 lignes (`[n] libellé (Clé) : actuel → nouveau`),
    exit 0, registre inchangé ;
  - interactif piped `1 3` + `o` : seuls `SyncEnabled` et `LevelMid` changent
    (`L=1/2/2`, clavier 2) ; `q` : annulé, exit 0 ; numéro `99` : exit 1 ;
  - `--only TimerSeconds,ThreshHigh --yes` et `--only ManualLevel GuiTheme
    --yes` : seules les clés citées changent ; clé inconnue ou absente du
    fichier : exit 1 ;
  - `--all` + `o` : 11 paramètres importés, registre et clavier mis à jour à
    chaud ; `--all --yes` : idem sans confirmation.
- Interface graphique (automatisée par messages/`SendKeys`) : **Importer…** →
  fichier → dialogue d'aperçu avec 11 cases cochées et textes
  `libellé [Clé] : actuel → nouveau`, boutons vérifiés ; **Tout décocher** →
  bouton devient **Tout cocher** → cocher seulement `ThreshHigh` et
  `TimerSeconds` → **Importer la sélection** → confirmation → registre
  `T=25/70`, `Timer=1/45`, toutes les autres valeurs inchangées ; capture
  d'écran du dialogue contrôlée.
- Configuration utilisateur restaurée en fin de tests.

## 2026-12-21 — Export / import des paramètres

### ⚠️ Erreurs et problèmes

- ⚠️ **Limite ouverte** : le démarrage avec Windows (`Run`) n'est pas exporté
  (réglage propre à la machine).
- ⚠️ **Format** : fichier texte ASCII/UTF-8 `clé=valeur` ; un fichier UTF-16
  (Bloc-notes « Unicode ») n'est pas reconnu. Les seuils/délai hors pas de 5
  sont arrondis par la normalisation.
- ⚠️ **Fenêtre agrandie** : 798 DIP de haut au lieu de 721 pour la nouvelle
  carte « Paramètres ».
- ❌ **Non testé** : fichiers avec commentaires/espaces exotiques au-delà des
  cas couverts (BOM UTF-8, clés inconnues, section), import depuis un autre
  PC/compte.

### Ajouts

- **Partagé GUI/CLI** : `ExportSettingsFile` / `ImportSettingsFile` dans
  `src\KeyBacklightSync.cpp` — format `[KeyBacklightSync]` + `SyncEnabled`,
  `LevelLow/Mid/High`, `ThreshLow/High`, `TimerEnabled`, `TimerSeconds`,
  `MouseActivity`, `ManualLevel`, `GuiTheme`. L'import part de la config
  courante, n'applique que les clés présentes, ignore les clés inconnues,
  valide toutes les valeurs avant d'écrire (échec = aucune modification) puis
  normalise.
- **Interface graphique** : carte **« Paramètres »** avec boutons owner-draw
  **« Exporter… »** / **« Importer… »** (`GetSaveFileNameW` /
  `GetOpenFileNameW`, filtre `*.ini`), rechargement à chaud
  (`ReloadFromRegistry`) et message de confirmation/erreur.
- **CLI** : `export <fichier.ini>` et `import <fichier.ini>` (aide `help`
  mise à jour) ; import avec instance résidente = rechargement à chaud,
  sans instance = niveau clavier appliqué directement.
- `build.cmd` : `comdlg32.lib` ajouté ; `README.md` mis à jour (commandes,
  format, limites).

### Tests effectués

- CLI avec instance résidente (masquée) : `export` → fichier conforme
  (12 clés + en-tête) ; modifications (`level 2`, `delay 30`, `map low 0`,
  `threshold low 10`, `mouse off`, `theme dark`, `timer off` → registre
  `Sync=0 T=10/60 L=0/1/2 Timer=0/30 Mouse=0 Manual=2 Theme=2`, clavier 2) ;
  `import` du fichier → registre restauré (`Sync=1 T=25/60 L=1/1/2
  Timer=1/15 Mouse=1 Manual=1 Theme=0`), clavier 1, écran 40 %.
- Import partiel (`TimerSeconds=40` + clé inconnue) → seule la durée change
  (`Timer=1/40`). Import invalide (`TimerSeconds=3`) → exit 1, message ligne 2,
  registre inchangé. Fichier sans clé reconnue → exit 1. Fichier absent →
  exit 1. `export` sans argument → exit 1.
- Interface graphique (automatisée par messages/`SendKeys`) :
  **Exporter…** ouvre « Exporter les paramètres », enregistre
  `bs_gui_export.ini` (contenu vérifié) puis message de confirmation ;
  modification CLI (`delay 30`, `theme dark`), **Importer…** ouvre « Importer
  les paramètres », sélectionne le fichier → registre et interface restaurés
  (`TimerSeconds=15`, `GuiTheme=0`, clavier 1) ; capture d'écran de la nouvelle
  carte contrôlée.
- Configuration utilisateur restaurée en fin de tests (minuteur 15 s, souris
  activée, autostart, luminosité 40 %, clavier niveau 1).

## 2026-12-21 — Interface en ligne de commande

### ⚠️ Erreurs et problèmes

- ⚠️ **Corrigé — `open` depuis la CLI ne montrait pas la fenêtre** après un
  démarrage `start` masqué : le premier appel `ShowWindow` d'un processus
  lancé avec `STARTUPINFO.wShowWindow = SW_HIDE` restait masqué (règle
  Windows). → `ShowWindow(hwnd, SW_HIDE)` explicite au démarrage `--tray`
  consomme ce premier appel ; `open` affiche ensuite la fenêtre.
- ⚠️ **Limite ouverte** : sans instance résidente, le suivi écran→clavier et
  le minuteur ne sont pas exécutés en continu ; seuls la configuration, le
  niveau clavier et la luminosité sont appliqués immédiatement.
- ⚠️ **Sortie `selfcheck`** toujours en page de code ANSI (accents remplacés
  en redirection).
- ❌ **Non testée** : intégration `cmd.exe`/batch, autres terminaux.

### Ajouts

- **`KeyBacklightSyncCli.exe`** (même source compilée en `/DKEYBACKLIGHTSYNC_CLI`,
  sous-système console) : `status`, `start`, `open`, `quit`, `sync on|off`,
  `mouse on|off`, `timer on|off`, `delay <5..600>`,
  `threshold low|high <0..100>`, `map low|mid|high <0|1|2>`, `level <0|1|2>`,
  `brightness [<0..100>|+N|-N]`, `theme auto|light|dark`, `autostart on|off`,
  `selfcheck`, `help`. Codes de retour 0/1 ; sortie `WriteConsoleW` ou UTF-8
  si redirigée.
- **Rechargement à chaud** : la CLI écrit `HKCU` puis envoie `kMsgReload`
  (`SendMessageTimeout` 3 s) à l'instance résidente ; `ReloadFromRegistry`
  recharge la configuration, met à jour hooks/thème/icône et n'applique le
  clavier que si un réglage lié au clavier a changé. `open`/`quit` utilisent
  `kMsgShow`/`kMsgQuit`.
- **Application directe sans instance résidente** : la CLI lit la luminosité
  (WMI) et applique le niveau clavier (`\\.\EnergyDrv`) ; `start`/`open`
  lancent `KeyBacklightSync.exe` s'il n'est pas démarré.
- `build.cmd` compile les deux exécutables ; `README.md` documente toutes les
  commandes et le fonctionnement.

### Tests effectués

- `help`, commande inconnue (exit 1), argument invalide `delay 3` (exit 1),
  `status` application arrêtée puis en cours (pid), `brightness` lecture.
- `start` (fenêtre masquée, un processus), `open` (fenêtre visible),
  `quit` (processus terminé, fenêtre détruite).
- Instance résidente (masquée) + CLI : `level 2` → clavier 2, `level 0` → 0 ;
  `sync on` → niveau calculé (1 à 40 %) ; `map high 1` + `brightness 65` →
  niveau 1, `map high 2` → niveau 2 ; `threshold low 20/30`, `map low` →
  clavier recalculé à chaud ; `delay 5`, `mouse off/on` (extinction après
  repos, souris ignorée quand l'option est coupée, frappe qui rallume),
  `timer off/on` ; `theme dark/light/auto` (`GuiTheme` 2/1/0) ; `autostart
  off/on` (clé Run supprimée/recréée avec `--tray`) ; capture d'écran après
  CLI : interface mise à jour (thème sombre, seuil 30 %, plage basse niveau 1,
  délai 20 s, mode manuel éteint, souris activée).
- Sans instance résidente : `level 2/0` → clavier 2/0 ; `sync on` → niveau 1 ;
  `map mid 2` → clavier 2 ; `brightness 25` → clavier 0 (`low=0`) ;
  `brightness 40` → clavier 2 (`mid=2`) ; `map mid 1` → clavier 1 ;
  `open` → application visible ; `selfcheck` → exit 0.
- Remarque : pendant les tests, une activité souris/clavier physique réelle a
  ponctuellement rallumé le clavier pendant les phases de repos du minuteur
  (comportement attendu) ; la logique a été revalidée avec `GetLastInputInfo`.
- Configuration utilisateur sauvegardée puis restaurée en fin de tests.

## 2026-12-21 — Remerciements dans la documentation

### ⚠️ Erreurs et problèmes

- Aucun changement de code ; documentation seule (pas de recompilation).

### Documentation

- `README.md` : section **« Remerciements »** (gonwan/ideapad-keyboard-backlight,
  pilote Linux `ideapad-laptop` / Rong Zhang, Pillow).

## 2026-12-21 — Optimisation CPU et mémoire

### ⚠️ Erreurs et problèmes

- ⚠️ **Limite ouverte** : le suivi de luminosité repose sur les événements WMI
  (`__InstanceModificationEvent WITHIN 1`) ; le repli en interrogation toutes
  les 1 s si l'abonnement échoue n'est pas testé en conditions réelles.
- ⚠️ **Mesure** : quantum du compteur processeur Windows (~15,6 ms) ; « 0 ms
  sur 50 s » = moins d'un quantum, pas une mesure à la microseconde près.
- ⚠️ **Abonnement WMI** : ajoute des threads système de notification (6 à 8
  threads affichés selon l'instant) sans coût processeur mesurable.
- ❌ **Non testé** : comportement prolongé (heures) de l'abonnement WMI, veille
  longue durée.

### Changements

- **Luminosité événementielle** : abonnement WMI aux modifications de
  `WmiMonitorBrightness` (réception sur thread WMI, valeur déposée par
  `InterlockedExchange` + message posté) au lieu d'une requête WQL par seconde
  dans le processus ; resynchronisation toutes les 30 s ; repli automatique en
  interrogation 1 s si `ExecNotificationQueryAsync` échoue ou signale une
  erreur (`SetStatus`).
- **Timer dynamique** : plus de tick périodique de 500 ms. Un `SetTimer` unique
  est reprogrammé sur la prochaine échéance utile (fin du délai d'inactivité,
  contrôle thème 10 s, resync WMI 30 s) ; le réveil après extinction par le
  minuteur passe par `kMsgActivity` posté par le hook clavier ou `WM_INPUT`.
- **Thème** : `GuiTheme` n'est plus relu dans le registre en boucle
  (`g.themeMode` en mémoire, mis à jour au clic) ; `WM_SETTINGCHANGE` reste
  immédiat, contrôle de secours toutes les 10 s au lieu de 500 ms.
- **Rafraîchissement** : comparaison d'une structure `UiState` d'entiers (sans
  allocation) au lieu de construire une chaîne d'état à chaque tick ; mise à
  jour des libellés, de l'infobulle et des contrôles uniquement en cas de
  changement réel.
- **Souris** : remplacement du hook global `WH_MOUSE_LL` par l'entrée brute
  `RegisterRawInputDevices` (`RIDEV_INPUTSINK`, `WM_INPUT`), enregistrée
  uniquement si minuteur + option souris actifs ; hook clavier
  `WH_KEYBOARD_LL` installé seulement si le minuteur est actif.
- **Mémoire** : libération des pages résidentes (`SetProcessWorkingSetSize`)
  au masquage de la fenêtre (X) et au démarrage en `--tray`.

### Mesures (IdeaPad Pro 5 16APH8, fenêtre en tray, config 30 s / souris)

| Indicateur | Avant | Après |
|---|---|---|
| CPU sur 30 s (processus) | 171,9 ms (~0,57 % d'un cœur) | 0 ms mesuré (< 1 quantum) |
| CPU sur 20 s suivantes | — | 0 ms mesuré |
| CPU au démarrage (à t+3 s) | 125 ms | 78 ms |
| Working set caché | 22,9 MB | 3,2 MB (1,1 MB après un X→tray) |
| Mémoire privée | 3,34 MB | 2,48 MB |
| Handles | 249 | 209 |

### Tests effectués

- `--selfcheck` : exit 0, 11/11 OK.
- Événements de luminosité (minuteur désactivé) : 65 % → niveau 2, 25 % → 0,
  40 % → 1, 50 % → 1, 40 % → 1 (mise à jour en ≤ ~2 s).
- Minuteur 5 s : repos → niveau 0 ; souris simulée (`mouse_event`, entrée brute)
  → niveau 1 ; repos → niveau 0 ; frappe simulée → niveau 1.
- Interface : bascule thème clair/auto (`GuiTheme` 1/0), interrupteurs souris
  et minuteur (`MouseActivity` 1/0, `TimerEnabled` 1/0), capture d'écran
  contrôlée ; X → fenêtre masquée, processus vivant, working set 20,5 → 1,1 MB ;
  réouverture → visible (5,1 MB).
- Non-régression : configuration utilisateur sauvegardée puis restaurée après
  les tests (minuteur 10 s, souris activée), luminosité écran 40 %, clavier
  niveau 1.

## 2026-12-21 — Prise en compte de l'activité souris

### ⚠️ Erreurs et problèmes

- ⚠️ **Limite ouverte** : le hook souris global ajoute un appel par événement
  souris de la session ; effet non mesuré sur souris 1000 Hz.
- ❌ **Non testé** : souris à très haute fréquence, sessions RDP/verrouillées.

### Ajouts

- Option **« La souris compte comme activité »** dans la carte « Minuteur
  d'extinction » (activée par défaut, réglage `MouseActivity` dans HKCU) :
  hook global `WH_MOUSE_LL` ; mouvements, clics et molette remettent le
  compteur d'inactivité à zéro et rallument le clavier, y compris après une
  extinction par le minuteur.
- Carte « Minuteur d'extinction » agrandie (150 DIP au lieu de 114, fenêtre
  721 DIP de haut) ; sous-titre adapté (« sans frappe ni souris » ou « sans
  frappe »).
- `--selfcheck` : 10 assertions (défauts minuteur + souris comprises).

### Tests effectués

- `MouseActivity=1`, `TimerSeconds=5` : clavier niveau 1 → éteint (niveau 0)
  après 5 s de repos → mouvement de souris simulé (`mouse_event`) → niveau 1.
- Option désactivée via l'interrupteur (`MouseActivity=0`) : repos → niveau 0 ;
  mouvement de souris → reste niveau 0 ; frappe clavier simulée → niveau 1.
- Réactivation de l'option : `MouseActivity=1`, clavier niveau 1.
- `--selfcheck` : exit 0, 10/10 OK ; capture d'écran du thème sombre contrôlée
  (sous-titre non tronqué).

## 2026-12-21 — Version initiale

### ⚠️ Erreurs et problèmes

- ⚠️ **Corrigé — réglage de la luminosité de l'écran sans effet** : l'appel COM
  WMI `WmiSetBrightness` déclenché dans `BN_CLICKED` échouait en
  `0x8001010D` (`RPC_E_CANTCALLOUT_ININPUTSYNCCALL`) lors d'un clic envoyé par
  message synchronisé. → L'écriture est différée par message posté
  (`kMsgApplyBrightness`) et utilise la valeur en attente comme base des clics
  rapprochés.
- ⚠️ **Corrigé — sous-titre tronqué** dans la carte « Clavier (mode manuel) »
  (texte raccourci en « Utilisé quand le suivi est désactivé. »).
- ⚠️ **Limite ouverte** : sortie `--selfcheck` en ANSI (accents perdus en
  redirection).

### Ajouts

- Application Win32/GDI+ (`bin\KeyBacklightSync.exe`) : suivi écran → clavier par
  seuils (défaut 25 / 60 %, niveaux 0 / 1 / 2), réglage direct de la luminosité
  écran (−/+ 5 %), mode manuel clavier, minuteur d'inactivité (5–600 s, pas de
  5 s), démarrage avec Windows, thème Auto/Clair/Sombre et accent système, DPI
  par moniteur, mémorisation de la position.
- Icône de zone de notification : clic gauche = ouvrir, clic droit = menu
  (Ouvrir, Suivi, Minuteur, Luminosité écran 25/50/75/100 %, Rétroéclairage
  clavier, Quitter) ; fermeture de la fenêtre = reste en tray ; instance
  unique ; ré-ajout de l'icône après redémarrage d'explorer (`TaskbarCreated`).
- `--selfcheck` : 9 assertions de logique (mapping, normalisation des seuils,
  bornes du délai) + sonde matérielle en lecture seule.
- Icône `assets\appicon.png` + `src\KeyBacklightSync.ico`, outil
  `tools\make_icon.py`, `build.cmd`, `README.md`, `.gitignore`, `LICENSE`.

### Tests effectués

- `--selfcheck` : exit 0, 9/9 assertions OK ; sonde WMI = 40 % ; sonde
  EnergyDrv = capability `0x7`, niveau 1.
- Interface : captures thème sombre et thème clair (DPI 125 %), bascule
  `Clair`/`Auto` (`GuiTheme` 1 puis 0).
- Correspondance réelle : clics −/+ luminosité (40 → 25 → 20 %, clavier
  niveau 0 ; 20 → 30 → 65 %, clavier niveau 1 puis 2 ; seuils et niveaux
  modifiés → clavier 2/1/0 conformes) ; changement externe de la luminosité
  (WMI direct 65 % → niveau 2, 25 % → niveau 0, 40 % → niveau 1).
- Minuteur : `TimerSeconds=5`, clavier éteint après 5 s de repos (niveau 0,
  état « Éteint (minuteur) »), rallumé à la frappe simulée (niveau 1).
- Mode manuel : suivi désactivé → niveaux 2 puis 1 appliqués ; suivi réactivé
  → niveau calculé restauré.
- Réglages : délai ±5 s, minuteur on/off, clé Run `--tray` créée puis
  supprimée, clavier en mode manuel depuis le menu tray (`SyncEnabled=0`).
- Fenêtre : X = masquée et processus vivant ; `--tray` = masquée au
  démarrage ; 2e exécution = fenêtre rouverte, un seul processus ; menu tray
  « Quitter » = sortie propre et position sauvegardée (`GuiX=300`, `GuiY=200`).
- Réinitialisation après tests : `HKCU\Software\KeyBacklightSync` supprimée,
  clé Run absente, luminosité écran 40 %, clavier niveau 1.

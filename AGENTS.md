# Instructions du projet KeyBacklight Sync

- Toute nouvelle fonctionnalité doit être disponible à la fois dans l'interface graphique (`KeyBacklightSync.exe`, fenêtre et icône de zone de notification) et en ligne de commande (`KeyBacklightSyncCli.exe`, commande ajoutée à l'aide `help`), avec `README.md`/`README.en.md` et `CHANGELOG.md`/`CHANGELOG.en.md` mis à jour dans le même commit (le français fait foi, l'anglais est tenu à jour en parallèle).
- Tester les deux chemins (interface graphique et CLI) avant de livrer : `build.cmd`, `bin\KeyBacklightSyncCli.exe selfcheck`, `tests\smoke-cli.ps1`, `tests\smoke-gui.ps1`.
- La version vient uniquement des tags Git `vX.Y.Z` : `tools\version.ps1` génère `build\Version.generated.h` (`APP_VERSION` en CI, tag local + suffixe `-dev`/`-dirty` sinon). Ne pas éditer ni commiter de numéro de version à la main.
- `build.cmd` utilise la dernière norme C++ supportée (`/std:c++23` ou `/std:c++23preview` sur MSVC récent, repli `/std:c++20`) ; garder les sources compatibles C++20 minimum.
- CI (`.github/workflows/release.yml`) : push sur `main` touchant `src/**`, `build.cmd`, `tests/**`, `tools/**` ou le workflow (et lancement manuel) → build + tests ; release patch automatique taguée `vX.Y.Z` uniquement si `src/**` ou `build.cmd` change (ou lancement manuel) et si la version du binaire correspond ; pull requests → build + tests sans release. Actions épinglées SHA, Dependabot actif.
- `update-check` reste opt-in : uniquement sur action explicite (CLI ou bouton), aucune vérification automatique, aucun téléchargement ni exécution automatique ; toute logique testable doit avoir un test hors ligne.
- Toute logique non triviale ajoute ou étend un test (selfcheck, test unitaire ou script de fumée) exécuté par la CI.
- Ne jamais désinstaller, désactiver ni effacer les données d'une autre application ou d'un réglage utilisateur sans accord explicite ; ne pas supprimer `AGENTS.md`.

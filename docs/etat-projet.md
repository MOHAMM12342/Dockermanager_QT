# État du projet — Docker Manager

## Ce qui a été fait

* **Build & Architecture** : projet CMake (C++17, Qt 6 `Core`, `Gui`, `Widgets`) compilant sans warning, structuré en `headers/`, `sources/`, `forms/` et `docs/`.
* **Modèle de données** :
  * `Resource` (abstraite), `Stack`, `Container`, `Image` (dérivation `FROM` et héritage `ENV`/`EXPOSE`), `Volume`, `Network`.
  * Sous-éléments : `Mount` (`BindMount`, `VolumeMount`, `TmpfsMount`), `PortMapping`, `EnvVar`, `Healthcheck`, `Enums` (`State`, `RestartPolicy`, `Protocol`).
  * `ProjectModel` (`QAbstractItemModel`) avec gestion arborescente et détection des conflits de ports.
* **Façade & Règles de cohérence** : `ProjectFacade` centralisant la création/suppression, le refus de cycles `FROM`, le blocage des suppressions interdites et la gestion d'erreurs.
* **Persistance & Formats** :
  * `JsonIO` : sauvegarde et chargement complet du projet en JSON.
  * `DockerfileIO` : import et export d'images au format `Dockerfile`.
  * `ComposeExporter` : export d'une stack au format `docker-compose.yml`.
* **Moteurs d'exécution (V2 / V3)** :
  * `IContainerRuntime` (interface), `SimulatedRuntime` (simulation avec `QTimer`) et `DockerCliRuntime` (commandes réelles via `QProcess` avec `--docker`).
* **Interface graphique (`MainWindow`)** :
  * Arborescence filtrable (`QTreeView` + `QSortFilterProxyModel`).
  * Panneau de détails complet pour chaque type de ressource (ports, variables d'env, montages, réseaux, healthcheck).
  * Actions Start / Stop / Pause / Unpause, tableau de bord (états, CPU/RAM, conflits de ports), barre d'état et boîte « À propos ».
* **Documentation** : commentaires Doxygen sur les classes, diagrammes UML (`docs/diagramme-classes.puml` et `.uxf`) et explication du code (`docs/explication-code.md`).

---

## Ce qui reste à faire

* **Auteurs** : remplacer `NOM Prénom (à compléter)` dans les `@author` Doxygen et dans la boîte « À propos ».
* **Édition Qt avancée** :
  * Ajouter des `QValidator` pour valider les saisies (ports, sous-réseaux, noms).
  * Extraire un délégué (`ResourceDelegate` / `QStyledItemDelegate`) et éventuellement `QDataWidgetMapper` pour alléger `MainWindow`.
* **Dashboard graphique** : remplacer ou compléter le tableau de bord actuel par des jauges dessinées avec `QPainter` (si souhaité pour la V2).
* **Internationalisation & Préférences** :
  * Traductions dynamiques (`QTranslator`, fichiers `.ts`/`.qm`) et changement de langue à la volée.
  * Sauvegarde des préférences utilisateur (`QSettings`).
* **Finitions & Livraison** :
  * Ajouter une icône d'application (`.qrc` + `setWindowIcon`).
  * Vérifier/supprimer les éventuelles actions placeholders inutilisées.
  * Générer la documentation Doxygen (`Doxyfile`) et préparer l'archive de rendu.

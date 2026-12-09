# Explication du code — Dockermanager (F0)

Ce document explique le rôle de chaque fichier et de chaque bloc de code actuellement implémenté dans `Dockermanager/`.

---

## 1. Vue d'ensemble de l'arborescence

```text
Dockermanager/
├── CMakeLists.txt              # Configuration du build CMake et des cibles Qt 6
├── forms/
│   └── mainwindow.ui           # Interface graphique XML (Qt Designer)
├── headers/
│   └── MainWindow.h            # Déclaration de la fenêtre principale
└── sources/
    ├── main.cpp                # Point d'entrée de l'application
    └── MainWindow.cpp          # Implémentation des comportements de la fenêtre
```

---

## 2. `Dockermanager/CMakeLists.txt`

Ce fichier décrit comment compiler le projet avec CMake :

- **Version minimale et projet** :
  - `cmake_minimum_required(VERSION 3.16)` et `project(Dockermanager VERSION 0.1 LANGUAGES CXX)` définissent le nom du projet et une compatibilité CMake large.
- **Standard C++** :
  - `CMAKE_CXX_STANDARD 17`, `CMAKE_CXX_STANDARD_REQUIRED ON`, `CMAKE_CXX_EXTENSIONS OFF` imposent le C++17 standard sans extensions spécifiques au compilateur.
- **Outils automatiques Qt** :
  - `CMAKE_AUTOMOC ON` : génère automatiquement le code Qt pour `Q_OBJECT` (signaux/slots).
  - `CMAKE_AUTOUIC ON` : génère `ui_mainwindow.h` à partir de `forms/mainwindow.ui`.
  - `CMAKE_AUTORCC ON` : prépare la gestion des fichiers de ressources `.qrc` (icônes, traductions).
  - `CMAKE_INCLUDE_CURRENT_DIR ON` et `CMAKE_EXPORT_COMPILE_COMMANDS ON` : facilitent la résolution des en-têtes générés pour l'IDE (`clangd` / Qt Creator / VS Code).
- **Chemin des formulaires `.ui`** :
  - `CMAKE_AUTOUIC_SEARCH_PATHS` et la propriété `AUTOUIC_SEARCH_PATHS` sur la cible `Dockermanager` indiquent à `uic` de chercher les `.ui` dans `forms/`.
- **Modules Qt 6** :
  - `find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Widgets)` limite les dépendances aux trois modules autorisés par le sujet.
- **Sources et inclusions** :
  - `PROJECT_SOURCES` liste explicitement `sources/main.cpp`, `headers/MainWindow.h`, `sources/MainWindow.cpp` et `forms/mainwindow.ui`.
  - `target_include_directories` ajoute `headers/`, `sources/` et `${CMAKE_CURRENT_BINARY_DIR}/Dockermanager_autogen/include` (où est généré `ui_mainwindow.h`).
- **Avertissements** :
  - `-Wall -Wextra` (GCC/Clang) ou `/W4` (MSVC) pour détecter tout warning dès la compilation.

---

## 3. `Dockermanager/sources/main.cpp`

Point d'entrée C++ de l'application :

1. `QApplication app(argc, argv);` initialise la boucle d'événements et le système graphique Qt Widgets.
2. `app.setApplicationName("Dockermanager")` et `app.setApplicationVersion("0.1")` renseignent les métadonnées de l'application (utiles notamment plus tard pour `QSettings` et la boîte « À propos »).
3. `MainWindow window; window.show();` instancie et affiche la fenêtre principale.
4. `return app.exec();` lance la boucle d'événements Qt jusqu'à la fermeture de la fenêtre.

---

## 4. `Dockermanager/headers/MainWindow.h`

Déclaration de la classe `MainWindow`, qui hérite de `QMainWindow` :

- **Garde d'inclusion** : `#ifndef MAINWINDOW_H` / `#define MAINWINDOW_H` empêche les inclusions multiples.
- **Déclaration anticipée (`Ui::MainWindow`)** : évite d'inclure `ui_mainwindow.h` dans le `.h`, ce qui accélère la compilation.
- **Macro `Q_OBJECT`** : indispensable car la classe déclare un slot (`onPlaceholderAction()`).
- **Constructeur / Destructeur** :
  - `explicit MainWindow(QWidget *parent = nullptr);`
  - `~MainWindow() override;` (défini dans le `.cpp` pour pouvoir détruire `Ui::MainWindow`).
- **Slot privé `onPlaceholderAction()`** : gère provisoirement les actions dont la logique métier sera implémentée dans les prochaines fonctionnalités.
- **Méthodes privées d'organisation** :
  - `setupUiDefaults()` : réglages initiaux des widgets (tailles du splitter, étirement des tableaux).
  - `setupConnections()` : connexions signaux/slots des `QAction`.
  - `setupStatusBar()` : création des labels de la barre d'état.
- **Attributs** :
  - `Ui::MainWindow *ui = nullptr;` : pointeur brut requis par l'intégration Qt Designer (« Go to slot ») dans Qt Creator.
  - `m_countStatusLabel` et `m_modeStatusLabel` : labels affichés dans la barre d'état (gérés par la hiérarchie parent/enfant de Qt).

---

## 5. `Dockermanager/sources/MainWindow.cpp`

Implémentation de la fenêtre principale :

- **Constructeur `MainWindow::MainWindow`** :
  - Alloue `ui(new Ui::MainWindow)` et appelle `ui->setupUi(this)` pour instancier tous les widgets décrits dans `forms/mainwindow.ui`.
  - Appelle ensuite `setupUiDefaults()`, `setupConnections()` et `setupStatusBar()`.
- **Destructeur `MainWindow::~MainWindow()`** :
  - Libère `ui` avec `delete ui;`.
- **Slot `onPlaceholderAction()`** :
  - Récupère l'action émettrice via `qobject_cast<QAction *>(sender())`.
  - Si elle est valide, affiche pendant 3000 ms un message dans la barre d'état (`statusBar()->showMessage(...)`).
- **`setupUiDefaults()`** :
  - Donne une répartition initiale de `320 px` (panneau gauche) / `680 px` (panneau droit) au `QSplitter` (`ui->splitter`).
  - Active `setStretchLastSection(true)` sur les en-têtes des trois tableaux (`portsTable`, `envTable`, `mountsTable`) pour qu'ils occupent toute la largeur disponible.
- **`setupConnections()`** :
  - Regroupe les 11 actions non encore implémentées dans une liste `placeholderActions` et les connecte en boucle à `onPlaceholderAction()` avec la syntaxe moderne `connect(action, &QAction::triggered, ...)`.
  - Connecte `actionQuit` à `QWidget::close` pour fermer la fenêtre.
  - Connecte `actionFocusSearch` à `ui->searchEdit` (`QWidget::setFocus`) pour placer le curseur dans la barre de recherche (`Ctrl+F`).
  - Connecte `actionResetLayout` à une lambda qui rétablit les proportions `{320, 680}` du splitter.
- **`setupStatusBar()`** :
  - Ajoute `m_countStatusLabel` (« `0 éléments` ») à gauche via `addWidget()`.
  - Ajoute `m_modeStatusLabel` (« `Mode : hors ligne` ») à droite via `addPermanentWidget()`.

---

## 6. `Dockermanager/forms/mainwindow.ui`

Fichier XML éditable dans Qt Designer définissant la structure visuelle :

- **Fenêtre (`MainWindow`)** : taille par défaut `1000 × 650`, titre `Dockermanager`.
- **Zone centrale (`centralwidget`)** : contient un `QSplitter` horizontal (`splitter`) séparant :
  - **Panneau gauche (`leftPanel`)** :
    - `searchEdit` (`QLineEdit`) : champ de recherche avec texte indicatif `"Rechercher..."` et bouton d'effacement (`clearButtonEnabled`).
    - `treeView` (`QTreeView`) : vue arborescente (en-tête masqué) qui accueillera plus tard `ProjectModel` / `QSortFilterProxyModel`.
  - **Panneau droit (`detailsPanel`)** :
    - `generalBox` (`QGroupBox`) avec un `QFormLayout` : `nameEdit` (`QLineEdit` en lecture seule), `imageCombo` (`QComboBox` désactivée), `stateValueLabel` (`QLabel`).
    - `detailsTabs` (`QTabWidget`) avec 3 onglets :
      - `Ports` (`portsTable` : colonnes `Hôte`, `Conteneur`, `Protocole`)
      - `Variables` (`envTable` : colonnes `Clé`, `Valeur`, `Source`)
      - `Mounts` (`mountsTable` : colonnes `Type`, `Source`, `Cible`, `Lecture seule`)
    - `inheritedLabel` (`QLabel` grisé) : zone d'information pour les propriétés héritées d'une image mère.
- **Barre de menus (`menubar`)** : 5 menus (`&Fichier`, `&Édition`, `&Image`, `&Affichage`, `Aid&e`).
- **Barre d'outils (`mainToolBar`)** : fixe (`movable=false`), regroupant les actions principales (`Nouveau`, `Ouvrir`, `Enregistrer`, `Ajouter`, `Supprimer`, `Dériver une image`, `À propos`).
- **Barre d'état (`statusbar`)** : complétée dynamiquement dans `MainWindow::setupStatusBar()`.
- **Actions (`QAction`)** : 14 actions nommées (`actionNew`, `actionOpen`, `actionSave`, `actionSaveAs`, `actionImportDockerfile`, `actionExportDockerfile`, `actionExportCompose`, `actionQuit`, `actionAddResource`, `actionRemoveResource`, `actionFocusSearch`, `actionDeriveImage`, `actionResetLayout`, `actionAbout`) avec leurs raccourcis clavier standard.

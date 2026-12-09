#include "MainWindow.h"
#include "ui_mainwindow.h"

#include "Container.h"
#include "Image.h"
#include "Mount.h"
#include "Network.h"
#include "ProjectFacade.h"
#include "ProjectModel.h"
#include "Stack.h"
#include "SubElements.h"
#include "Volume.h"

#include <QAction>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QRegularExpressionValidator>
#include <QSet>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QSplitter>
#include <QStatusBar>
#include <QStyle>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>

#include <algorithm>
#include <vector>

namespace {

/// Pages du QStackedWidget « detailsStack » (dans l'ordre du fichier .ui).
enum DetailPage { EmptyPage = 0, StackPage, ContainerPage, ImagePage, VolumePage, NetworkPage };

/// Rôle stockant l'adresse de l'objet (EnvVar*) représenté par une ligne.
constexpr int PtrRole = Qt::UserRole;
/// Rôle stockant l'identifiant d'une ressource dans les listes et tableaux.
constexpr int IdRole = Qt::UserRole + 1;

QTableWidgetItem *makeItem(const QVariant &value, bool editable = true)
{
    auto *item = new QTableWidgetItem;
    item->setData(Qt::EditRole, value);
    if (!editable) {
        item->setFlags(item->flags() & ~Qt::ItemIsEditable);
    }
    return item;
}

QString statsText(const Container *container)
{
    if (container->state() != State::Running && container->state() != State::Paused) {
        return QStringLiteral("—");
    }
    return MainWindow::tr("CPU %1 %  —  mémoire %2 Mo")
        .arg(container->cpu(), 0, 'f', 1)
        .arg(container->memory(), 0, 'f', 0);
}

QString stateStyle(State state)
{
    switch (state) {
    case State::Running:
        return QStringLiteral("color: rgb(0,130,0); font-weight: bold;");
    case State::Paused:
        return QStringLiteral("color: rgb(200,120,0); font-weight: bold;");
    case State::Stopped:
        return QStringLiteral("color: gray; font-weight: bold;");
    case State::Created:
        break;
    }
    return QStringLiteral("font-weight: bold;");
}

QString portsToText(const QList<int> &ports)
{
    QStringList parts;
    for (int port : ports) {
        parts.append(QString::number(port));
    }
    return parts.isEmpty() ? QStringLiteral("—") : parts.join(QStringLiteral(", "));
}

/// Image (parmi @p base et ses ancêtres) qui définit la valeur effective de @p key.
QString definingImage(const Image *base, const QString &key)
{
    if (base == nullptr) {
        return {};
    }
    for (const EnvVar *var : base->effectiveEnv()) {
        if (var->key() == key) {
            const Image *owner = base->ownerOf(var);
            return owner != nullptr ? owner->displayName() : QString();
        }
    }
    return {};
}

} // namespace

// =========================================================== Construction

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , facade(new ProjectFacade(this))
{
    ui->setupUi(this); // connecte aussi on_actionAddResource_triggered (connectSlotsByName)
    setupUiDefaults();
    setupConnections();
    setupStatusBar();
    refreshDashboard();
    updateActions();
    refreshDetails();
    setWindowTitle(QStringLiteral("Dockermanager[*]"));
}

MainWindow::~MainWindow()
{
    delete ui; // Nécessaire pour le pointeur brut Ui::MainWindow attendu par Qt Designer
}

void MainWindow::setupUiDefaults()
{
    // Arborescence : modèle du projet filtré par la recherche
    auto *filter = new QSortFilterProxyModel(this);
    filter->setSourceModel(model());
    filter->setFilterRole(ProjectModel::SearchRole);
    filter->setFilterCaseSensitivity(Qt::CaseInsensitive);
    filter->setRecursiveFilteringEnabled(true);
    filter->setAutoAcceptChildRows(true);
    ui->treeView->setModel(filter);
    ui->treeView->expandAll();

    ui->splitter->setSizes({320, 780});
    ui->detailsStack->setCurrentIndex(EmptyPage);
    for (QTableWidget *table :
         {ui->portsTable, ui->envTable, ui->mountsTable, ui->imageEnvTable, ui->dashboardTable}) {
        table->horizontalHeader()->setStretchLastSection(true);
        table->verticalHeader()->setVisible(false);
    }
    resizeDocks({ui->dashboardDock}, {170}, Qt::Vertical);

    ui->restartCombo->addItem(toString(RestartPolicy::No), static_cast<int>(RestartPolicy::No));
    ui->restartCombo->addItem(toString(RestartPolicy::Always), static_cast<int>(RestartPolicy::Always));
    ui->restartCombo->addItem(toString(RestartPolicy::OnFailure), static_cast<int>(RestartPolicy::OnFailure));
    ui->volumeDriverCombo->addItems({QStringLiteral("local"), QStringLiteral("nfs")});
    ui->networkDriverCombo->addItems({QStringLiteral("bridge"), QStringLiteral("host"), QStringLiteral("overlay"),
                                      QStringLiteral("macvlan"), QStringLiteral("none")});

    // Validateurs : la saisie invalide est bloquée directement dans le champ
    const QRegularExpression nameRe(QStringLiteral("[A-Za-z0-9][A-Za-z0-9_.-]*"));
    for (QLineEdit *edit : {ui->stackNameEdit, ui->containerNameEdit, ui->volumeNameEdit, ui->networkNameEdit}) {
        edit->setValidator(new QRegularExpressionValidator(nameRe, edit));
    }
    ui->imageRepoEdit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[a-z0-9]+([._/-][a-z0-9]+)*")), ui->imageRepoEdit));
    ui->imageTagEdit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[A-Za-z0-9_][A-Za-z0-9_.-]{0,127}")), ui->imageTagEdit));
    ui->networkSubnetEdit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("(\\d{1,3}\\.){3}\\d{1,3}/\\d{1,2}")), ui->networkSubnetEdit));
    ui->imageExposeEdit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("\\s*(\\d{1,5}\\s*(,\\s*\\d{1,5}\\s*)*)?")), ui->imageExposeEdit));

    // Icônes standard de Qt
    QStyle *s = style();
    ui->actionNew->setIcon(s->standardIcon(QStyle::SP_FileIcon));
    ui->actionOpen->setIcon(s->standardIcon(QStyle::SP_DialogOpenButton));
    ui->actionSave->setIcon(s->standardIcon(QStyle::SP_DialogSaveButton));
    ui->actionAddResource->setIcon(s->standardIcon(QStyle::SP_FileDialogNewFolder));
    ui->actionRemoveResource->setIcon(s->standardIcon(QStyle::SP_TrashIcon));
    ui->actionDeriveImage->setIcon(s->standardIcon(QStyle::SP_ArrowDown));
    ui->actionStart->setIcon(s->standardIcon(QStyle::SP_MediaPlay));
    ui->actionStop->setIcon(s->standardIcon(QStyle::SP_MediaStop));
    ui->actionPause->setIcon(s->standardIcon(QStyle::SP_MediaPause));
    ui->actionUnpause->setIcon(s->standardIcon(QStyle::SP_MediaSeekForward));
    ui->actionAbout->setIcon(s->standardIcon(QStyle::SP_MessageBoxInformation));

    // « Ajouter » : clic = ajout contextuel, flèche = choix du type
    auto *addMenu = new QMenu(this);
    const QList<QPair<QString, QString>> kinds = {{tr("Stack"), QStringLiteral("stack")},
                                                  {tr("Conteneur"), QStringLiteral("container")},
                                                  {tr("Image"), QStringLiteral("image")},
                                                  {tr("Volume"), QStringLiteral("volume")},
                                                  {tr("Réseau"), QStringLiteral("network")}};
    for (const auto &kind : kinds) {
        const QString key = kind.second;
        connect(addMenu->addAction(kind.first), &QAction::triggered, this, [this, key]() { addResource(key); });
    }
    ui->actionAddResource->setMenu(addMenu);
    ui->actionAddResource->setShortcut(QKeySequence(Qt::Key_Insert));
    if (auto *button = qobject_cast<QToolButton *>(ui->mainToolBar->widgetForAction(ui->actionAddResource))) {
        button->setPopupMode(QToolButton::MenuButtonPopup);
    }

    // Menu d'ajout de montage
    auto *mountMenu = new QMenu(this);
    connect(mountMenu->addAction(tr("Bind (dossier de l'hôte)")), &QAction::triggered, this,
            [this]() { addMount(QStringLiteral("bind")); });
    connect(mountMenu->addAction(tr("Volume du projet")), &QAction::triggered, this,
            [this]() { addMount(QStringLiteral("volume")); });
    connect(mountMenu->addAction(tr("Tmpfs (mémoire)")), &QAction::triggered, this,
            [this]() { addMount(QStringLiteral("tmpfs")); });
    ui->addMountButton->setMenu(mountMenu);
    ui->addMountButton->setPopupMode(QToolButton::InstantPopup);

    // Boutons de contrôle du conteneur = actions du menu « Conteneur »
    ui->startButton->setDefaultAction(ui->actionStart);
    ui->stopButton->setDefaultAction(ui->actionStop);
    ui->pauseButton->setDefaultAction(ui->actionPause);
    ui->unpauseButton->setDefaultAction(ui->actionUnpause);

    // Menu contextuel de l'arbre ; « Suppr » n'agit que lorsque l'arbre a le focus
    auto *separator1 = new QAction(this);
    separator1->setSeparator(true);
    auto *separator2 = new QAction(this);
    separator2->setSeparator(true);
    ui->treeView->setContextMenuPolicy(Qt::ActionsContextMenu);
    ui->treeView->addActions({ui->actionAddResource, ui->actionRemoveResource, separator1, ui->actionDeriveImage,
                              separator2, ui->actionStart, ui->actionStop, ui->actionPause, ui->actionUnpause});
    ui->actionRemoveResource->setShortcutContext(Qt::WidgetWithChildrenShortcut);

    ui->menuView->addAction(ui->dashboardDock->toggleViewAction());
}

void MainWindow::setupConnections()
{
    // --- Menu Fichier ---
    connect(ui->actionNew, &QAction::triggered, this, [this]() {
        model()->clear();
        setWindowFilePath(QString());
        setWindowTitle(QStringLiteral("Dockermanager[*]"));
        setWindowModified(false);
    });
    connect(ui->actionOpen, &QAction::triggered, this, &MainWindow::openProject);
    connect(ui->actionSave, &QAction::triggered, this, [this]() { saveProject(false); });
    connect(ui->actionSaveAs, &QAction::triggered, this, [this]() { saveProject(true); });
    connect(ui->actionLoadExample, &QAction::triggered, this, [this]() {
        model()->loadDemo();
        showInfo(tr("Projet d'exemple chargé."));
    });
    connect(ui->actionImportDockerfile, &QAction::triggered, this, &MainWindow::importDockerfile);
    connect(ui->actionExportDockerfile, &QAction::triggered, this, &MainWindow::exportDockerfile);
    connect(ui->actionExportCompose, &QAction::triggered, this, &MainWindow::exportCompose);
    connect(ui->actionQuit, &QAction::triggered, this, &QWidget::close);

    // --- Édition / Image / Conteneur / Affichage / Aide ---
    connect(ui->actionRemoveResource, &QAction::triggered, this, [this]() {
        Resource *resource = currentResource();
        if (resource == nullptr) {
            return;
        }
        const QString name = resource->displayName();
        if (facade->remove(resource)) {
            showInfo(tr("« %1 » supprimé.").arg(name));
        }
    });
    connect(ui->actionFocusSearch, &QAction::triggered, this, [this]() {
        ui->searchEdit->setFocus();
        ui->searchEdit->selectAll();
    });
    connect(ui->actionDeriveImage, &QAction::triggered, this, [this]() {
        Image *parent = currentImage();
        if (parent == nullptr) {
            return;
        }
        if (Image *child = facade->createImage(uniqueName(parent->repository() + QStringLiteral("-derivee")),
                                               QStringLiteral("latest"), parent)) {
            selectResource(child);
            showInfo(tr("Image dérivée de « %1 » : ENV et EXPOSE sont hérités.").arg(parent->displayName()));
        }
    });
    connect(ui->actionStart, &QAction::triggered, this, &MainWindow::onStartStop);
    connect(ui->actionStop, &QAction::triggered, this, &MainWindow::onStartStop);
    connect(ui->actionPause, &QAction::triggered, this, [this]() { facade->pause(currentContainer()); });
    connect(ui->actionUnpause, &QAction::triggered, this, [this]() { facade->unpause(currentContainer()); });
    connect(ui->actionResetLayout, &QAction::triggered, this, [this]() {
        ui->splitter->setSizes({320, 780});
        ui->dashboardDock->setFloating(false);
        ui->dashboardDock->show();
        resizeDocks({ui->dashboardDock}, {170}, Qt::Vertical);
    });
    connect(ui->actionAbout, &QAction::triggered, this, &MainWindow::onAbout);

    // --- Arbre et recherche ---
    connect(ui->searchEdit, &QLineEdit::textChanged, this, &MainWindow::onSearch);
    connect(ui->treeView->selectionModel(), &QItemSelectionModel::currentChanged, this, [this]() {
        refreshDetails();
        updateActions();
    });
    connect(proxy(), &QAbstractItemModel::rowsInserted, this,
            [this](const QModelIndex &parent) { ui->treeView->expand(parent); });

    // --- Façade et modèle → vue ---
    connect(facade, &ProjectFacade::errorOccurred, this, &MainWindow::onError);
    connect(model(), &ProjectModel::resourceChanged, this, &MainWindow::scheduleRefresh);
    connect(model(), &ProjectModel::statsChanged, this, &MainWindow::updateDashboardRow);
    connect(model(), &ProjectModel::projectChanged, this, [this]() {
        m_countStatusLabel->setText(tr("%1 élément(s)").arg(model()->resourceCount()));
        refreshDashboard();
        updateActions();
        setWindowModified(true);
    });
    connect(model(), &QAbstractItemModel::modelReset, this, [this]() {
        ui->treeView->expandAll();
        refreshDetails();
        updateActions();
    });

    // --- Champs du panneau de détails ---
    for (QLineEdit *edit : {ui->stackNameEdit, ui->containerNameEdit, ui->volumeNameEdit, ui->networkNameEdit,
                            ui->imageRepoEdit}) {
        connect(edit, &QLineEdit::editingFinished, this, [this, edit]() { renameCurrent(edit->text()); });
    }
    connect(ui->imageCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        Container *c = currentContainer();
        if (c == nullptr || index < 0) {
            return;
        }
        c->setImage(static_cast<Image *>(model()->findById(ui->imageCombo->itemData(index).toString())));
        model()->notifyChanged(c);
    });
    connect(ui->restartCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        Container *c = currentContainer();
        if (c == nullptr || index < 0) {
            return;
        }
        c->setRestartPolicy(static_cast<RestartPolicy>(ui->restartCombo->itemData(index).toInt()));
        model()->notifyChanged(c);
    });
    connect(ui->portsTable, &QTableWidget::itemChanged, this, &MainWindow::onPortEdited);
    connect(ui->envTable, &QTableWidget::itemChanged, this,
            [this](QTableWidgetItem *item) { onEnvEdited(ui->envTable, item); });
    connect(ui->imageEnvTable, &QTableWidget::itemChanged, this,
            [this](QTableWidgetItem *item) { onEnvEdited(ui->imageEnvTable, item); });
    connect(ui->mountsTable, &QTableWidget::itemChanged, this, &MainWindow::onMountEdited);
    connect(ui->networksList, &QListWidget::itemChanged, this, &MainWindow::onNetworkToggled);
    connect(ui->healthEnabledCheck, &QCheckBox::toggled, this, &MainWindow::onHealthcheckEdited);
    connect(ui->healthCommandEdit, &QLineEdit::editingFinished, this, &MainWindow::onHealthcheckEdited);
    connect(ui->healthIntervalSpin, &QSpinBox::valueChanged, this, &MainWindow::onHealthcheckEdited);

    connect(ui->addPortButton, &QToolButton::clicked, this, &MainWindow::addPort);
    connect(ui->removePortButton, &QToolButton::clicked, this, [this]() {
        if (Container *c = currentContainer()) {
            c->removePort(ui->portsTable->currentRow());
            model()->notifyChanged(c);
        }
    });
    connect(ui->addEnvButton, &QToolButton::clicked, this, [this]() { addEnvVar(ui->envTable); });
    connect(ui->removeEnvButton, &QToolButton::clicked, this, [this]() { removeEnvVar(ui->envTable); });
    connect(ui->addImageEnvButton, &QToolButton::clicked, this, [this]() { addEnvVar(ui->imageEnvTable); });
    connect(ui->removeImageEnvButton, &QToolButton::clicked, this, [this]() { removeEnvVar(ui->imageEnvTable); });
    connect(ui->removeMountButton, &QToolButton::clicked, this, [this]() {
        if (Container *c = currentContainer()) {
            c->removeMount(ui->mountsTable->currentRow());
            model()->notifyChanged(c);
        }
    });

    connect(ui->imageTagEdit, &QLineEdit::editingFinished, this, [this]() {
        Image *image = currentImage();
        const QString tag = ui->imageTagEdit->text().trimmed();
        if (image != nullptr && tag != image->tag()) {
            image->setTag(tag);
            model()->notifyChanged(image);
        }
    });
    connect(ui->imageParentCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        Image *image = currentImage();
        if (image == nullptr || index < 0) {
            return;
        }
        auto *parent = static_cast<Image *>(model()->findById(ui->imageParentCombo->itemData(index).toString()));
        if (!facade->setImageParent(image, parent)) {
            scheduleRefresh();
        }
    });
    connect(ui->imageExposeEdit, &QLineEdit::editingFinished, this, [this]() {
        Image *image = currentImage();
        if (image == nullptr) {
            return;
        }
        QList<int> ports;
        for (const QString &part : ui->imageExposeEdit->text().split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const int port = part.trimmed().toInt();
            if (port < 1 || port > 65535) {
                onError(tr("Port invalide : %1 (1 à 65535).").arg(part.trimmed()));
                scheduleRefresh();
                return;
            }
            if (!ports.contains(port)) {
                ports.append(port);
            }
        }
        if (ports != image->exposedPorts()) {
            image->setExposedPorts(ports);
            model()->notifyChanged(image);
        }
    });

    connect(ui->volumeDriverCombo, &QComboBox::currentTextChanged, this, [this](const QString &driver) {
        Resource *r = currentResource();
        if (r != nullptr && r->kind() == Resource::Kind::Volume) {
            static_cast<Volume *>(r)->setDriver(driver);
        }
    });
    connect(ui->networkDriverCombo, &QComboBox::currentTextChanged, this, [this](const QString &driver) {
        Resource *r = currentResource();
        if (r != nullptr && r->kind() == Resource::Kind::Network) {
            static_cast<Network *>(r)->setDriver(driver);
        }
    });
    connect(ui->networkSubnetEdit, &QLineEdit::editingFinished, this, [this]() {
        Resource *r = currentResource();
        if (r == nullptr || r->kind() != Resource::Kind::Network) {
            return;
        }
        auto *network = static_cast<Network *>(r);
        const QString subnet = ui->networkSubnetEdit->text().trimmed();
        if (subnet == network->subnet()) {
            return;
        }
        if (!subnet.isEmpty() && !Network::isValidCidr(subnet)) {
            onError(tr("Sous-réseau invalide : « %1 » (format attendu : 172.20.0.0/16).").arg(subnet));
            scheduleRefresh();
            return;
        }
        network->setSubnet(subnet);
        model()->notifyChanged(network);
    });

    // Tableau de bord : double-clic → sélectionne le conteneur
    connect(ui->dashboardTable, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (QTableWidgetItem *item = ui->dashboardTable->item(row, 0)) {
            selectResource(model()->findById(item->data(IdRole).toString()));
        }
    });
}

void MainWindow::setupStatusBar()
{
    m_countStatusLabel = new QLabel(tr("%1 élément(s)").arg(model()->resourceCount()), this);
    m_modeStatusLabel = new QLabel(tr("Mode : %1").arg(facade->runtimeName()), this);

    statusBar()->addWidget(m_countStatusLabel);
    statusBar()->addPermanentWidget(m_modeStatusLabel);
}

// ================================================================ Slots

void MainWindow::onPlaceholderAction()
{
    auto *action = qobject_cast<QAction *>(sender());
    if (action == nullptr) {
        return;
    }
    statusBar()->showMessage(tr("Action sélectionnée : %1 (à implémenter)").arg(action->text()), 3000);
}

void MainWindow::on_actionAddResource_triggered()
{
    // Catégorie (racine de l'arbre) de la sélection courante
    QModelIndex top = ui->treeView->currentIndex();
    while (top.parent().isValid()) {
        top = top.parent();
    }
    const int category = top.isValid() ? proxy()->mapToSource(top).row() : ProjectModel::Stacks;
    switch (category) {
    case ProjectModel::Images:
        addResource(QStringLiteral("image"));
        break;
    case ProjectModel::Volumes:
        addResource(QStringLiteral("volume"));
        break;
    case ProjectModel::Networks:
        addResource(QStringLiteral("network"));
        break;
    default:
        addResource(currentStack() != nullptr ? QStringLiteral("container") : QStringLiteral("stack"));
        break;
    }
}

void MainWindow::onSearch(const QString &text)
{
    proxy()->setFilterFixedString(text.trimmed());
    ui->treeView->expandAll();
}

void MainWindow::onStartStop()
{
    Container *c = currentContainer();
    if (c == nullptr) {
        return;
    }
    if (c->state() == State::Running || c->state() == State::Paused) {
        facade->stop(c);
    } else {
        facade->start(c);
    }
}

void MainWindow::onError(const QString &msg)
{
    statusBar()->showMessage(tr("Erreur : %1").arg(msg), 6000);
}

// ================================================================ Accès

ProjectModel *MainWindow::model() const
{
    return facade->getModel();
}

QSortFilterProxyModel *MainWindow::proxy() const
{
    return qobject_cast<QSortFilterProxyModel *>(ui->treeView->model());
}

Resource *MainWindow::currentResource() const
{
    return model()->resourceFromIndex(proxy()->mapToSource(ui->treeView->currentIndex()));
}

Container *MainWindow::currentContainer() const
{
    Resource *r = currentResource();
    return r != nullptr && r->kind() == Resource::Kind::Container ? static_cast<Container *>(r) : nullptr;
}

Image *MainWindow::currentImage() const
{
    Resource *r = currentResource();
    return r != nullptr && r->kind() == Resource::Kind::Image ? static_cast<Image *>(r) : nullptr;
}

Stack *MainWindow::currentStack() const
{
    Resource *r = currentResource();
    if (r != nullptr && r->kind() == Resource::Kind::Stack) {
        return static_cast<Stack *>(r);
    }
    if (Container *c = currentContainer()) {
        return model()->stackOf(c);
    }
    return nullptr;
}

void MainWindow::selectResource(Resource *resource)
{
    const QModelIndex source = model()->indexOf(resource);
    if (!source.isValid()) {
        return;
    }
    QModelIndex index = proxy()->mapFromSource(source);
    if (!index.isValid()) { // élément masqué par la recherche
        ui->searchEdit->clear();
        index = proxy()->mapFromSource(source);
    }
    ui->treeView->setCurrentIndex(index);
    ui->treeView->scrollTo(index);
}

// ==================================================== Panneau de détails

void MainWindow::scheduleRefresh()
{
    // Différé : on ne reconstruit pas un tableau pendant le traitement de son propre signal.
    QTimer::singleShot(0, this, &MainWindow::refreshDetails);
}

void MainWindow::refreshDetails()
{
    // Les widgets ne doivent pas renvoyer de signaux pendant qu'on les remplit.
    const QList<QObject *> inputs = {
        ui->stackNameEdit,  ui->containerNameEdit, ui->imageCombo,        ui->restartCombo,
        ui->portsTable,     ui->envTable,          ui->mountsTable,       ui->networksList,
        ui->healthEnabledCheck, ui->healthCommandEdit, ui->healthIntervalSpin, ui->imageRepoEdit,
        ui->imageTagEdit,   ui->imageParentCombo,  ui->imageEnvTable,     ui->imageExposeEdit,
        ui->volumeNameEdit, ui->volumeDriverCombo, ui->networkNameEdit,   ui->networkDriverCombo,
        ui->networkSubnetEdit};
    std::vector<QSignalBlocker> blockers;
    blockers.reserve(static_cast<std::size_t>(inputs.size()));
    for (QObject *input : inputs) {
        blockers.emplace_back(input);
    }

    Resource *resource = currentResource();
    if (resource == nullptr) {
        ui->detailsStack->setCurrentIndex(EmptyPage);
        return;
    }
    switch (resource->kind()) {
    case Resource::Kind::Stack:
        showStack(static_cast<Stack *>(resource));
        break;
    case Resource::Kind::Container:
        showContainer(static_cast<Container *>(resource));
        break;
    case Resource::Kind::Image:
        showImage(static_cast<Image *>(resource));
        break;
    case Resource::Kind::Volume:
        showVolume(static_cast<Volume *>(resource));
        break;
    case Resource::Kind::Network:
        showNetwork(static_cast<Network *>(resource));
        break;
    }
}

void MainWindow::showStack(Stack *stack)
{
    ui->detailsStack->setCurrentIndex(StackPage);
    ui->stackNameEdit->setText(stack->getName());
    QStringList names;
    for (const Container *c : stack->containers()) {
        names.append(c->getName());
    }
    ui->stackCountValue->setText(
        names.isEmpty() ? tr("aucun") : QStringLiteral("%1 : %2").arg(names.size()).arg(names.join(QStringLiteral(", "))));
}

void MainWindow::showContainer(Container *container)
{
    ui->detailsStack->setCurrentIndex(ContainerPage);
    ui->containerNameEdit->setText(container->getName());

    ui->imageCombo->clear();
    for (const Image *image : model()->images()) {
        ui->imageCombo->addItem(image->displayName(), image->getId());
    }
    ui->imageCombo->setCurrentIndex(
        container->image() != nullptr ? ui->imageCombo->findData(container->image()->getId()) : -1);
    ui->restartCombo->setCurrentIndex(ui->restartCombo->findData(static_cast<int>(container->restartPolicy())));
    ui->stateValueLabel->setText(toString(container->state()));
    ui->stateValueLabel->setStyleSheet(stateStyle(container->state()));
    ui->statsValueLabel->setText(statsText(container));

    // Ports (en rouge si le port hôte est déjà pris)
    const QList<PortMapping *> &ports = container->ports();
    ui->portsTable->setRowCount(static_cast<int>(ports.size()));
    for (int row = 0; row < ports.size(); ++row) {
        const PortMapping *port = ports.at(row);
        ui->portsTable->setItem(row, 0, makeItem(port->hostPort()));
        ui->portsTable->setItem(row, 1, makeItem(port->containerPort()));
        ui->portsTable->setItem(row, 2, makeItem(toString(port->protocol())));
        ui->portsTable->item(row, 2)->setToolTip(tr("TCP ou UDP"));
        if (model()->hasPortConflict(port->hostPort(), port->protocol())) {
            for (int col = 0; col < 3; ++col) {
                ui->portsTable->item(row, col)->setBackground(QColor(255, 205, 205));
                ui->portsTable->item(row, col)->setToolTip(tr("Port hôte déjà utilisé par un autre conteneur"));
            }
        }
    }

    fillEnvTable(ui->envTable, container, nullptr);

    // Montages
    const QList<Mount *> &mounts = container->mounts();
    ui->mountsTable->setRowCount(static_cast<int>(mounts.size()));
    for (int row = 0; row < mounts.size(); ++row) {
        const Mount *mount = mounts.at(row);
        ui->mountsTable->setItem(row, 0, makeItem(mount->kind(), false));
        auto *sourceItem = makeItem(mount->source());
        if (mount->kind() == QLatin1String("volume")) {
            QStringList names;
            for (const Volume *v : model()->volumes()) {
                names.append(v->getName());
            }
            sourceItem->setToolTip(tr("Nom d'un volume du projet : %1").arg(names.join(QStringLiteral(", "))));
        } else if (mount->kind() == QLatin1String("tmpfs")) {
            sourceItem->setToolTip(tr("Taille en Mo"));
        } else {
            sourceItem->setToolTip(tr("Chemin sur l'hôte"));
        }
        ui->mountsTable->setItem(row, 1, sourceItem);
        ui->mountsTable->setItem(row, 2, makeItem(mount->target()));
        auto *readOnlyItem = new QTableWidgetItem;
        if (mount->kind() == QLatin1String("tmpfs")) {
            readOnlyItem->setFlags(Qt::ItemIsEnabled);
            readOnlyItem->setText(QStringLiteral("—"));
        } else {
            readOnlyItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
            readOnlyItem->setCheckState(mount->isReadOnly() ? Qt::Checked : Qt::Unchecked);
        }
        ui->mountsTable->setItem(row, 3, readOnlyItem);
    }

    // Réseaux
    ui->networksList->clear();
    const QList<Network *> networks = model()->networks();
    if (networks.isEmpty()) {
        auto *item = new QListWidgetItem(tr("Aucun réseau dans le projet (Ajouter → Réseau)"), ui->networksList);
        item->setFlags(Qt::NoItemFlags);
    }
    for (const Network *network : networks) {
        const QString text = network->subnet().isEmpty()
                                 ? network->getName()
                                 : QStringLiteral("%1  (%2)").arg(network->getName(), network->subnet());
        auto *item = new QListWidgetItem(text, ui->networksList);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        item->setCheckState(container->isAttachedTo(network) ? Qt::Checked : Qt::Unchecked);
        item->setData(IdRole, network->getId());
    }

    // Healthcheck (0..1)
    const Healthcheck *health = container->healthcheck();
    ui->healthEnabledCheck->setChecked(health != nullptr);
    ui->healthCommandEdit->setText(health != nullptr ? health->command() : QString());
    ui->healthIntervalSpin->setValue(health != nullptr ? health->intervalSec() : 30);
    ui->healthCommandEdit->setEnabled(health != nullptr);
    ui->healthIntervalSpin->setEnabled(health != nullptr);
}

void MainWindow::fillEnvTable(QTableWidget *table, Container *container, Image *image)
{
    // Base dont on hérite : l'image du conteneur, ou le parent de l'image
    const Image *base = container != nullptr ? container->image() : image->parent();
    const QList<EnvVar *> effective = container != nullptr ? container->effectiveEnv() : image->effectiveEnv();
    const QList<EnvVar *> &local = container != nullptr ? container->env() : image->env();
    const QString localName = container != nullptr ? tr("conteneur") : tr("cette image");

    table->setRowCount(static_cast<int>(effective.size()));
    for (int row = 0; row < effective.size(); ++row) {
        EnvVar *var = effective.at(row);
        const bool isLocal = local.contains(var);
        const QString inherited = definingImage(base, var->key());

        QString source;
        if (isLocal && !inherited.isEmpty()) {
            source = tr("%1 (surcharge %2)").arg(localName, inherited);
        } else if (isLocal) {
            source = localName;
        } else {
            source = tr("hérité de %1").arg(inherited);
        }

        auto *keyItem = makeItem(var->key(), isLocal);
        keyItem->setData(PtrRole, QVariant::fromValue(reinterpret_cast<quintptr>(var)));
        auto *valueItem = makeItem(var->value(), isLocal);
        auto *sourceItem = makeItem(source, false);
        if (!isLocal) {
            for (QTableWidgetItem *item : {keyItem, valueItem, sourceItem}) {
                item->setForeground(Qt::gray);
                item->setToolTip(tr("Variable héritée : sélectionnez-la puis « + » pour la surcharger."));
            }
        }
        table->setItem(row, 0, keyItem);
        table->setItem(row, 1, valueItem);
        table->setItem(row, 2, sourceItem);
    }
}

void MainWindow::showImage(Image *image)
{
    ui->detailsStack->setCurrentIndex(ImagePage);
    ui->imageRepoEdit->setText(image->repository());
    ui->imageTagEdit->setText(image->tag());

    ui->imageParentCombo->clear();
    ui->imageParentCombo->addItem(tr("(aucune)"), QString());
    for (const Image *other : model()->images()) {
        if (other != image) {
            ui->imageParentCombo->addItem(other->displayName(), other->getId());
        }
    }
    ui->imageParentCombo->setCurrentIndex(
        image->parent() != nullptr ? ui->imageParentCombo->findData(image->parent()->getId()) : 0);

    QStringList usage;
    for (const Container *c : model()->allContainers()) {
        if (c->image() == image) {
            usage.append(tr("conteneur %1").arg(c->getName()));
        }
    }
    for (const Image *child : image->getChildren()) {
        usage.append(tr("image %1").arg(child->displayName()));
    }
    ui->imageUsageValue->setText(usage.isEmpty() ? tr("rien") : usage.join(QStringLiteral(", ")));

    fillEnvTable(ui->imageEnvTable, nullptr, image);

    QStringList local;
    for (int port : image->exposedPorts()) {
        local.append(QString::number(port));
    }
    ui->imageExposeEdit->setText(local.join(QStringLiteral(", ")));
    ui->imageInheritedPortsValue->setText(
        image->parent() != nullptr ? portsToText(image->parent()->effectiveExposedPorts()) : QStringLiteral("—"));
    ui->imageEffectivePortsValue->setText(portsToText(image->effectiveExposedPorts()));
}

void MainWindow::showVolume(Volume *volume)
{
    ui->detailsStack->setCurrentIndex(VolumePage);
    ui->volumeNameEdit->setText(volume->getName());
    ui->volumeDriverCombo->setCurrentText(volume->driver());

    QStringList users;
    for (const Container *c : model()->allContainers()) {
        for (const Mount *mount : c->mounts()) {
            const auto *vm = dynamic_cast<const VolumeMount *>(mount);
            if (vm != nullptr && vm->volume() == volume) {
                users.append(QStringLiteral("%1 → %2").arg(c->getName(), vm->target()));
            }
        }
    }
    ui->volumeUsageValue->setText(users.isEmpty() ? tr("aucun conteneur") : users.join(QStringLiteral(", ")));
}

void MainWindow::showNetwork(Network *network)
{
    ui->detailsStack->setCurrentIndex(NetworkPage);
    ui->networkNameEdit->setText(network->getName());
    ui->networkDriverCombo->setCurrentText(network->driver());
    ui->networkSubnetEdit->setText(network->subnet());

    QStringList users;
    for (const Container *c : model()->allContainers()) {
        if (c->isAttachedTo(network)) {
            users.append(c->getName());
        }
    }
    ui->networkUsageValue->setText(users.isEmpty() ? tr("aucun") : users.join(QStringLiteral(", ")));
}

// ============================================ Vue → modèle (édition)

void MainWindow::renameCurrent(const QString &name)
{
    Resource *resource = currentResource();
    const QString trimmed = name.trimmed();
    if (resource == nullptr || trimmed == resource->getName()) {
        return;
    }
    if (!model()->setData(model()->indexOf(resource), trimmed, Qt::EditRole)) {
        onError(tr("Nom invalide ou déjà utilisé : « %1 ».").arg(trimmed));
        scheduleRefresh();
    }
}

void MainWindow::onPortEdited(QTableWidgetItem *item)
{
    Container *c = currentContainer();
    if (c == nullptr || item->row() >= c->ports().size()) {
        return;
    }
    PortMapping *port = c->ports().at(item->row());
    if (item->column() == 2) {
        const QString text = item->text().trimmed().toUpper();
        if (text != QLatin1String("TCP") && text != QLatin1String("UDP")) {
            onError(tr("Protocole invalide : TCP ou UDP."));
            scheduleRefresh();
            return;
        }
        port->setProtocol(protocolFromString(text));
    } else {
        bool ok = false;
        const int value = item->data(Qt::EditRole).toString().trimmed().toInt(&ok);
        if (!ok || value < 1 || value > 65535) {
            onError(tr("Port invalide : entier entre 1 et 65535."));
            scheduleRefresh();
            return;
        }
        if (item->column() == 0) {
            port->setHostPort(value);
        } else {
            port->setContainerPort(value);
        }
    }
    model()->notifyChanged(c);
    const QStringList conflicts = model()->portConflicts();
    if (!conflicts.isEmpty()) {
        onError(tr("Conflit de ports : %1").arg(conflicts.join(QStringLiteral(" ; "))));
    }
}

void MainWindow::onEnvEdited(QTableWidget *table, QTableWidgetItem *item)
{
    Container *c = table == ui->envTable ? currentContainer() : nullptr;
    Image *image = table == ui->imageEnvTable ? currentImage() : nullptr;
    QTableWidgetItem *keyItem = table->item(item->row(), 0);
    if ((c == nullptr && image == nullptr) || keyItem == nullptr || item->column() > 1) {
        return;
    }
    const QList<EnvVar *> &local = c != nullptr ? c->env() : image->env();
    auto *var = reinterpret_cast<EnvVar *>(keyItem->data(PtrRole).value<quintptr>());
    if (!local.contains(var)) {
        return;
    }
    if (item->column() == 0) {
        static const QRegularExpression keyRe(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
        const QString key = item->text().trimmed();
        const bool duplicate = std::any_of(local.cbegin(), local.cend(),
                                           [&](const EnvVar *v) { return v != var && v->key() == key; });
        if (!keyRe.match(key).hasMatch() || duplicate) {
            onError(tr("Clé invalide ou déjà définie : « %1 ».").arg(key));
            scheduleRefresh();
            return;
        }
        var->setKey(key);
    } else {
        var->setValue(item->text());
    }
    if (c != nullptr) {
        model()->notifyChanged(c);
    } else {
        model()->notifyChanged(image);
    }
}

void MainWindow::onMountEdited(QTableWidgetItem *item)
{
    Container *c = currentContainer();
    if (c == nullptr || item->row() >= c->mounts().size()) {
        return;
    }
    Mount *mount = c->mounts().at(item->row());
    const QString text = item->text().trimmed();

    switch (item->column()) {
    case 1: // source
        if (auto *bind = dynamic_cast<BindMount *>(mount)) {
            if (text.isEmpty()) {
                onError(tr("Le chemin de l'hôte ne peut pas être vide."));
                break;
            }
            bind->setHostPath(text);
        } else if (auto *vm = dynamic_cast<VolumeMount *>(mount)) {
            Volume *found = nullptr;
            for (Volume *v : model()->volumes()) {
                if (v->getName() == text) {
                    found = v;
                }
            }
            if (found == nullptr) {
                onError(tr("Volume inconnu : « %1 ».").arg(text));
                break;
            }
            vm->setVolume(found);
        } else if (auto *tmpfs = dynamic_cast<TmpfsMount *>(mount)) {
            bool ok = false;
            const int size = text.toInt(&ok);
            if (!ok || size <= 0) {
                onError(tr("Taille tmpfs invalide : entier positif en Mo."));
                break;
            }
            tmpfs->setSizeMb(size);
        }
        break;
    case 2: // cible
        if (!text.startsWith(QLatin1Char('/'))) {
            onError(tr("La cible doit être un chemin absolu (commençant par « / »)."));
            break;
        }
        mount->setTarget(text);
        break;
    case 3: // lecture seule
        mount->setReadOnly(item->checkState() == Qt::Checked);
        break;
    default:
        break;
    }
    model()->notifyChanged(c);
}

void MainWindow::onNetworkToggled(QListWidgetItem *item)
{
    Container *c = currentContainer();
    auto *network = static_cast<Network *>(model()->findById(item->data(IdRole).toString()));
    if (c == nullptr || network == nullptr) {
        return;
    }
    if (item->checkState() == Qt::Checked) {
        c->attachNetwork(network);
    } else {
        c->detachNetwork(network);
    }
    model()->notifyChanged(c);
}

void MainWindow::onHealthcheckEdited()
{
    Container *c = currentContainer();
    if (c == nullptr) {
        return;
    }
    const bool enabled = ui->healthEnabledCheck->isChecked();
    ui->healthCommandEdit->setEnabled(enabled);
    ui->healthIntervalSpin->setEnabled(enabled);
    if (!enabled) {
        c->setHealthcheck(nullptr);
    } else if (Healthcheck *health = c->healthcheck()) {
        health->setCommand(ui->healthCommandEdit->text().trimmed());
        health->setIntervalSec(ui->healthIntervalSpin->value());
    } else {
        c->setHealthcheck(new Healthcheck(ui->healthCommandEdit->text().trimmed(), ui->healthIntervalSpin->value()));
    }
}

void MainWindow::addPort()
{
    Container *c = currentContainer();
    if (c == nullptr) {
        return;
    }
    // Premier port hôte TCP libre à partir de 8080
    const QList<Container *> containers = model()->allContainers();
    auto isUsed = [&containers](int port) {
        for (const Container *other : containers) {
            for (const PortMapping *p : other->ports()) {
                if (p->hostPort() == port && p->protocol() == Protocol::TCP) {
                    return true;
                }
            }
        }
        return false;
    };
    int host = 8080;
    while (isUsed(host)) {
        ++host;
    }
    c->addPort(new PortMapping(host, 80));
    model()->notifyChanged(c);
}

void MainWindow::addEnvVar(QTableWidget *table)
{
    Container *c = table == ui->envTable ? currentContainer() : nullptr;
    Image *image = table == ui->imageEnvTable ? currentImage() : nullptr;
    if (c == nullptr && image == nullptr) {
        return;
    }
    const QList<EnvVar *> &local = c != nullptr ? c->env() : image->env();
    QString key;
    QString value;
    // Ligne héritée sélectionnée → on la surcharge ; sinon nouvelle variable.
    const int row = table->currentRow();
    QTableWidgetItem *selected = row >= 0 ? table->item(row, 0) : nullptr;
    auto *selectedVar = selected != nullptr ? reinterpret_cast<EnvVar *>(selected->data(PtrRole).value<quintptr>())
                                            : nullptr;
    if (selectedVar != nullptr && !local.contains(selectedVar)) {
        key = selectedVar->key();
        value = selectedVar->value();
    } else {
        const QList<EnvVar *> effective = c != nullptr ? c->effectiveEnv() : image->effectiveEnv();
        auto exists = [&effective](const QString &k) {
            return std::any_of(effective.cbegin(), effective.cend(), [&k](const EnvVar *v) { return v->key() == k; });
        };
        key = QStringLiteral("NOUVELLE_VARIABLE");
        for (int i = 2; exists(key); ++i) {
            key = QStringLiteral("NOUVELLE_VARIABLE_%1").arg(i);
        }
    }
    if (c != nullptr) {
        c->addEnvVar(new EnvVar(key, value));
        model()->notifyChanged(c);
    } else {
        image->addEnvVar(new EnvVar(key, value));
        model()->notifyChanged(image);
    }
}

void MainWindow::removeEnvVar(QTableWidget *table)
{
    Container *c = table == ui->envTable ? currentContainer() : nullptr;
    Image *image = table == ui->imageEnvTable ? currentImage() : nullptr;
    const int row = table->currentRow();
    if ((c == nullptr && image == nullptr) || row < 0 || table->item(row, 0) == nullptr) {
        return;
    }
    const QList<EnvVar *> &local = c != nullptr ? c->env() : image->env();
    auto *var = reinterpret_cast<EnvVar *>(table->item(row, 0)->data(PtrRole).value<quintptr>());
    const int index = static_cast<int>(local.indexOf(var));
    if (index < 0) {
        onError(tr("Variable héritée : elle se modifie dans l'image d'origine."));
        return;
    }
    if (c != nullptr) {
        c->removeEnvVar(index);
        model()->notifyChanged(c);
    } else {
        image->removeEnvVar(index);
        model()->notifyChanged(image);
    }
}

void MainWindow::addMount(const QString &kind)
{
    Container *c = currentContainer();
    if (c == nullptr) {
        return;
    }
    if (kind == QLatin1String("bind")) {
        c->addMount(new BindMount(QStringLiteral("./data"), QStringLiteral("/data")));
    } else if (kind == QLatin1String("volume")) {
        const QList<Volume *> volumes = model()->volumes();
        if (volumes.isEmpty()) {
            onError(tr("Créez d'abord un volume (Ajouter → Volume)."));
            return;
        }
        c->addMount(new VolumeMount(volumes.first(), QStringLiteral("/data")));
    } else {
        c->addMount(new TmpfsMount(64, QStringLiteral("/tmp")));
    }
    model()->notifyChanged(c);
}

void MainWindow::addResource(const QString &kind)
{
    Resource *created = nullptr;
    if (kind == QLatin1String("stack")) {
        created = facade->createStack(uniqueName(QStringLiteral("stack")));
    } else if (kind == QLatin1String("container")) {
        Stack *stack = currentStack();
        if (stack == nullptr && !model()->stacks().isEmpty()) {
            stack = model()->stacks().first();
        }
        Image *image = currentContainer() != nullptr ? currentContainer()->image() : nullptr;
        if (image == nullptr && !model()->images().isEmpty()) {
            image = model()->images().first();
        }
        created = facade->createContainer(stack, uniqueName(QStringLiteral("conteneur")), image);
    } else if (kind == QLatin1String("image")) {
        created = facade->createImage(uniqueName(QStringLiteral("image")), QStringLiteral("latest"), nullptr);
    } else if (kind == QLatin1String("volume")) {
        created = facade->createVolume(uniqueName(QStringLiteral("volume")), QStringLiteral("local"));
    } else if (kind == QLatin1String("network")) {
        created = facade->createNetwork(uniqueName(QStringLiteral("reseau")), QString());
    }
    if (created != nullptr) {
        selectResource(created);
        showInfo(tr("« %1 » créé : modifiez-le dans le panneau de détails.").arg(created->displayName()));
    }
}

// ================================================================ Fichiers

void MainWindow::openProject()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Ouvrir un projet"), QString(),
                                                      tr("Projet Dockermanager (*.json)"));
    if (path.isEmpty() || !facade->load(path)) {
        return;
    }
    setWindowFilePath(path);
    setWindowTitle(QStringLiteral("%1[*] — Dockermanager").arg(QFileInfo(path).fileName()));
    setWindowModified(false);
    showInfo(tr("Projet « %1 » ouvert.").arg(QFileInfo(path).fileName()));
}

bool MainWindow::saveProject(bool askPath)
{
    QString path = windowFilePath();
    if (askPath || path.isEmpty()) {
        path = QFileDialog::getSaveFileName(this, tr("Enregistrer le projet"), QStringLiteral("projet.json"),
                                            tr("Projet Dockermanager (*.json)"));
        if (path.isEmpty()) {
            return false;
        }
        if (!path.endsWith(QLatin1String(".json"), Qt::CaseInsensitive)) {
            path += QStringLiteral(".json");
        }
    }
    if (!facade->save(path)) {
        return false;
    }
    setWindowFilePath(path);
    setWindowTitle(QStringLiteral("%1[*] — Dockermanager").arg(QFileInfo(path).fileName()));
    setWindowModified(false);
    showInfo(tr("Projet enregistré dans « %1 ».").arg(path));
    return true;
}

void MainWindow::exportDockerfile()
{
    Image *image = currentImage();
    if (image == nullptr) {
        onError(tr("Sélectionnez une image à exporter."));
        return;
    }
    const QString path = QFileDialog::getSaveFileName(this, tr("Exporter le Dockerfile"), QStringLiteral("Dockerfile"));
    if (!path.isEmpty() && facade->exportDockerfile(image, path)) {
        showInfo(tr("Dockerfile de « %1 » exporté.").arg(image->displayName()));
    }
}

void MainWindow::importDockerfile()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Importer un Dockerfile"));
    if (path.isEmpty()) {
        return;
    }
    if (Image *image = facade->importDockerfile(path)) {
        selectResource(image);
    }
}

void MainWindow::exportCompose()
{
    Stack *stack = currentStack();
    if (stack == nullptr) {
        onError(tr("Sélectionnez une stack (ou un de ses conteneurs) à exporter."));
        return;
    }
    const QString path = QFileDialog::getSaveFileName(this, tr("Exporter docker-compose.yml"),
                                                      QStringLiteral("docker-compose.yml"),
                                                      tr("Docker Compose (*.yml *.yaml)"));
    if (!path.isEmpty() && facade->exportCompose(stack, path)) {
        showInfo(tr("Stack « %1 » exportée.").arg(stack->getName()));
    }
}

// ================================================================ Divers

QString MainWindow::uniqueName(const QString &prefix) const
{
    QSet<QString> used;
    for (const Stack *s : model()->stacks()) {
        used.insert(s->getName());
    }
    for (const Container *c : model()->allContainers()) {
        used.insert(c->getName());
    }
    for (const Image *i : model()->images()) {
        used.insert(i->getName());
    }
    for (const Volume *v : model()->volumes()) {
        used.insert(v->getName());
    }
    for (const Network *n : model()->networks()) {
        used.insert(n->getName());
    }
    for (int i = 1;; ++i) {
        const QString candidate = QStringLiteral("%1-%2").arg(prefix).arg(i);
        if (!used.contains(candidate)) {
            return candidate;
        }
    }
}

void MainWindow::updateActions()
{
    const Container *c = currentContainer();
    const State state = c != nullptr ? c->state() : State::Created;
    ui->actionStart->setEnabled(c != nullptr && (state == State::Created || state == State::Stopped));
    ui->actionStop->setEnabled(c != nullptr && (state == State::Running || state == State::Paused));
    ui->actionPause->setEnabled(c != nullptr && state == State::Running);
    ui->actionUnpause->setEnabled(c != nullptr && state == State::Paused);
    ui->actionRemoveResource->setEnabled(currentResource() != nullptr);
    ui->actionDeriveImage->setEnabled(currentImage() != nullptr);
    ui->actionExportDockerfile->setEnabled(currentImage() != nullptr);
    ui->actionExportCompose->setEnabled(currentStack() != nullptr);
}

void MainWindow::refreshDashboard()
{
    const QList<Container *> containers = model()->allContainers();
    ui->dashboardTable->setRowCount(static_cast<int>(containers.size()));
    for (int row = 0; row < containers.size(); ++row) {
        const Container *c = containers.at(row);
        const Stack *stack = model()->stackOf(c);
        auto *nameItem = makeItem(c->getName(), false);
        nameItem->setData(IdRole, c->getId());
        ui->dashboardTable->setItem(row, 0, nameItem);
        ui->dashboardTable->setItem(row, 1, makeItem(stack != nullptr ? stack->getName() : QString(), false));
        ui->dashboardTable->setItem(row, 2, makeItem(c->image() != nullptr ? c->image()->displayName() : QString(), false));
        ui->dashboardTable->setItem(row, 3, makeItem(toString(c->state()), false));
        ui->dashboardTable->setItem(row, 4, makeItem(QString::number(c->cpu(), 'f', 1), false));
        ui->dashboardTable->setItem(row, 5, makeItem(QString::number(c->memory(), 'f', 0), false));
    }
}

void MainWindow::updateDashboardRow(Container *container)
{
    if (container == currentResource()) {
        ui->statsValueLabel->setText(statsText(container));
    }
    for (int row = 0; row < ui->dashboardTable->rowCount(); ++row) {
        QTableWidgetItem *nameItem = ui->dashboardTable->item(row, 0);
        if (nameItem != nullptr && nameItem->data(IdRole).toString() == container->getId()) {
            ui->dashboardTable->item(row, 3)->setText(toString(container->state()));
            ui->dashboardTable->item(row, 4)->setText(QString::number(container->cpu(), 'f', 1));
            ui->dashboardTable->item(row, 5)->setText(QString::number(container->memory(), 'f', 0));
        }
    }
}

void MainWindow::showInfo(const QString &message)
{
    statusBar()->showMessage(message, 3000);
}

void MainWindow::onAbout()
{
    QMessageBox::about(this, tr("À propos de Dockermanager"),
                       tr("<h3>Dockermanager %1</h3>"
                          "<p>Gestion de stacks, conteneurs, images, volumes et réseaux Docker.</p>"
                          "<p>Projet LAOA — Qt %2 — moteur : %3</p>"
                          "<p>Auteurs : NOM Prénom, NOM Prénom (à compléter)</p>"
                          "<p>Icônes : thème standard de Qt.</p>")
                           .arg(QCoreApplication::applicationVersion(), QString::fromLatin1(qVersion()),
                                facade->runtimeName()));
}

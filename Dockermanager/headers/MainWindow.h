#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

class QLabel;
class QListWidgetItem;
class QSortFilterProxyModel;
class QTableWidget;
class QTableWidgetItem;
class Container;
class Image;
class Network;
class ProjectFacade;
class ProjectModel;
class Resource;
class Stack;
class Volume;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

/**
 * @brief Fenêtre principale de l'application Dockermanager (vue).
 *
 * Affiche l'arborescence du ProjectModel (filtrée par la recherche) et un
 * panneau de détails propre à chaque type de ressource. Toutes les créations,
 * suppressions, actions sur les conteneurs et opérations sur les fichiers
 * passent par ProjectFacade.
 *
 * @author NOM Prénom (à compléter)
 */
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    /**
     * @brief Construit la fenêtre principale et initialise l'interface.
     * @param parent Widget parent éventuel.
     */
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    /** @brief Message temporaire pour une action non encore implémentée. */
    void onPlaceholderAction();
    /**
     * @brief Ajout contextuel (bouton « Ajouter » ou touche Inser) : crée un élément
     *        du type de la sélection (conteneur dans une stack, image, volume…).
     *        Connecté automatiquement par Qt Designer (connectSlotsByName).
     */
    void on_actionAddResource_triggered();
    /** @brief Filtre l'arborescence sur le texte saisi. */
    void onSearch(const QString &text);
    /** @brief Démarre le conteneur sélectionné s'il est arrêté, l'arrête sinon. */
    void onStartStop();
    /** @brief Affiche un message d'erreur dans la barre d'état. */
    void onError(const QString &msg);

private:
    // --- Initialisation ---
    void setupUiDefaults();
    void setupConnections();
    void setupStatusBar();

    // --- Accès ---
    ProjectModel *model() const;
    QSortFilterProxyModel *proxy() const;
    Resource *currentResource() const;
    Container *currentContainer() const;
    Image *currentImage() const;
    Stack *currentStack() const;

    // --- Panneau de détails ---
    void refreshDetails();
    void scheduleRefresh();
    void showStack(Stack *stack);
    void showContainer(Container *container);
    void showImage(Image *image);
    void showVolume(Volume *volume);
    void showNetwork(Network *network);
    void fillEnvTable(QTableWidget *table, Container *container, Image *image);

    // --- Écriture des modifications vers le modèle ---
    void renameCurrent(const QString &name);
    void onPortEdited(QTableWidgetItem *item);
    void onEnvEdited(QTableWidget *table, QTableWidgetItem *item);
    void onMountEdited(QTableWidgetItem *item);
    void onNetworkToggled(QListWidgetItem *item);
    void onHealthcheckEdited();
    void addPort();
    void addEnvVar(QTableWidget *table);
    void removeEnvVar(QTableWidget *table);
    void addMount(const QString &kind);

    /** @brief Crée une ressource : « stack », « container », « image », « volume » ou « network ». */
    void addResource(const QString &kind);

    // --- Fichiers ---
    void openProject();
    bool saveProject(bool askPath);
    void exportDockerfile();
    void importDockerfile();
    void exportCompose();

    // --- Divers ---
    void selectResource(Resource *resource);
    QString uniqueName(const QString &prefix) const;
    void updateActions();
    void refreshDashboard();
    void updateDashboardRow(Container *container);
    void showInfo(const QString &message);
    void onAbout();

    // Pointeur brut requis par l'intégration Qt Designer (« Go to slot »)
    Ui::MainWindow *ui = nullptr;
    ProjectFacade *facade = nullptr;
    QLabel *m_countStatusLabel = nullptr;
    QLabel *m_modeStatusLabel = nullptr;
};

#endif // MAINWINDOW_H

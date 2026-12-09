#ifndef ICONTAINERRUNTIME_H
#define ICONTAINERRUNTIME_H

#include "Enums.h"

#include <QObject>
#include <QString>

/**
 * @brief Interface d'un moteur de conteneurs (simulé ou Docker réel).
 *
 * Les conteneurs sont identifiés par leur nom (c'est ce que comprend Docker).
 * Les implémentations signalent en retour les changements d'état, les
 * statistiques et les erreurs. Elle hérite de QObject uniquement pour
 * pouvoir déclarer ces signaux.
 *
 * @author NOM Prénom (à compléter)
 */
class IContainerRuntime : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;
    ~IContainerRuntime() override = default;

    /** @brief Démarre le conteneur @p id. */
    virtual void start(const QString &id) = 0;
    /** @brief Arrête le conteneur @p id. */
    virtual void stop(const QString &id) = 0;
    /** @brief Met en pause le conteneur @p id. */
    virtual void pause(const QString &id) = 0;
    /** @brief Relance un conteneur en pause. */
    virtual void unpause(const QString &id) = 0;
    /** @brief Vrai si le moteur est utilisable sur cette machine. */
    virtual bool isAvailable() const = 0;
    /** @brief Nom affiché dans la barre d'état. */
    virtual QString name() const = 0;

signals:
    /** @brief Le conteneur @p id a changé d'état. */
    void stateChanged(const QString &id, State state);
    /** @brief Nouvelles statistiques du conteneur @p id (CPU en %, mémoire en Mo). */
    void statsChanged(const QString &id, double cpu, double memory);
    /** @brief Une commande a échoué. */
    void errorOccurred(const QString &message);
};

#endif // ICONTAINERRUNTIME_H

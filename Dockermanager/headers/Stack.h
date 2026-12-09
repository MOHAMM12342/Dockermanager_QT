#ifndef STACK_H
#define STACK_H

#include "Resource.h"

#include <QList>

class Container;

/**
 * @brief Groupe de conteneurs (équivalent d'un fichier docker-compose).
 *
 * La stack possède ses conteneurs et les détruit avec elle.
 *
 * @author NOM Prénom (à compléter)
 */
class Stack : public Resource
{
public:
    explicit Stack(const QString &name);
    ~Stack() override;

    Kind kind() const override { return Kind::Stack; }

    QList<Container *> containers() const;
    /** @brief Ajoute un conteneur ; la stack en devient propriétaire. */
    void addContainer(Container *container);
    /** @brief Retire et détruit le conteneur. */
    void removeContainer(Container *container);

private:
    QList<Container *> m_containers;
};

#endif // STACK_H

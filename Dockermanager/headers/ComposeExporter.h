#ifndef COMPOSEEXPORTER_H
#define COMPOSEEXPORTER_H

#include <QString>

class Stack;

/**
 * @brief Export d'une stack au format docker-compose.yml.
 * @author NOM Prénom (à compléter)
 */
class ComposeExporter
{
public:
    /** @brief Écrit les services, volumes et réseaux de la stack @p s dans @p path. */
    bool exportStack(Stack *s, const QString &path) const;
};

#endif // COMPOSEEXPORTER_H

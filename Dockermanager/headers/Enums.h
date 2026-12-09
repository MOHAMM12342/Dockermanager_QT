#ifndef ENUMS_H
#define ENUMS_H

#include <QString>

/**
 * @file Enums.h
 * @brief Énumérations du modèle (état d'un conteneur, politique de redémarrage, protocole).
 * @author NOM Prénom (à compléter)
 */

/**
 * @brief État du cycle de vie d'un conteneur.
 */
enum class State { Created, Running, Paused, Stopped };

/**
 * @brief Politique de redémarrage d'un conteneur (option « restart » de Docker).
 */
enum class RestartPolicy { No, Always, OnFailure };

/**
 * @brief Protocole d'une redirection de port.
 */
enum class Protocol { TCP, UDP };

/** @brief Libellé affichable d'un état. */
QString toString(State state);
/** @brief Libellé affichable d'une politique de redémarrage. */
QString toString(RestartPolicy policy);
/** @brief Libellé affichable d'un protocole (« TCP » ou « UDP »). */
QString toString(Protocol protocol);
/** @brief Convertit « TCP »/« UDP » (insensible à la casse) en Protocol ; TCP par défaut. */
Protocol protocolFromString(const QString &text);

#endif // ENUMS_H

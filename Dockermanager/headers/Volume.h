#ifndef VOLUME_H
#define VOLUME_H

#include "Resource.h"

/**
 * @brief Volume Docker partagé, référencé par les VolumeMount des conteneurs.
 * @author NOM Prénom (à compléter)
 */
class Volume : public Resource
{
public:
    explicit Volume(const QString &name, const QString &driver = QStringLiteral("local"));

    QString driver() const;
    void setDriver(const QString &driver);

    Kind kind() const override { return Kind::Volume; }

private:
    QString m_driver;
};

#endif // VOLUME_H

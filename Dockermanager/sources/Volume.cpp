#include "Volume.h"

Volume::Volume(const QString &name, const QString &driver)
    : Resource(name)
    , m_driver(driver)
{
}

QString Volume::driver() const
{
    return m_driver;
}

void Volume::setDriver(const QString &driver)
{
    m_driver = driver;
}

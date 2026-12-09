#include "Mount.h"

#include "Volume.h"

// ----------------------------------------------------------------- Mount

Mount::Mount(const QString &target, bool readOnly)
    : m_target(target)
    , m_readOnly(readOnly)
{
}

QString Mount::target() const
{
    return m_target;
}

void Mount::setTarget(const QString &target)
{
    m_target = target;
}

bool Mount::isReadOnly() const
{
    return m_readOnly;
}

void Mount::setReadOnly(bool readOnly)
{
    m_readOnly = readOnly;
}

// ------------------------------------------------------------- BindMount

BindMount::BindMount(const QString &hostPath, const QString &target, bool readOnly)
    : Mount(target, readOnly)
    , m_hostPath(hostPath)
{
}

QString BindMount::hostPath() const
{
    return m_hostPath;
}

void BindMount::setHostPath(const QString &path)
{
    m_hostPath = path;
}

QString BindMount::kind() const
{
    return QStringLiteral("bind");
}

QString BindMount::source() const
{
    return m_hostPath;
}

// ----------------------------------------------------------- VolumeMount

VolumeMount::VolumeMount(Volume *volume, const QString &target, bool readOnly)
    : Mount(target, readOnly)
    , m_volume(volume)
{
}

Volume *VolumeMount::volume() const
{
    return m_volume;
}

void VolumeMount::setVolume(Volume *volume)
{
    m_volume = volume;
}

QString VolumeMount::kind() const
{
    return QStringLiteral("volume");
}

QString VolumeMount::source() const
{
    return m_volume != nullptr ? m_volume->getName() : QStringLiteral("?");
}

// ------------------------------------------------------------ TmpfsMount

TmpfsMount::TmpfsMount(int sizeMb, const QString &target)
    : Mount(target, false)
    , m_sizeMb(sizeMb)
{
}

int TmpfsMount::sizeMb() const
{
    return m_sizeMb;
}

void TmpfsMount::setSizeMb(int sizeMb)
{
    m_sizeMb = sizeMb;
}

QString TmpfsMount::kind() const
{
    return QStringLiteral("tmpfs");
}

QString TmpfsMount::source() const
{
    return QString::number(m_sizeMb);
}

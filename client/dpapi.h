#pragma once
#include <QByteArray>
#include <QString>
namespace ProtectedStorage {
bool encode(const QByteArray &bytes,const QString &label,const QString &file);
QByteArray decode(const QString &file);
}

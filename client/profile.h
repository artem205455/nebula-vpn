#pragma once
#include <QJsonObject>
#include <QString>
#include <QStringList>
namespace Profile {
QJsonObject newIdentity();
bool validKey(const QString &key);
bool validEnrollment(const QJsonObject &profile);
QStringList splitRoutes(const QString &input, bool *ok);
QByteArray config(const QJsonObject &p, bool full, const QString &routes);
}

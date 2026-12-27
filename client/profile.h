#pragma once
#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
namespace Profile {
bool validKey(const QString &key);
bool valid(const QJsonObject &profile);
QJsonObject importConfig(const QByteArray &bytes, QString *error);
QStringList splitRoutes(const QString &input, bool *ok);
QByteArray config(const QJsonObject &p, bool full, const QString &routes);
}

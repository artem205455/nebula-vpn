#pragma once
#include <QByteArray>
#include <QString>
#include <QJsonObject>
struct TunnelStats { bool valid=false; quint64 rx=0,tx=0; qint64 handshake=0; };
class Backend {
public:
    static QString initialize();
    static QString dataPath();
    static QJsonObject readProfile();
    static bool saveProfile(const QJsonObject &p);
    static bool writeConfig(const QByteArray &bytes);
    static QString start();
    static QString stop();
    static int state();
    static TunnelStats stats();
    static int serviceMain(const wchar_t *path);
};

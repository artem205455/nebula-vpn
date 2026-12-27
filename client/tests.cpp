#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QRandomGenerator>
#include <QJsonDocument>
#include "profile.h"
#include "dpapi.h"
namespace {
QByteArray testKey(){
    QByteArray b(32,0);
    for(int i=0;i<b.size();++i)b[i]=char(QRandomGenerator::system()->bounded(256));
    return b.toBase64(); // Ephemeral test data only; no deployable keys in the repository.
}
QByteArray fixture(){
    return "[Interface]\r\nPrivateKey = "+testKey()+"\r\nAddress = 10.66.66.2/32\r\nDNS = 1.1.1.1, 1.0.0.1\r\nMTU = 1340\r\n\r\n[Peer]\r\nPublicKey = "+testKey()+"\r\nEndpoint = 198.51.100.10:20021\r\nAllowedIPs = 0.0.0.0/0\r\nPersistentKeepalive = 25\r\n";
}
}
class ProfileTest:public QObject{
 Q_OBJECT
private slots:
 void fullImport(){
    QString error;const auto p=Profile::importConfig(fixture(),&error);
    QVERIFY2(Profile::valid(p),qPrintable(error));QVERIFY(p.value("full").toBool());
    QCOMPARE(p.value("endpoint").toString(),QString("198.51.100.10:20021"));
    const auto conf=Profile::config(p,true,{});
    QVERIFY(conf.contains("MTU = 1340"));QVERIFY(conf.contains("0.0.0.0/0, ::/0"));
    QVERIFY(conf.contains("DNS = 1.1.1.1, 1.0.0.1"));QVERIFY(conf.contains("PersistentKeepalive = 25"));
 }
 void splitImport(){
    auto b=fixture();b.replace("0.0.0.0/0","10.1.2.3/8, 192.168.1.0/24");
    b+="PresharedKey = "+testKey()+"\n";
    QString error;auto p=Profile::importConfig(b,&error);QVERIFY2(Profile::valid(p),qPrintable(error));
    QVERIFY(!p.value("full").toBool());
    const auto c=Profile::config(p,false,p.value("routes").toString());
    QVERIFY(c.contains("AllowedIPs = 10.0.0.0/8, 192.168.1.0/24"));
    QVERIFY(c.contains("PresharedKey = "));QVERIFY(!c.contains("DNS ="));QVERIFY(!c.contains("::/0"));
    QVERIFY(Profile::config(p,false,"0.0.0.0/0").isEmpty());
 }
 void rejected(){
    QString error;auto b=fixture();QVERIFY(Profile::importConfig(b+"[Peer]\nPublicKey = "+testKey(),&error).isEmpty());
    QVERIFY(Profile::importConfig(b+"PostUp = malicious\n",&error).isEmpty());
    QVERIFY(Profile::importConfig(b+"Endpoint = example.org:1234\n",&error).isEmpty());
    auto x=b;x.replace("198.51.100.10:20021","999.1.1.1:0");QVERIFY(Profile::importConfig(x,&error).isEmpty());
    x=b;x.replace("MTU = 1340","MTU = 9999");QVERIFY(Profile::importConfig(x,&error).isEmpty());
    x=b;x.replace("0.0.0.0/0","::/0");QVERIFY(Profile::importConfig(x,&error).isEmpty());
    x=b;x.replace("Address = 10.66.66.2/32","Address = 10.66.66.2/99");QVERIFY(Profile::importConfig(x,&error).isEmpty());
    QVERIFY(Profile::importConfig(QByteArray(16385,'x'),&error).isEmpty());
    QVERIFY(!error.isEmpty());
 }
 void protectedRoundTrip(){
    QString error;auto p=Profile::importConfig(fixture(),&error);QVERIFY(Profile::valid(p));
    QTemporaryDir dir;QVERIFY(dir.isValid());const auto file=dir.filePath("profile.dpapi");
    auto bytes=QJsonDocument(p).toJson(QJsonDocument::Compact);
    QVERIFY(ProtectedStorage::encode(bytes,"NebulaProfile",file));
    QFile cipher(file);QVERIFY(cipher.open(QIODevice::ReadOnly));const auto encrypted=cipher.readAll();cipher.close();
    QVERIFY(encrypted!=bytes);QVERIFY(!encrypted.contains(p.value("privateKey").toString().toLatin1()));
    auto decoded=ProtectedStorage::decode(file);QVERIFY(decoded==bytes);
    QVERIFY(Profile::valid(QJsonDocument::fromJson(decoded).object()));
    QVERIFY(cipher.open(QIODevice::WriteOnly|QIODevice::Truncate));QVERIFY(cipher.write("invalid",7)==7);cipher.close();
    QVERIFY(ProtectedStorage::decode(file).isEmpty());bytes.fill(0);decoded.fill(0);
 }
};
QTEST_GUILESS_MAIN(ProfileTest)
#include "tests.moc"

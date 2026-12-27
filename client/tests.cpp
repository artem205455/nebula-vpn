#include <QtTest>
#include "profile.h"
class ProfileTest:public QObject{
 Q_OBJECT
private slots:
 void routes(){bool ok; QCOMPARE(Profile::splitRoutes("10.1.2.3/8, 192.168.1.0/24",&ok),QStringList({"10.0.0.0/8","192.168.1.0/24"}));QVERIFY(ok);Profile::splitRoutes("0.0.0.0/0",&ok);QVERIFY(!ok);Profile::splitRoutes("1.2.3.4/24\nPostUp=bad",&ok);QVERIFY(!ok);}
 void config(){auto p=Profile::newIdentity();QVERIFY(Profile::validKey(p.value("publicKey").toString()));p.insert("serverPublicKey",Profile::newIdentity().value("publicKey"));p.insert("address","10.66.66.2/32");p.insert("endpoint","198.51.100.10:20021");QVERIFY(Profile::config(p,true,{}).contains("0.0.0.0/0, ::/0"));QVERIFY(Profile::config(p,false,"1.1.1.1/32").contains("AllowedIPs = 1.1.1.1/32"));p.insert("endpoint","x\nPrivateKey=bad:1");QVERIFY(Profile::config(p,true,{}).isEmpty());}
};
QTEST_GUILESS_MAIN(ProfileTest)
#include "tests.moc"

#include "profile.h"
#include <QHostAddress>
#include <QRegularExpression>
#include <sodium.h>
namespace Profile {
bool validKey(const QString &k){
    const auto b=QByteArray::fromBase64(k.toLatin1(),QByteArray::AbortOnBase64DecodingErrors);
    return b.size()==32 && b.toBase64()==k.toLatin1() && b!=QByteArray(32,0);
}
QJsonObject newIdentity(){
    if(sodium_init()<0)return {};
    unsigned char sk[32],pk[32];
    randombytes_buf(sk,sizeof sk);
    sk[0]&=248; sk[31]&=127; sk[31]|=64;
    if(crypto_scalarmult_curve25519_base(pk,sk)!=0){sodium_memzero(sk,sizeof sk);return {};}
    QJsonObject p{{"privateKey",QString::fromLatin1(QByteArray(reinterpret_cast<char*>(sk),32).toBase64())},
                  {"publicKey",QString::fromLatin1(QByteArray(reinterpret_cast<char*>(pk),32).toBase64())}};
    sodium_memzero(sk,sizeof sk); return p;
}
bool validEnrollment(const QJsonObject &p){
    const auto a=p.value("address").toString();
    const auto m=QRegularExpression("^10\\.66\\.66\\.([0-9]{1,3})/32$").match(a);
    const auto e=QRegularExpression("^([A-Za-z0-9.-]{1,253}):([0-9]{1,5})$").match(p.value("endpoint").toString());
    return validKey(p.value("privateKey").toString())&&validKey(p.value("publicKey").toString())&&
       validKey(p.value("serverPublicKey").toString())&&m.hasMatch()&&m.captured(1).toInt()>=2&&m.captured(1).toInt()<=254&&
       e.hasMatch()&&e.captured(2).toInt()>=1&&e.captured(2).toInt()<=65535;
}
QStringList splitRoutes(const QString &input,bool *ok){
    *ok=false;QStringList result;
    for(const auto &raw:input.split(QRegularExpression("[,\\s]+"),Qt::SkipEmptyParts)){
        if(!QRegularExpression("^[0-9.]+/[0-9]{1,2}$").match(raw).hasMatch())return {};
        const auto s=QHostAddress::parseSubnet(raw);
        if(s.first.protocol()!=QAbstractSocket::IPv4Protocol||s.second<1||s.second>32)return {};
        result << s.first.toString()+"/"+QString::number(s.second);
    }
    result.removeDuplicates();*ok=!result.isEmpty()&&result.size()<=64;return result;
}
QByteArray config(const QJsonObject &p,bool full,const QString &routes){
    if(!validEnrollment(p))return {};
    bool ok=false;const QStringList split=splitRoutes(routes,&ok);
    if(!full&&!ok)return {};
    QString c="[Interface]\nPrivateKey = "+p.value("privateKey").toString()+"\nAddress = "+p.value("address").toString();
    if(full)c+=", fd66:66:66::"+p.value("address").toString().section('.',3,3).section('/',0,0)+"/128\nDNS = 1.1.1.1, 1.0.0.1";
    c+="\nMTU = 1340\n\n[Peer]\nPublicKey = "+p.value("serverPublicKey").toString()+"\nEndpoint = "+p.value("endpoint").toString()+"\nAllowedIPs = "+(full?QString("0.0.0.0/0, ::/0"):split.join(", "))+"\nPersistentKeepalive = 25\n";
    return c.toUtf8();
}
}

#include "profile.h"
#include <QHostAddress>
#include <QRegularExpression>
#include <QMap>
#include <QSet>
#include <QStringDecoder>
namespace {
bool ipv4(const QString &s){
    const auto parts=s.split('.');
    if(parts.size()!=4)return false;
    for(const auto &p:parts)if(!QRegularExpression("^(0|[1-9][0-9]{0,2})$").match(p).hasMatch()||p.toInt()>255)return false;
    return true;
}
bool address(const QString &s){
    const auto parts=s.split('/');
    return parts.size()==2&&ipv4(parts[0])&&QRegularExpression("^[1-9][0-9]?$").match(parts[1]).hasMatch()&&parts[1].toInt()<=32;
}
bool endpoint(const QString &s){
    const auto m=QRegularExpression("^([A-Za-z0-9.-]{1,253}):([0-9]{1,5})$").match(s);
    if(!m.hasMatch()||m.captured(2).toInt()<1||m.captured(2).toInt()>65535)return false;
    const auto host=m.captured(1);
    if(QRegularExpression("^[0-9.]+$").match(host).hasMatch())return ipv4(host);
    for(const auto &part:host.split('.'))if(!QRegularExpression("^[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?$").match(part).hasMatch())return false;
    return true;
}
bool dnsValid(const QString &s){
    const auto parts=s.split(',');
    if(parts.isEmpty()||parts.size()>4)return false;
    for(const auto &p:parts)if(!ipv4(p.trimmed()))return false;
    return true;
}
bool number(const QString &s,int min,int max){
    return QRegularExpression("^[0-9]{1,5}$").match(s).hasMatch()&&s.toInt()>=min&&s.toInt()<=max;
}
}
namespace Profile {
bool validKey(const QString &k){
    auto b=QByteArray::fromBase64(k.toLatin1(),QByteArray::AbortOnBase64DecodingErrors);
    const bool ok=b.size()==32&&b.toBase64()==k.toLatin1()&&b!=QByteArray(32,0);
    b.fill(0);return ok;
}
QStringList splitRoutes(const QString &input,bool *ok){
    *ok=false;QStringList result;
    for(const auto &raw:input.split(QRegularExpression("[,\\s]+"),Qt::SkipEmptyParts)){
        if(!address(raw))return {};
        const auto s=QHostAddress::parseSubnet(raw);
        if(s.first.protocol()!=QAbstractSocket::IPv4Protocol||s.second<1||s.second>32)return {};
        result << s.first.toString()+"/"+QString::number(s.second);
    }
    result.removeDuplicates();*ok=!result.isEmpty()&&result.size()<=64;return result;
}
bool valid(const QJsonObject &p){
    const auto text=[&](const char *k){return p.value(k).toString();};
    bool routesOk=false;splitRoutes(text("routes"),&routesOk);
    return p.value("format").toInt()==1&&validKey(text("privateKey"))&&validKey(text("serverPublicKey"))&&
      (text("presharedKey").isEmpty()||validKey(text("presharedKey")))&&address(text("address"))&&endpoint(text("endpoint"))&&
      dnsValid(text("dns"))&&number(text("mtu"),1280,1500)&&number(text("keepalive"),0,65535)&&
      p.value("full").isBool()&&(p.value("full").toBool()||routesOk);
}
QJsonObject importConfig(const QByteArray &bytes,QString *error){
    auto fail=[&](const QString &message){if(error)*error=message;return QJsonObject();};
    if(error)error->clear();
    if(bytes.isEmpty()||bytes.size()>16384)return fail("Choose a non-empty WireGuard .conf file (maximum 16 KB).");
    QStringDecoder decoder(QStringDecoder::Utf8);
    QString input=decoder(bytes);
    if(decoder.hasError()||input.contains(QChar(u'\0')))return fail("Configuration must be UTF-8 text.");
    if(input.startsWith(QChar(u'\uFEFF')))input.remove(0,1);
    QMap<QString,QString> iface,peer;
    QMap<QString,QString>* section=nullptr;
    bool seenInterface=false,seenPeer=false;
    const QSet<QString> iKeys={"PrivateKey","Address","DNS","MTU"};
    const QSet<QString> pKeys={"PublicKey","PresharedKey","Endpoint","AllowedIPs","PersistentKeepalive"};
    for(auto line:input.split('\n')){
        line=line.section('#',0,0).trimmed();
        if(line.isEmpty())continue;
        if(line=="[Interface]"&&!seenInterface&&!seenPeer){seenInterface=true;section=&iface;continue;}
        if(line=="[Peer]"&&seenInterface&&!seenPeer){seenPeer=true;section=&peer;continue;}
        const auto equals=line.indexOf('=');
        if(!section||equals<1)return fail("Expected one Interface and one Peer with standard fields.");
        const auto k=line.left(equals).trimmed(),v=line.mid(equals+1).trimmed();
        if(!(section==&iface?iKeys:pKeys).contains(k)||section->contains(k)||v.isEmpty())
            return fail("Unsupported, duplicate or empty configuration field. Scripts and additional peers are not accepted.");
        section->insert(k,v);
    }
    const auto allowed=peer.value("AllowedIPs").split(QRegularExpression("\\s*,\\s*"),Qt::KeepEmptyParts);
    if(allowed.contains(QString()))return fail("AllowedIPs contains an empty route.");
    const bool full=allowed.contains("0.0.0.0/0");
    QString routes;
    if(full){
        for(const auto &r:allowed)if(r!="0.0.0.0/0"&&r!="::/0")return fail("Full tunnel supports default routes only.");
    }else{
        bool ok=false;routes=splitRoutes(allowed.join(','),&ok).join(", ");
        if(!ok)return fail("AllowedIPs must be IPv4 CIDRs or a default IPv4 route.");
    }
    QJsonObject p{{"format",1},{"privateKey",iface.value("PrivateKey")},{"address",iface.value("Address")},
      {"dns",iface.value("DNS","1.1.1.1, 1.0.0.1")},{"mtu",iface.value("MTU","1340")},
      {"serverPublicKey",peer.value("PublicKey")},{"presharedKey",peer.value("PresharedKey")},
      {"endpoint",peer.value("Endpoint")},{"keepalive",peer.value("PersistentKeepalive","25")},
      {"full",full},{"routes",routes}};
    if(!seenInterface||!seenPeer||!valid(p))return fail("Invalid or unsupported WireGuard settings. Check keys, IPv4 address, endpoint, DNS and MTU.");
    return p;
}
QByteArray config(const QJsonObject &p,bool full,const QString &routes){
    if(!valid(p))return {};
    bool ok=false;const auto split=splitRoutes(routes,&ok);
    if(!full&&!ok)return {};
    const auto text=[&](const char*k){return p.value(k).toString();};
    QString c="[Interface]\nPrivateKey = "+text("privateKey")+"\nAddress = "+text("address");
    // IPv6 is deliberately routed into the tunnel in full mode, not sent directly.
    if(full)c+=", fd66:66:66::2/128\nDNS = "+text("dns");
    c+="\nMTU = "+text("mtu")+"\n\n[Peer]\nPublicKey = "+text("serverPublicKey");
    if(!text("presharedKey").isEmpty())c+="\nPresharedKey = "+text("presharedKey");
    c+="\nEndpoint = "+text("endpoint")+"\nAllowedIPs = "+(full?QString("0.0.0.0/0, ::/0"):split.join(", "))+"\nPersistentKeepalive = "+text("keepalive")+"\n";
    return c.toUtf8();
}
}

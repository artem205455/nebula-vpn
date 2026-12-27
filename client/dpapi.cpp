#include <windows.h>
#include <wincrypt.h>
#include "dpapi.h"
#include <QFile>
#include <QSaveFile>
namespace ProtectedStorage {
bool encode(const QByteArray &bytes,const QString &label,const QString &file){
    if(bytes.isEmpty()||bytes.size()>32768)return false;
    DATA_BLOB in{DWORD(bytes.size()),reinterpret_cast<BYTE*>(const_cast<char*>(bytes.constData()))},out{};
    if(!CryptProtectData(&in,label.toStdWString().c_str(),nullptr,nullptr,nullptr,CRYPTPROTECT_LOCAL_MACHINE|CRYPTPROTECT_UI_FORBIDDEN,&out))return false;
    QSaveFile f(file);bool ok=f.open(QIODevice::WriteOnly)&&f.write(reinterpret_cast<char*>(out.pbData),out.cbData)==out.cbData&&f.commit();
    SecureZeroMemory(out.pbData,out.cbData);LocalFree(out.pbData);return ok;
}
QByteArray decode(const QString &file){
    QFile f(file);if(!f.open(QIODevice::ReadOnly)||f.size()>65536)return {};
    QByteArray cipher=f.readAll();DATA_BLOB in{DWORD(cipher.size()),reinterpret_cast<BYTE*>(cipher.data())},out{};
    if(!CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out))return {};
    QByteArray data(reinterpret_cast<char*>(out.pbData),out.cbData);SecureZeroMemory(out.pbData,out.cbData);LocalFree(out.pbData);return data;
}

}

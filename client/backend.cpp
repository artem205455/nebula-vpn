#include <winsock2.h>
#include <windows.h>
#include <ws2ipdef.h>
#include <winternl.h>
#include <iphlpapi.h>
#include <wincrypt.h>
#include <sddl.h>
#include <shlobj.h>
#include <aclapi.h>
#include <wireguard.h>
#include "backend.h"
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QCoreApplication>
#include <QJsonDocument>
#include <QDateTime>
#include <vector>
namespace {
constexpr auto svc=L"WireGuardTunnel$Nebula";
std::wstring wide(const QString &s){return s.toStdWString();}
QString err(const QString &where){return where+" (Windows "+QString::number(GetLastError())+")";}
struct Handle {SC_HANDLE h=nullptr;explicit Handle(SC_HANDLE v):h(v){}~Handle(){if(h)CloseServiceHandle(h);}operator SC_HANDLE()const{return h;}};
QString path(const QString &name){return Backend::dataPath()+"/"+name;}
bool encode(const QByteArray &bytes,const QString &label,const QString &file){
    DATA_BLOB in{DWORD(bytes.size()),reinterpret_cast<BYTE*>(const_cast<char*>(bytes.constData()))},out{};
    if(!CryptProtectData(&in,wide(label).c_str(),nullptr,nullptr,nullptr,CRYPTPROTECT_LOCAL_MACHINE|CRYPTPROTECT_UI_FORBIDDEN,&out))return false;
    QSaveFile f(file);bool ok=f.open(QIODevice::WriteOnly)&&f.write(reinterpret_cast<char*>(out.pbData),out.cbData)==out.cbData&&f.commit();
    SecureZeroMemory(out.pbData,out.cbData);LocalFree(out.pbData);return ok;
}
QByteArray decode(const QString &file){
    QFile f(file);if(!f.open(QIODevice::ReadOnly)||f.size()>65536)return {};
    QByteArray cipher=f.readAll();DATA_BLOB in{DWORD(cipher.size()),reinterpret_cast<BYTE*>(cipher.data())},out{};
    if(!CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out))return {};
    QByteArray data(reinterpret_cast<char*>(out.pbData),out.cbData);SecureZeroMemory(out.pbData,out.cbData);LocalFree(out.pbData);return data;
}
HMODULE loadDll(const wchar_t *name){
    const auto f=QDir::toNativeSeparators(QCoreApplication::applicationDirPath()+"/"+QString::fromWCharArray(name));
    return LoadLibraryExW(wide(f).c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
}
}
QString Backend::dataPath(){
    PWSTR value=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_ProgramData,KF_FLAG_DEFAULT,nullptr,&value)))return {};
    const auto result=QDir::fromNativeSeparators(QString::fromWCharArray(value))+"/NebulaVPN";
    CoTaskMemFree(value);return result;
}
QString Backend::initialize(){
    if(dataPath().isEmpty())return "ProgramData unavailable";
    const auto dir=wide(QDir::toNativeSeparators(dataPath()));
    PSECURITY_DESCRIPTOR sd=nullptr;
    if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"O:BAG:BAD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)",SDDL_REVISION_1,&sd,nullptr))return err("ACL");
    SECURITY_ATTRIBUTES sa{sizeof(sa),sd,FALSE};
    if(!CreateDirectoryW(dir.c_str(),&sa)&&GetLastError()!=ERROR_ALREADY_EXISTS){LocalFree(sd);return err("Create protected data directory");}
    const DWORD attr=GetFileAttributesW(dir.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES||!(attr&FILE_ATTRIBUTE_DIRECTORY)||(attr&FILE_ATTRIBUTE_REPARSE_POINT)){LocalFree(sd);return "Unsafe data directory";}
    PSID owner=nullptr; PSECURITY_DESCRIPTOR existing=nullptr;
    const DWORD security=GetNamedSecurityInfoW(const_cast<wchar_t*>(dir.c_str()),SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION,&owner,nullptr,nullptr,nullptr,&existing);
    const bool trusted=security==ERROR_SUCCESS&&owner&&(IsWellKnownSid(owner,WinBuiltinAdministratorsSid)||IsWellKnownSid(owner,WinLocalSystemSid));
    if(existing)LocalFree(existing);
    if(!trusted){LocalFree(sd);return "Data directory is not owned by Administrators or SYSTEM";}
    const bool ok=SetFileSecurityW(dir.c_str(),DACL_SECURITY_INFORMATION|PROTECTED_DACL_SECURITY_INFORMATION,sd);
    LocalFree(sd);
    if(!ok)return err("Protect data directory");
    for(auto name:{"profile.dpapi","Nebula.conf.dpapi"}){
        auto w=wide(QDir::toNativeSeparators(path(name)));DWORD at=GetFileAttributesW(w.c_str());
        if(at!=INVALID_FILE_ATTRIBUTES&&(at&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)))return "Unsafe profile file";
    }
    return {};
}
QJsonObject Backend::readProfile(){auto b=decode(path("profile.dpapi"));auto p=QJsonDocument::fromJson(b).object();b.fill(0);return p;}
bool Backend::saveProfile(const QJsonObject &p){auto b=QJsonDocument(p).toJson(QJsonDocument::Compact);bool ok=encode(b,"NebulaProfile",path("profile.dpapi"));b.fill(0);return ok;}
bool Backend::writeConfig(const QByteArray &b){return !b.isEmpty()&&encode(b,"Nebula",path("Nebula.conf.dpapi"));}
int Backend::state(){
    Handle scm(OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT));if(!scm.h)return -1;
    Handle s(OpenServiceW(scm,svc,SERVICE_QUERY_STATUS));if(!s.h)return GetLastError()==ERROR_SERVICE_DOES_NOT_EXIST?SERVICE_STOPPED:-1;
    SERVICE_STATUS st{};return QueryServiceStatus(s,&st)?int(st.dwCurrentState):-1;
}
QString Backend::start(){
    if(state()!=SERVICE_STOPPED)return "Tunnel service is not stopped";
    if(!QFile::exists(QCoreApplication::applicationDirPath()+"/tunnel.dll")||!QFile::exists(QCoreApplication::applicationDirPath()+"/wireguard.dll"))return "Missing official WireGuard DLLs";
    Handle scm(OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT|SC_MANAGER_CREATE_SERVICE));if(!scm.h)return err("Open SCM");
    const auto exe=QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    const auto command=wide("\""+exe+"\" /service \""+QDir::toNativeSeparators(path("Nebula.conf.dpapi"))+"\"");
    Handle s(CreateServiceW(scm,svc,L"Nebula VPN Tunnel",SERVICE_ALL_ACCESS,SERVICE_WIN32_OWN_PROCESS,SERVICE_DEMAND_START,SERVICE_ERROR_NORMAL,command.c_str(),nullptr,nullptr,L"Nsi\0TcpIp\0\0",nullptr,nullptr));
    if(!s.h)return err("Create tunnel service");
    SERVICE_SID_INFO sid{SERVICE_SID_TYPE_UNRESTRICTED};
    if(!ChangeServiceConfig2W(s,SERVICE_CONFIG_SERVICE_SID_INFO,&sid)||!StartServiceW(s,0,nullptr)){auto e=err("Start tunnel service");DeleteService(s);return e;}
    return {};
}
QString Backend::stop(){
    Handle scm(OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT));if(!scm.h)return err("Open SCM");
    Handle s(OpenServiceW(scm,svc,SERVICE_STOP|SERVICE_QUERY_STATUS|DELETE));if(!s.h)return GetLastError()==ERROR_SERVICE_DOES_NOT_EXIST?QString():err("Open tunnel service");
    SERVICE_STATUS st{};if(!QueryServiceStatus(s,&st))return err("Read service status");
    if(st.dwCurrentState!=SERVICE_STOPPED&&st.dwCurrentState!=SERVICE_STOP_PENDING){
        if(!ControlService(s,SERVICE_CONTROL_STOP,&st)&&GetLastError()!=ERROR_SERVICE_NOT_ACTIVE)return err("Stop tunnel service");
    }
    for(int i=0;i<50;++i){if(QueryServiceStatus(s,&st)&&st.dwCurrentState==SERVICE_STOPPED)break;Sleep(100);}
    if(st.dwCurrentState!=SERVICE_STOPPED)return "Service did not stop; retry";
    if(!DeleteService(s)&&GetLastError()!=ERROR_SERVICE_MARKED_FOR_DELETE)return err("Remove tunnel service");
    return {};
}
int Backend::serviceMain(const wchar_t *config){
    auto m=loadDll(L"tunnel.dll");if(!m)return 1;
    using service=BOOL(__cdecl*)(LPCWSTR);
    auto fn=reinterpret_cast<service>(GetProcAddress(m,"WireGuardTunnelService"));
    return fn?fn(config):1;
}
TunnelStats Backend::stats(){
    TunnelStats result;auto m=loadDll(L"wireguard.dll");if(!m)return result;
    using Open=WIREGUARD_ADAPTER_HANDLE(WINAPI*)(LPCWSTR);
    using Close=void(WINAPI*)(WIREGUARD_ADAPTER_HANDLE);
    using Get=BOOL(WINAPI*)(WIREGUARD_ADAPTER_HANDLE,WIREGUARD_INTERFACE*,DWORD*);
    auto open=reinterpret_cast<Open>(GetProcAddress(m,"WireGuardOpenAdapter"));
    auto close=reinterpret_cast<Close>(GetProcAddress(m,"WireGuardCloseAdapter"));
    auto get=reinterpret_cast<Get>(GetProcAddress(m,"WireGuardGetConfiguration"));
    if(open&&close&&get){auto h=open(L"Nebula");if(h){
        DWORD size=4096;std::vector<BYTE> b(size);bool ok=get(h,reinterpret_cast<WIREGUARD_INTERFACE*>(b.data()),&size);
        if(!ok&&GetLastError()==ERROR_MORE_DATA&&size<=65536){SecureZeroMemory(b.data(),b.size());b.resize(size);ok=get(h,reinterpret_cast<WIREGUARD_INTERFACE*>(b.data()),&size);}
        if(ok&&size>=sizeof(WIREGUARD_INTERFACE)+sizeof(WIREGUARD_PEER)){
            auto i=reinterpret_cast<WIREGUARD_INTERFACE*>(b.data());
            if(i->PeersCount==1){auto p=reinterpret_cast<WIREGUARD_PEER*>(i+1);result={true,p->RxBytes,p->TxBytes,p->LastHandshake?qint64(p->LastHandshake/10000000ULL)-11644473600LL:0};}
        }
        SecureZeroMemory(b.data(),b.size());close(h);
    }}
    FreeLibrary(m);return result;
}

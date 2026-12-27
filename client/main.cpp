#include <windows.h>
#include <shellapi.h>
#include "backend.h"
#include "profile.h"
#include <QtWidgets>
#include <QtNetwork>
#include <QPainterPath>
#include <cmath>
class Graph final:public QWidget{
 QList<double> values,uploads;
public:
 explicit Graph(QWidget *parent=nullptr):QWidget(parent){setMinimumHeight(88);}
 void push(double rx,double tx){values<<rx;uploads<<tx;while(values.size()>60){values.removeFirst();uploads.removeFirst();}update();}
 void clear(){values.clear();uploads.clear();update();}
 void paintEvent(QPaintEvent*)override{
   QPainter p(this);p.setRenderHint(QPainter::Antialiasing);const auto r=rect().adjusted(4,6,-4,-8);
   p.setPen(QPen(QColor("#263348"),1));for(int i=0;i<4;i++){double y=r.top()+r.height()*i/3.;p.drawLine(QPointF(r.left(),y),QPointF(r.right(),y));}
   double mx=1;for(auto v:values)mx=qMax(mx,v);for(auto v:uploads)mx=qMax(mx,v);
   auto draw=[&](const QList<double>& list,QColor color){if(list.size()<2)return;QPainterPath line;for(int i=0;i<list.size();i++){QPointF pt(r.right()-(list.size()-1-i)*r.width()/59.,r.bottom()-list[i]/mx*r.height());if(!i)line.moveTo(pt);else line.lineTo(pt);}
      QPainterPath fill=line;fill.lineTo(r.right(),r.bottom());fill.lineTo(r.right()-(list.size()-1)*r.width()/59.,r.bottom());fill.closeSubpath();QColor c=color;c.setAlpha(22);p.fillPath(fill,c);p.setPen(QPen(color,2));p.drawPath(line);};
   draw(values,QColor("#8CBFFF"));draw(uploads,QColor("#64D8BB"));
 }
};
static QLabel* text(const QString &s,const char* name=nullptr){auto l=new QLabel(s);if(name)l->setObjectName(name);l->setWordWrap(true);return l;}
static QFrame* card(QVBoxLayout *parent){auto f=new QFrame;f->setObjectName("card");parent->addWidget(f);return f;}
static QString bytes(quint64 n){if(n>=1073741824)return QString::number(n/1073741824.,'f',2)+" GB";if(n>=1048576)return QString::number(n/1048576.,'f',1)+" MB";return QString::number(n/1024.,'f',1)+" KB";}
class Window final: public QWidget{
 QJsonObject profile;
 QNetworkAccessManager network;
 QLabel *status,*detail,*rxLabel,*txLabel,*totalLabel,*endpointLabel,*modeHint,*profileLabel,*msg,*handshakeLabel;
 QPushButton *connectBtn,*enrollBtn;
 QLineEdit *token,*routes;
 QComboBox *mode;
 Graph *graph;
 QStackedWidget *pages;
 QTimer timer;
 QElapsedTimer sampleTime;
 quint64 lastRx=0,lastTx=0;
 bool prior=false,busy=false;
 qint64 started=0;
 void showMessage(const QString& m){msg->setText(m);}
 void refreshProfile(){const bool enrolled=Profile::validEnrollment(profile);profileLabel->setText(enrolled?"Device registered · keys encrypted locally":"Device not registered");endpointLabel->setText(enrolled?profile.value("endpoint").toString():"Not registered");}
 void enroll(){
   if(busy||Backend::state()!=SERVICE_STOPPED)return;
   if(!QRegularExpression("^[a-f0-9]{64}$").match(token->text()).hasMatch()){showMessage("Enter the 64-character API token from your server.");return;}
   if(!Profile::validKey(profile.value("privateKey").toString())||!Profile::validKey(profile.value("publicKey").toString()))profile=Profile::newIdentity();
   if(!Profile::validKey(profile.value("publicKey").toString())||!Backend::saveProfile(profile)){showMessage("Could not save protected device identity.");return;}
   QNetworkRequest request(QUrl("http://127.0.0.1:8787/v1/enroll"));
   request.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
   request.setRawHeader("Authorization","Bearer "+token->text().toUtf8());
   request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
   request.setTransferTimeout(8000);
   busy=true;enrollBtn->setEnabled(false);showMessage("Registering device through SSH tunnel…");
   auto reply=network.post(request,QJsonDocument(QJsonObject{{"publicKey",profile.value("publicKey")}}).toJson(QJsonDocument::Compact));
   token->clear();
   connect(reply,&QNetworkReply::finished,this,[this,reply]{
      busy=false;reply->deleteLater();
      if(reply->error()!=QNetworkReply::NoError||reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()!=200){showMessage("Registration failed. Check SSH forwarding and API token.");return;}
      if(reply->bytesAvailable()>4096){showMessage("Invalid server response.");return;}
      auto data=QJsonDocument::fromJson(reply->readAll()).object();auto next=profile;
      for(auto key:{"address","serverPublicKey","endpoint"})next.insert(key,data.value(key));
      if(!Profile::validEnrollment(next)||!Backend::saveProfile(next)){showMessage("Invalid server profile or protected storage failure.");return;}
      profile=next;refreshProfile();showMessage("Device registered. Return to Connection.");
   });
 }
 void toggle(){
   if(busy)return;
   int st=Backend::state();
   if(st==SERVICE_STOPPED){
      if(!Profile::validEnrollment(profile)){pages->setCurrentIndex(1);showMessage("Register this device before connecting.");return;}
      if(auto e=Backend::stop();!e.isEmpty()){showMessage(e);return;}
      QByteArray cfg=Profile::config(profile,mode->currentIndex()==0,routes->text());
      if(cfg.isEmpty()){showMessage("Invalid routes. Enter IPv4 CIDRs or choose Full tunnel.");return;}
      bool saved=Backend::writeConfig(cfg);cfg.fill(0);
      if(!saved){showMessage("Unable to encrypt tunnel configuration.");return;}
      auto e=Backend::start();if(!e.isEmpty()){showMessage(e);return;}
      started=QDateTime::currentSecsSinceEpoch();showMessage("Waiting for authenticated WireGuard handshake…");
   }else if(st==SERVICE_RUNNING||st==SERVICE_START_PENDING||st==SERVICE_STOP_PENDING){
      started=0;auto e=Backend::stop();showMessage(e.isEmpty()?"Tunnel stopped. Normal network access restored.":e);
   }else showMessage("Cannot query service. Run installed application as administrator.");
   tick();
 }
 void tick(){
   const int st=Backend::state();
   const bool active=st==SERVICE_RUNNING;
   const bool stopped=st==SERVICE_STOPPED;
   const bool running=active||st==SERVICE_START_PENDING||st==SERVICE_STOP_PENDING;
   connectBtn->setText(running?"Disconnect":(stopped?"Connect":"Service unavailable"));
   connectBtn->setEnabled(!busy&&(running||stopped));
   enrollBtn->setEnabled(!busy&&stopped);token->setEnabled(!busy&&stopped);mode->setEnabled(stopped&&!busy);routes->setEnabled(stopped&&!busy&&mode->currentIndex()==1);
   if(active){
      const auto s=Backend::stats();const auto now=QDateTime::currentSecsSinceEpoch();
      const bool recent=s.valid&&s.handshake>0&&now-s.handshake>=0&&now-s.handshake<180;
      status->setText(recent?"Connected":"Establishing tunnel");
      status->setStyleSheet(recent?"color:#84E8C9":"color:#F4C784");
      detail->setText(recent?"Authenticated WireGuard tunnel":"Service running · waiting for recent handshake");
      handshakeLabel->setText(s.valid&&s.handshake>0?"Last handshake: "+QString::number(qMax<qint64>(0,now-s.handshake))+" s ago":"No verified handshake");
      if(s.valid){
        const double seconds=qMax(1.,sampleTime.elapsed()/1000.);
        const double down=prior&&s.rx>=lastRx?(s.rx-lastRx)*8./seconds/1000000.:0;
        const double up=prior&&s.tx>=lastTx?(s.tx-lastTx)*8./seconds/1000000.:0;
        rxLabel->setText(QString::number(down,'f',2)+" Mbps");txLabel->setText(QString::number(up,'f',2)+" Mbps");
        totalLabel->setText(bytes(s.rx)+" received  ·  "+bytes(s.tx)+" sent");
        graph->push(down,up);lastRx=s.rx;lastTx=s.tx;prior=true;sampleTime.restart();
      }else{prior=false;rxLabel->setText("— Mbps");txLabel->setText("— Mbps");totalLabel->setText("Counters unavailable");}
   }else{
      status->setText(running?"Changing connection":(stopped?"Disconnected":"Service unavailable"));status->setStyleSheet("color:#C1CDE0");
      detail->setText(running?"Windows tunnel service is transitioning":(stopped?"Your traffic is not protected by Nebula":"Check Windows service permissions."));
      handshakeLabel->setText("No active handshake");
      if(prior)graph->clear();prior=false;rxLabel->setText("— Mbps");txLabel->setText("— Mbps");totalLabel->setText("No active session");
   }
   if(started&&stopped&&QDateTime::currentSecsSinceEpoch()-started>4){showMessage("Service stopped unexpectedly; check Windows Event Viewer and upstream tunnel logs.");started=0;}
 }
public:
 Window(){
  setWindowTitle("Nebula VPN");setMinimumSize(660,640);resize(790,700);
  setStyleSheet(R"(
 QWidget{background:#0C1220;color:#E7EEF9;font-family:'Segoe UI';font-size:14px;}
 QFrame#card{background:#121B2B;border:1px solid #253246;border-radius:15px;}
 QLabel{background:transparent;} QLabel#muted{color:#91A1BA;font-size:12px;}
 QLabel#heading{font-size:25px;font-weight:650;} QLabel#status{font-size:34px;font-weight:650;}
 QLabel#metric{font-size:23px;font-weight:600;color:#BDD8FF;} QLabel#brand{font-size:20px;font-weight:700;color:#D7E6FF;}
 QPushButton{background:#1A293F;border:1px solid #30445F;border-radius:9px;padding:11px 18px;font-weight:600;}
 QPushButton:hover{background:#253B57;} QPushButton:disabled{color:#66768A;background:#151D2B;}
 QPushButton#primary{background:#A9CEFF;color:#101B2B;border:0;font-size:16px;padding:15px;} QPushButton#primary:hover{background:#C3DEFF;}
 QLineEdit,QComboBox{background:#0E1727;border:1px solid #30445F;border-radius:8px;padding:10px;color:#E7EEF9;}
 QLineEdit:focus,QComboBox:focus{border:1px solid #8CBFFF;} QComboBox::drop-down{border:none;width:26px;}
 QStackedWidget{background:transparent;} QToolTip{background:#17243A;color:white;}
 )");
  profile=Backend::readProfile();network.setProxy(QNetworkProxy::NoProxy);
  auto root=new QVBoxLayout(this);root->setContentsMargins(30,24,30,20);root->setSpacing(18);
  auto header=new QHBoxLayout;auto brand=text("◈  NEBULA VPN","brand");header->addWidget(brand);header->addStretch();
  auto navConnect=new QPushButton("Connection"),navSettings=new QPushButton("Settings");header->addWidget(navConnect);header->addWidget(navSettings);root->addLayout(header);
  pages=new QStackedWidget;root->addWidget(pages,1);auto home=new QWidget;auto setup=new QWidget;pages->addWidget(home);pages->addWidget(setup);
  connect(navConnect,&QPushButton::clicked,this,[this]{pages->setCurrentIndex(0);});connect(navSettings,&QPushButton::clicked,this,[this]{pages->setCurrentIndex(1);});
  auto h=new QVBoxLayout(home);h->setContentsMargins(0,0,0,0);h->setSpacing(14);
  auto hero=card(h);auto v=new QVBoxLayout(hero);v->setContentsMargins(24,22,24,22);v->setSpacing(9);
  auto eyebrow=text("PRIVATE CONNECTION  /  DE-01","muted");v->addWidget(eyebrow);
  status=text("Disconnected","status");v->addWidget(status);detail=text("Your traffic is not protected by Nebula","muted");v->addWidget(detail);
  connectBtn=new QPushButton("Connect");connectBtn->setObjectName("primary");v->addSpacing(12);v->addWidget(connectBtn);
  auto location=card(h);auto l=new QHBoxLayout(location);l->setContentsMargins(20,14,20,14);auto loc=new QVBoxLayout;loc->addWidget(text("Private VPN server",nullptr));endpointLabel=text("","muted");loc->addWidget(endpointLabel);l->addLayout(loc);l->addStretch();l->addWidget(text("WireGuardNT","muted"));
  auto metrics=card(h);auto m=new QVBoxLayout(metrics);m->setContentsMargins(20,14,20,14);auto columns=new QHBoxLayout;auto a=new QVBoxLayout;auto b=new QVBoxLayout;
  a->addWidget(text("DOWNLOAD","muted"));rxLabel=text("— Mbps","metric");a->addWidget(rxLabel);b->addWidget(text("UPLOAD","muted"));txLabel=text("— Mbps","metric");b->addWidget(txLabel);columns->addLayout(a,1);columns->addLayout(b,1);m->addLayout(columns);
  graph=new Graph;m->addWidget(graph);totalLabel=text("No active session","muted");m->addWidget(totalLabel);handshakeLabel=text("No active handshake","muted");m->addWidget(handshakeLabel);
  h->addStretch();
  auto s=new QVBoxLayout(setup);s->setContentsMargins(0,0,0,0);s->setSpacing(14);s->addWidget(text("Connection settings","heading"));
  auto device=card(s);auto d=new QVBoxLayout(device);d->setContentsMargins(20,18,20,18);d->addWidget(text("Device registration"));profileLabel=text("","muted");d->addWidget(profileLabel);
  d->addWidget(text("Start the SSH port-forward from the README. Paste your API token here; it is not saved.","muted"));
  token=new QLineEdit;token->setEchoMode(QLineEdit::Password);token->setPlaceholderText("API token");token->setMaxLength(64);d->addWidget(token);enrollBtn=new QPushButton("Register device");d->addWidget(enrollBtn);
  auto routing=card(s);auto r=new QVBoxLayout(routing);r->setContentsMargins(20,18,20,18);r->addWidget(text("Traffic routing"));mode=new QComboBox;mode->addItems({"Full tunnel · Kill Switch enabled","Split tunnel · selected IPv4 networks"});r->addWidget(mode);
  modeHint=text("All IPv4 traffic is routed through the VPN; IPv6 internet is blocked. The upstream firewall is active while the tunnel service runs.","muted");r->addWidget(modeHint);
  routes=new QLineEdit;routes->setPlaceholderText("Example: 203.0.113.0/24, 1.1.1.1/32");r->addWidget(routes);s->addStretch();
  msg=text("","muted");root->addWidget(msg);refreshProfile();
  connect(connectBtn,&QPushButton::clicked,this,[this]{toggle();});connect(enrollBtn,&QPushButton::clicked,this,[this]{enroll();});
  connect(&network,&QNetworkAccessManager::finished,this,[this](QNetworkReply*){tick();});
  connect(mode,&QComboBox::currentIndexChanged,this,[this](int index){modeHint->setText(index==0?"All IPv4 traffic is routed through the VPN; IPv6 internet is blocked. The upstream firewall is active while the tunnel service runs.":"Only selected IPv4 CIDRs use the VPN. Other traffic and DNS may use the ordinary connection. Kill Switch is disabled.");tick();});
  connect(&timer,&QTimer::timeout,this,[this]{tick();});sampleTime.start();timer.start(1000);tick();
 }
};
int main(int argc,char **argv){
 int n=0;auto args=CommandLineToArgvW(GetCommandLineW(),&n);
 if(args&&n==3&&QString::fromWCharArray(args[1])=="/service"){
    QCoreApplication app(argc,argv);const int rc=Backend::serviceMain(args[2]);LocalFree(args);return rc;
 }
 if(args&&n==2&&QString::fromWCharArray(args[1])=="/stop"){
    QCoreApplication app(argc,argv);LocalFree(args);return Backend::stop().isEmpty()?0:1;
 }
 if(args)LocalFree(args);
 QApplication app(argc,argv);app.setApplicationName("Nebula VPN");app.setFont(QFont("Segoe UI",10));
 const auto error=Backend::initialize();if(!error.isEmpty()){QMessageBox::critical(nullptr,"Nebula VPN",error);return 1;}
 Window w;w.show();return app.exec();
}

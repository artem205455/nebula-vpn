#include <windows.h>
#include <shellapi.h>
#include "backend.h"
#include "profile.h"
#include <QtWidgets>
#include <QtNetwork>
#include <QPainterPath>
#include <QRawFont>
#include <QFontDatabase>
#include <cmath>

namespace {
QLabel *label(const QString &s,const char *role=nullptr){
    auto *l=new QLabel(s);
    if(role)l->setObjectName(role);
    l->setWordWrap(true);
    return l;
}
QLabel *centered(const QString &s,const char *role=nullptr){
    auto *l=label(s,role);l->setAlignment(Qt::AlignCenter);return l;
}
class Backdrop final:public QWidget {
    QPixmap planet{":/nebula/planet.png"};
public:
    using QWidget::QWidget;
protected:
    void paintEvent(QPaintEvent*) override{
        QPainter p(this);p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.fillRect(rect(),QColor("#070b14"));
        if(!planet.isNull()){
            const QSizeF sz=planet.size().scaled(size(),Qt::KeepAspectRatioByExpanding);
            p.drawPixmap(QRectF((width()-sz.width())/2,(height()-sz.height())/2,sz.width(),sz.height()),planet,QRectF(planet.rect()));
        }else{
            // The bundled planet art is preferred. Keep a deliberate fallback for missing assets.
            const qreal d=width()*0.83;const QPointF c(width()/2.,height()*0.36);
            QRadialGradient glow(c,d*.73);glow.setColorAt(0,QColor("#203a63"));glow.setColorAt(.68,QColor("#193454"));glow.setColorAt(1,QColor(7,11,20,0));
            p.setPen(Qt::NoPen);p.setBrush(glow);p.drawEllipse(c,d*.73,d*.73);
            QRadialGradient globe(c-QPointF(d*.22,d*.36),d*.83);globe.setColorAt(0,QColor("#8bb5df"));globe.setColorAt(.35,QColor("#345d89"));globe.setColorAt(.72,QColor("#14283f"));globe.setColorAt(1,QColor("#070c16"));
            p.setBrush(globe);p.setPen(QPen(QColor("#5f95c2"),1.2));p.drawEllipse(c,d*.5,d*.5);
        }
        QLinearGradient shade(0,0,0,height());
        shade.setColorAt(0,QColor(5,9,17,185));shade.setColorAt(.16,QColor(5,9,17,35));
        shade.setColorAt(.43,QColor(5,9,17,15));shade.setColorAt(.65,QColor(5,9,17,155));shade.setColorAt(1,QColor("#070b14"));
        p.fillRect(rect(),shade);
    }
};
class PowerButton final:public QPushButton {
    bool connected_=false;
    bool pending_=false;
public:
    explicit PowerButton(QWidget *parent=nullptr):QPushButton(parent){
        setFixedSize(148,148);setCursor(Qt::PointingHandCursor);setAccessibleName("Connect VPN");
        setToolTip("Connect or disconnect");setFocusPolicy(Qt::StrongFocus);
    }
    void setConnection(bool connected,bool pending){
        if(connected_==connected&&pending_==pending)return;
        connected_=connected;pending_=pending;update();
    }
protected:
    void paintEvent(QPaintEvent*) override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const QPointF c(width()/2.,height()/2.);
        const QColor accent=connected_?QColor("#87e7cf"):(pending_?QColor("#e7c58b"):QColor("#b5d6fc"));
        QRadialGradient glow(c,72);
        QColor edge=accent;edge.setAlpha(connected_?42:18);
        glow.setColorAt(0,QColor(10,21,39,0));glow.setColorAt(.63,edge);glow.setColorAt(1,QColor(0,0,0,0));
        p.setPen(Qt::NoPen);p.setBrush(glow);p.drawEllipse(c,73,73);
        QColor orbit=accent;orbit.setAlpha(connected_?110:46);
        p.setBrush(Qt::NoBrush);p.setPen(QPen(orbit,1));p.drawEllipse(c,65,65);
        const qreal r=isDown()?52:55;
        QRadialGradient face(c-QPointF(12,15),r*1.85);
        face.setColorAt(0,QColor(isEnabled()?"#253f58":"#1d2937"));
        face.setColorAt(1,QColor("#101c2c"));
        p.setBrush(face);
        QColor border=accent;border.setAlpha(underMouse()&&isEnabled()?235:135);
        p.setPen(QPen(border,hasFocus()?2.4:1.5));p.drawEllipse(c,r,r);
        QColor symbol=accent;if(!isEnabled())symbol.setAlpha(100);
        p.setBrush(Qt::NoBrush);p.setPen(QPen(symbol,3.5,Qt::SolidLine,Qt::RoundCap));
        p.drawArc(QRectF(c.x()-18,c.y()-18,36,36),48*16,-276*16);
        p.drawLine(QPointF(c.x(),c.y()-23),QPointF(c.x(),c.y()-4));
    }
};
class SettingsButton final:public QPushButton {
    bool back_;
public:
    explicit SettingsButton(bool back=false):back_(back){
        setFixedSize(42,42);setCursor(Qt::PointingHandCursor);setToolTip(back?"Back":"Settings");setAccessibleName(back?"Back":"Settings");
    }
protected:
    void paintEvent(QPaintEvent*) override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        if(underMouse()||hasFocus()){p.setPen(Qt::NoPen);p.setBrush(QColor(151,185,225,22));p.drawRoundedRect(rect().adjusted(1,1,-1,-1),12,12);}
        p.setPen(QPen(QColor("#bacbe0"),1.7,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));p.setBrush(Qt::NoBrush);
        if(back_){p.drawLine(25,12,16,21);p.drawLine(16,21,25,30);return;}
        const QPointF c(21,21);QPainterPath shape;
        constexpr double pi=3.14159265358979323846;
        for(int i=0;i<32;++i){const double a=i*pi/16.;const auto r=(i%4==0||i%4==3)?8.2:11.;const QPointF pt(c.x()+r*std::cos(a),c.y()+r*std::sin(a));if(i)shape.lineTo(pt);else shape.moveTo(pt);}
        shape.closeSubpath();p.drawPath(shape);p.drawEllipse(c,3.6,3.6);
    }
};
class Window final:public QWidget{
    QJsonObject profile;
    QNetworkAccessManager network;
    QLabel *status=nullptr,*rxLabel=nullptr,*txLabel=nullptr,*locationLabel=nullptr,*profileLabel=nullptr,*homeMessage=nullptr,*setupMessage=nullptr,*modeHint=nullptr;
    PowerButton *power=nullptr;
    QPushButton *enrollBtn=nullptr;
    QLineEdit *token=nullptr,*routes=nullptr,*locationEdit=nullptr;
    QComboBox *mode=nullptr;
    QStackedWidget *pages=nullptr;
    QTimer timer;
    QElapsedTimer sampleTime;
    quint64 lastRx=0,lastTx=0;
    bool prior=false,busy=false,preview=false;
    qint64 started=0;
    int serviceState()const{return preview?SERVICE_STOPPED:Backend::state();}
    void message(const QString&m){homeMessage->setText(m);setupMessage->setText(m);}
    void showHome(){pages->setCurrentIndex(0);homeMessage->clear();}
    void showSettings(){pages->setCurrentIndex(1);setupMessage->clear();}
    void refreshProfile(){
        const bool enrolled=Profile::validEnrollment(profile);
        profileLabel->setText(enrolled?"Device registered · keys encrypted locally":"Device not registered");
        const QString name=profile.value("locationLabel").toString().trimmed();
        locationLabel->setText(name.isEmpty()?"Germany":name);
    }
    void enroll(){
        if(preview||busy||serviceState()!=SERVICE_STOPPED)return;
        if(!QRegularExpression("^[a-f0-9]{64}$").match(token->text()).hasMatch()){message("Enter the 64-character API token from your server.");return;}
        if(!Profile::validKey(profile.value("privateKey").toString())||!Profile::validKey(profile.value("publicKey").toString()))profile=Profile::newIdentity();
        if(!Profile::validKey(profile.value("publicKey").toString())||!Backend::saveProfile(profile)){message("Could not save protected device identity.");return;}
        const QString displayLocation=locationEdit->text().trimmed();
        QNetworkRequest request(QUrl("http://127.0.0.1:8787/v1/enroll"));
        request.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
        request.setRawHeader("Authorization","Bearer "+token->text().toUtf8());
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        request.setTransferTimeout(8000);busy=true;enrollBtn->setEnabled(false);message("Registering through the SSH tunnel…");
        auto reply=network.post(request,QJsonDocument(QJsonObject{{"publicKey",profile.value("publicKey")}}).toJson(QJsonDocument::Compact));
        token->clear();
        connect(reply,&QNetworkReply::finished,this,[this,reply,displayLocation]{
            busy=false;reply->deleteLater();
            if(reply->error()!=QNetworkReply::NoError||reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()!=200){message("Registration failed. Check SSH forwarding and API token.");tick();return;}
            if(reply->bytesAvailable()>4096){message("Invalid server response.");tick();return;}
            auto data=QJsonDocument::fromJson(reply->readAll()).object();auto next=profile;
            for(auto key:{"address","serverPublicKey","endpoint"})next.insert(key,data.value(key));
            next.insert("locationLabel",displayLocation.isEmpty()?QString("Germany"):displayLocation);
            if(!Profile::validEnrollment(next)||!Backend::saveProfile(next)){message("Invalid server profile or protected storage failure.");tick();return;}
            profile=next;refreshProfile();showHome();message("Device ready. Press Connect.");tick();
        });
    }
    void toggle(){
        if(busy)return;
        const int st=serviceState();
        if(st==SERVICE_STOPPED){
            if(!Profile::validEnrollment(profile)||preview){showSettings();message("Register this device before connecting.");return;}
            if(auto e=Backend::stop();!e.isEmpty()){message(e);return;}
            QByteArray cfg=Profile::config(profile,mode->currentIndex()==0,routes->text());
            if(cfg.isEmpty()){showSettings();message("Invalid routes. Enter IPv4 CIDRs or choose Full tunnel.");return;}
            const bool saved=Backend::writeConfig(cfg);cfg.fill(0);
            if(!saved){message("Unable to encrypt tunnel configuration.");return;}
            const auto e=Backend::start();if(!e.isEmpty()){message(e);return;}
            started=QDateTime::currentSecsSinceEpoch();message({});
        }else if(st==SERVICE_RUNNING||st==SERVICE_START_PENDING||st==SERVICE_STOP_PENDING){
            started=0;const auto e=Backend::stop();message(e);
        }else message("Cannot query the Windows tunnel service.");
        tick();
    }
    void tick(){
        const int st=serviceState();const bool stopped=st==SERVICE_STOPPED,active=st==SERVICE_RUNNING;
        const bool running=active||st==SERVICE_START_PENDING||st==SERVICE_STOP_PENDING;
        bool recent=false;
        power->setEnabled(!busy&&(running||stopped));power->setAccessibleName(running?"Disconnect VPN":"Connect VPN");
        power->setToolTip(running?"Disconnect":"Connect");
        enrollBtn->setEnabled(!preview&&!busy&&stopped);token->setEnabled(!busy&&stopped);
        locationEdit->setEnabled(!busy&&stopped);mode->setEnabled(stopped&&!busy);routes->setEnabled(stopped&&!busy&&mode->currentIndex()==1);
        if(active&&!preview){
            const auto s=Backend::stats();const auto now=QDateTime::currentSecsSinceEpoch();
            recent=s.valid&&s.handshake>0&&now-s.handshake>=0&&now-s.handshake<180;
            if(s.valid){
                const double seconds=qMax(1.,sampleTime.elapsed()/1000.);
                const double down=prior&&s.rx>=lastRx?(s.rx-lastRx)*8./seconds/1000000.:0;
                const double up=prior&&s.tx>=lastTx?(s.tx-lastTx)*8./seconds/1000000.:0;
                rxLabel->setText(QString::number(down,'f',2));txLabel->setText(QString::number(up,'f',2));
                lastRx=s.rx;lastTx=s.tx;prior=true;sampleTime.restart();
            }else{prior=false;rxLabel->setText("—");txLabel->setText("—");}
        }else{prior=false;rxLabel->setText("—");txLabel->setText("—");}
        power->setConnection(recent,running&&!recent);
        status->setText(recent?"Connected":running?"Connecting…":stopped?"Disconnected":"Unavailable");
        status->setStyleSheet(recent?"color:#89e5cd":running?"color:#e8c58b":"color:#becbdd");
        if(started&&stopped&&QDateTime::currentSecsSinceEpoch()-started>4){message("Tunnel stopped unexpectedly. Check the Windows service log.");started=0;}
    }
    QWidget *metric(const QString &caption,QLabel **value){
        auto *w=new QWidget;auto*l=new QVBoxLayout(w);l->setContentsMargins(0,0,0,0);l->setSpacing(4);
        l->addWidget(centered(caption,"micro"));
        auto *row=new QHBoxLayout;row->setSpacing(5);row->addStretch();
        *value=label("—","speed");(*value)->setWordWrap(false);row->addWidget(*value,0,Qt::AlignBaseline);
        auto*unit=label("Mbps","unit");row->addWidget(unit,0,Qt::AlignBaseline);row->addStretch();l->addLayout(row);return w;
    }
public:
    explicit Window(bool previewMode=false):preview(previewMode){
        setWindowTitle("Nebula VPN");setMinimumSize(390,610);resize(420,660);
        setStyleSheet(R"(
            QWidget#window{background:#070b14;color:#edf2f9;}
            QWidget{font-family:'Manrope';font-size:14px;color:#e8eef6;}
            QLabel{background:transparent;}
            QLabel#brand{font-size:17px;font-weight:650;color:#dce6f4;}
            QLabel#status{font-size:18px;font-weight:600;}
            QLabel#micro{font-size:11px;color:#879ab0;font-weight:600;}
            QLabel#location{font-size:23px;font-weight:650;color:#f0f4fa;}
            QLabel#speed{font-size:26px;font-weight:600;color:#f2f5fb;}
            QLabel#unit{font-size:11px;color:#8294aa;}
            QLabel#muted{font-size:12px;color:#9aacc0;}
            QLabel#message{font-size:12px;color:#d9ba87;}
            QLabel#heading{font-size:23px;font-weight:650;}
            QFrame#panel{background-color:rgba(16,26,43,218);border:1px solid #28394e;border-radius:17px;}
            QPushButton#action{background:#c2dcfa;color:#101a2a;border:0;border-radius:10px;padding:12px;font-weight:650;}
            QPushButton#action:hover{background:#d8e9fc;}
            QPushButton#action:disabled{background:#22324a;color:#758398;}
            QLineEdit,QComboBox{background:#111b2b;border:1px solid #304158;border-radius:9px;padding:10px;color:#eff4fb;}
            QLineEdit:focus,QComboBox:focus{border-color:#97bde9;}
            QComboBox QAbstractItemView{background:#142036;color:#eff4fb;selection-background-color:#2b4668;}
            QToolTip{background:#142036;color:#e8eef6;border:1px solid #34495f;padding:6px;}
        )");
        setObjectName("window");
        if(!preview)profile=Backend::readProfile();
        network.setProxy(QNetworkProxy::NoProxy);
        auto *root=new QVBoxLayout(this);root->setContentsMargins(0,0,0,0);root->setSpacing(0);
        pages=new QStackedWidget;root->addWidget(pages);
        auto *home=new Backdrop;auto *setup=new QWidget;
        pages->addWidget(home);pages->addWidget(setup);
        auto*h=new QVBoxLayout(home);h->setContentsMargins(26,20,26,24);h->setSpacing(0);
        auto*header=new QHBoxLayout;header->setSpacing(0);header->addWidget(label("NEBULA","brand"));header->addStretch();auto*gear=new SettingsButton;header->addWidget(gear);h->addLayout(header);
        h->addStretch(8);
        auto*center=new QVBoxLayout;center->setSpacing(2);
        power=new PowerButton;center->addWidget(power,0,Qt::AlignHCenter);
        status=centered("Disconnected","status");center->addWidget(status);h->addLayout(center);
        h->addStretch(11);
        h->addWidget(centered("LOCATION","micro"));h->addSpacing(7);locationLabel=centered("Germany","location");h->addWidget(locationLabel);
        h->addSpacing(26);
        auto*stats=new QFrame;stats->setObjectName("panel");auto*sr=new QHBoxLayout(stats);sr->setContentsMargins(12,17,12,17);sr->setSpacing(0);
        sr->addWidget(metric("DOWNLOAD",&rxLabel),1);auto*sep=new QFrame;sep->setFixedWidth(1);sep->setStyleSheet("background:#2b3a50;border:none;");sr->addWidget(sep);
        sr->addWidget(metric("UPLOAD",&txLabel),1);h->addWidget(stats);
        homeMessage=centered("","message");homeMessage->setMinimumHeight(24);h->addSpacing(10);h->addWidget(homeMessage);

        auto*s=new QVBoxLayout(setup);s->setContentsMargins(25,20,25,24);s->setSpacing(13);
        auto*sh=new QHBoxLayout;auto*back=new SettingsButton(true);sh->addWidget(back);sh->addWidget(label("Settings","heading"));sh->addStretch();s->addLayout(sh);
        s->addSpacing(5);
        auto*device=new QFrame;device->setObjectName("panel");auto*d=new QVBoxLayout(device);d->setContentsMargins(16,16,16,16);d->setSpacing(10);
        d->addWidget(label("Device registration","status"));profileLabel=label("","muted");d->addWidget(profileLabel);
        d->addWidget(label("Open the SSH port-forward from the README, then enter your API token. It is not saved.","muted"));
        token=new QLineEdit;token->setEchoMode(QLineEdit::Password);token->setPlaceholderText("API token");token->setMaxLength(64);d->addWidget(token);
        locationEdit=new QLineEdit(profile.value("locationLabel").toString("Germany"));locationEdit->setMaxLength(32);locationEdit->setPlaceholderText("Location label");locationEdit->setAccessibleName("Location label");d->addWidget(locationEdit);
        enrollBtn=new QPushButton("Register device");enrollBtn->setObjectName("action");d->addWidget(enrollBtn);s->addWidget(device);
        auto*routing=new QFrame;routing->setObjectName("panel");auto*r=new QVBoxLayout(routing);r->setContentsMargins(16,16,16,16);r->setSpacing(10);
        r->addWidget(label("Traffic routing","status"));mode=new QComboBox;mode->addItems({"Full tunnel","Split tunnel (IPv4 CIDRs)"});r->addWidget(mode);
        modeHint=label("Kill Switch is active while the tunnel service runs. IPv6 internet is blocked.","muted");r->addWidget(modeHint);
        routes=new QLineEdit;routes->setPlaceholderText("IPv4 CIDRs");r->addWidget(routes);s->addWidget(routing);
        setupMessage=label("","message");s->addWidget(setupMessage);s->addStretch();
        connect(gear,&QPushButton::clicked,this,[this]{showSettings();});
        connect(back,&QPushButton::clicked,this,[this]{showHome();});
        connect(power,&QPushButton::clicked,this,[this]{toggle();});
        connect(enrollBtn,&QPushButton::clicked,this,[this]{enroll();});
        connect(mode,&QComboBox::currentIndexChanged,this,[this](int index){
            modeHint->setText(index==0?"Kill Switch is active while the tunnel service runs. IPv6 internet is blocked.":"Only selected IPv4 networks use the VPN. Kill Switch is off; other traffic and DNS may go directly.");
            tick();
        });
        connect(&timer,&QTimer::timeout,this,[this]{tick();});sampleTime.start();refreshProfile();tick();if(!preview)timer.start(1000);
    }
    bool screenshot(const QString &directory){
        if(!preview||!QDir().mkpath(directory))return false;
        showHome();QApplication::processEvents();
        const bool home=grab().save(QDir(directory).filePath("home.png"));
        power->click();QApplication::processEvents();
        const bool routed=pages->currentIndex()==1;
        const bool setup=grab().save(QDir(directory).filePath("settings.png"));
        showHome();return home&&setup&&routed;
    }
};
}
int main(int argc,char **argv){
    int n=0;auto args=CommandLineToArgvW(GetCommandLineW(),&n);
    if(args&&n==3&&QString::fromWCharArray(args[1])=="/service"){
        QCoreApplication app(argc,argv);const int rc=Backend::serviceMain(args[2]);LocalFree(args);return rc;
    }
    if(args&&n==2&&QString::fromWCharArray(args[1])=="/stop"){
        QCoreApplication app(argc,argv);LocalFree(args);return Backend::stop().isEmpty()?0:1;
    }
    const bool preview=args&&n==3&&QString::fromWCharArray(args[1])=="--preview";
    const QString output=preview?QString::fromWCharArray(args[2]):QString();
    if(args)LocalFree(args);
    QApplication app(argc,argv);app.setApplicationName("Nebula VPN");
    const int regular=QFontDatabase::addApplicationFont(":/nebula/Manrope_400Regular.ttf");
    const int bold=QFontDatabase::addApplicationFont(":/nebula/Manrope_700Bold.ttf");
    if(regular<0||bold<0){if(preview)return 2;}
    app.setFont(QFont(regular>=0?"Manrope":"Segoe UI",10));
    if(preview){const auto font=QRawFont::fromFont(app.font());if(!font.isValid()||!font.supportsCharacter(QChar('N'))||!font.supportsCharacter(QChar('0')))return 3;}
    if(!preview){const auto error=Backend::initialize();if(!error.isEmpty()){QMessageBox::critical(nullptr,"Nebula VPN",error);return 1;}}
    Window w(preview);w.show();
    if(preview){QTimer::singleShot(150,&w,[&]{app.exit(w.screenshot(output)?0:1);});}
    return app.exec();
}

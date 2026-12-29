// SPDX-License-Identifier: GPL-2.0-or-later
// Native OBS 33.0.3 x64 MusicOverlay dock, copyright 2026 SHADNI.
// Uses the exact upstream OBS frontend and obs-browser panel interface.
#include <obs-module.h>
#include <obs-frontend-api.h>
#include <util/config-file.h>
#include "browser-panel.hpp"
#include <QApplication>
#include <QDockWidget>
#include <QEvent>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMenu>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QNetworkProxy>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRandomGenerator>
#include <QSignalBlocker>
#include <QTcpServer>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <QPushButton>
#include <QPainter>
#include <QPalette>
#include <QSizePolicy>
#include <QFrame>
#include <QDialog>
#include <QMessageBox>
#include <QUrlQuery>
#include <cmath>
#include <QDialogButtonBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QFile>
#include <QDir>
#include <QSaveFile>
#include <QEventLoop>
#include <QVector>
#include <graphics/vec2.h>
#include <unordered_set>
#include <algorithm>
#include <QVBoxLayout>
#include <QWidget>
#include <QJsonDocument>
#include <QJsonObject>
#include <QElapsedTimer>
#include <QUrl>
#include <windows.h>
#include <memory>
#include <cstring>

OBS_DECLARE_MODULE()

namespace {
constexpr char kDockId[] = "music-overlay-native-dock";
constexpr char kTitle[] = "MusicOverlay";
constexpr char kObsVersion[] = "33.0.3";
constexpr char kQtVersion[] = "6.11.1";
constexpr char kVersion[] = "4.2.16";
constexpr int kPanelVersion = 3;
constexpr quint16 kDefaultPort=17831;
constexpr quint16 kMinPort=17831;
constexpr quint16 kMaxPort=17931;
QString localUrl(quint16 port,const char *path)
{
    return QStringLiteral("http://127.0.0.1:%1%2").arg(port).arg(QString::fromLatin1(path));
}
QString configFile(const char *rel)
{
    char *raw=obs_module_config_path(rel);QString path=raw?QString::fromUtf8(raw):QString();if(raw)bfree(raw);
    return path.isEmpty()?path:QFileInfo(path).absoluteFilePath();
}
quint16 loadPort()
{
    const QString path=configFile("local-port.json");QFile f(path);
    if(path.isEmpty()||!f.open(QIODevice::ReadOnly)||f.size()>4096)return kDefaultPort;
    const QJsonObject obj=QJsonDocument::fromJson(f.readAll()).object();
    const int value=obj.value("port").toInt(-1);
    return value>=kMinPort&&value<=kMaxPort?static_cast<quint16>(value):kDefaultPort;
}
bool savePort(quint16 port)
{
    const QString path=configFile("local-port.json");
    if(path.isEmpty()||!QDir().mkpath(QFileInfo(path).absolutePath()))return false;
    QSaveFile f(path);f.setDirectWriteFallback(false);if(!f.open(QIODevice::WriteOnly))return false;
    const QByteArray bytes=QJsonDocument(QJsonObject{{QStringLiteral("port"),int(port)}}).toJson(QJsonDocument::Compact);
    return f.write(bytes)==bytes.size()&&f.commit();
}
QJsonObject loadDockPreferences()
{
    const QString path=configFile("dock-ui.json");QFile f(path);
    if(path.isEmpty()||!f.open(QIODevice::ReadOnly)||f.size()>4096)return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}
bool saveDockFlag(const char *key,bool value)
{
    const QString path=configFile("dock-ui.json");
    if(path.isEmpty()||!QDir().mkpath(QFileInfo(path).absolutePath()))return false;
    auto obj=loadDockPreferences();obj.insert(QString::fromLatin1(key),value);
    QSaveFile f(path);f.setDirectWriteFallback(false);if(!f.open(QIODevice::WriteOnly))return false;
    const QByteArray bytes=QJsonDocument(obj).toJson(QJsonDocument::Compact);
    return f.write(bytes)==bytes.size()&&f.commit();
}
bool loadToolbarCollapsed(){return loadDockPreferences().value("toolbarCollapsed").toBool(false);}
bool saveToolbarCollapsed(bool collapsed){return saveDockFlag("toolbarCollapsed",collapsed);}
bool freePort(quint16 port)
{
    QTcpServer probe;return probe.listen(QHostAddress::LocalHost,port);
}
bool validPort(int port){return port>=kMinPort&&port<=kMaxPort;}
QString portableDataDir()
{
    // Respect explicit process-scoped QA data. For normal installations, leave
    // the historical LOCALAPPDATA path unchanged. Portable instances keep
    // their metadata/credentials separate in their own OBS config root.
    const QString actual=configFile("");
    const QString appData=qEnvironmentVariable("APPDATA");
    if(actual.isEmpty()||appData.isEmpty())return {};
    const QString normal=QDir::cleanPath(QDir(appData).filePath(QStringLiteral("obs-studio")));
    const QString clean=QDir::cleanPath(actual);
    if(clean.compare(normal,Qt::CaseInsensitive)==0||clean.startsWith(normal+QStringLiteral("/"),Qt::CaseInsensitive))return {};
    return QDir(clean).filePath(QStringLiteral("local-data"));
}

constexpr char kOverlayName[] = "MusicOverlay — Плашка";
using SourcePtr=std::unique_ptr<obs_source_t,decltype(&obs_source_release)>;
using DataPtr=std::unique_ptr<obs_data_t,decltype(&obs_data_release)>;
bool isOurBrowserSource(obs_source_t *src,const char *url)
{
    const char *id=src?obs_source_get_unversioned_id(src):nullptr;
    if(!id||std::strcmp(id,"browser_source")!=0)return false;
    DataPtr cfg(obs_source_get_settings(src),obs_data_release);
    return cfg&&!obs_data_get_bool(cfg.get(),"is_local_file")&&
        std::strcmp(obs_data_get_string(cfg.get(),"url"),url)==0;
}
bool otherLocalEndpoint(obs_source_t *src,const char *url)
{
    const char *id=src?obs_source_get_unversioned_id(src):nullptr;if(!id||std::strcmp(id,"browser_source")!=0)return false;
    DataPtr cfg(obs_source_get_settings(src),obs_data_release);if(!cfg||obs_data_get_bool(cfg.get(),"is_local_file"))return false;
    const QUrl value(QString::fromUtf8(obs_data_get_string(cfg.get(),"url")),QUrl::StrictMode),target(QString::fromUtf8(url));
    return value.isValid()&&value.scheme()==QStringLiteral("http")&&
        (value.host()==QStringLiteral("127.0.0.1")||value.host()==QStringLiteral("localhost"))&&validPort(value.port())&&
        value.path()==target.path()&&!value.hasQuery()&&!value.hasFragment()&&value.userName().isEmpty()&&value.password().isEmpty()&&value!=target;
}
struct PlayerSceneScan {
    std::unordered_set<obs_scene_t *> visited;
    unsigned found=0,otherPortFound=0;
    bool shown=false;
};
// Never mutate existing items. Visit groups/nested scenes, including hidden ones,
// and guard cyclical scene references. The only modification is an explicitly
// requested new top-level scene item if this exact player is absent.
void scanScene(obs_scene_t *scene,PlayerSceneScan &result,const char *url,bool parentShown=true)
{
    if(!scene||!result.visited.insert(scene).second)return;
    struct Context { PlayerSceneScan *result; const char *url; bool shown; } ctx{&result,url,parentShown};
    obs_scene_enum_items(scene,[](obs_scene_t *,obs_sceneitem_t *item,void *opaque){
        auto &c=*static_cast<Context *>(opaque);
        auto *source=obs_sceneitem_get_source(item);
        const bool shown=c.shown&&obs_sceneitem_visible(item);
        if(isOurBrowserSource(source,c.url)){++c.result->found;c.result->shown|=shown;}
        else if(otherLocalEndpoint(source,c.url))++c.result->otherPortFound;
        else if(obs_sceneitem_is_group(item))scanScene(obs_sceneitem_group_get_scene(item),*c.result,c.url,shown);
        else if(source&&obs_source_is_scene(source))scanScene(obs_scene_from_source(source),*c.result,c.url,shown);
        return true;
    },&ctx);
}


QString ownFile(const char *rel)
{
    char *raw=obs_module_file(rel);
    QString value=raw?QString::fromUtf8(raw):QString();
    if(raw)bfree(raw);
    return value.isEmpty()?value:QFileInfo(value).absoluteFilePath();
}
QByteArray randomToken()
{
    QByteArray bytes(32, Qt::Uninitialized);
    for(int i=0;i<32;i+=4){
        const quint32 word=QRandomGenerator::system()->generate();
        std::memcpy(bytes.data()+i,&word,sizeof(word));
    }
    return bytes.toHex();
}

// Own and fully paint the native header/rows: stale glyphs from the previous
// startup label must never show through after a CEF child is resized/reparented.
class SolidPanel final : public QWidget {
public:
    explicit SolidPanel(QWidget *parent=nullptr):QWidget(parent){
        setAttribute(Qt::WA_OpaquePaintEvent,true);
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.fillRect(rect(),palette().brush(QPalette::Window));
    }
};
void fitButton(QAbstractButton *button)
{
    button->setMinimumHeight(qMax(button->sizeHint().height(),button->fontMetrics().height()+14));
    button->setSizePolicy(QSizePolicy::Minimum,QSizePolicy::Fixed);
    // Use the active OBS palette (including light themes), not fixed colors.
    button->setStyleSheet(QStringLiteral("QAbstractButton { background: palette(button); color: palette(button-text); border: 1px solid palette(mid); border-radius: 10px; padding: 4px 8px; } QAbstractButton:hover { border-color: palette(highlight); } QAbstractButton:pressed { background: palette(dark); } QAbstractButton:checked { background: palette(highlight); color: palette(highlighted-text); } QAbstractButton:disabled { color: palette(mid); }"));
}
class DockController final : public QObject {
    QPointer<QWidget> panel_;
    QPointer<QDockWidget> dock_;
    QPointer<QWidget> browserHost_,header_;
    QPointer<QWidget> toolbarRow_,actionsRow_;
    QPointer<QLabel> status_;
    QPointer<QToolButton> retry_,top_,return_,panelToggle_,toolbarToggle_;
    QPointer<QWidget> panelSeparator_;
    bool panelCollapsed_=false,toolbarCollapsed_=false,statusWanted_=true;
    QSize savedDockSize_;
    QPointer<QPushButton> addOverlay_;
    QPointer<QToolButton> removeOverlay_;
    QTimer removalTimer_;bool removing_=false;
    QPointer<QCefWidget> browser_;
    QVBoxLayout *browserLayout_=nullptr;
    std::unique_ptr<QCef> cef_;
    QNetworkAccessManager net_;
    QPointer<QNetworkReply> healthReply_;
    QProcess *child_=nullptr;
    QTimer tick_,diagnosticsTimer_;
    QElapsedTimer clock_,hotkeyClock_;
    QPointer<QNetworkReply> controlsReply_;
    QByteArray nativeCsrf_;
    QString pendingHotkey_;
    qint64 lastHotkeyMs_=-1000;
    struct HotkeyEntry { DockController *owner=nullptr; const char *action=nullptr; obs_hotkey_id id=OBS_INVALID_HOTKEY_ID; };
    HotkeyEntry hotkeys_[1];
    unsigned hotkeysRegistered_=0;
    QByteArray token_,readBuf_;
    HANDLE job_=nullptr;
    bool dockRegistered_=false;
    bool started_=false;
    bool backendReady_=false;
    bool privateHealth_=false;
    bool shutdown_=false;
    bool stoppingChild_=false;
    bool pinned_=false;
    bool seenDockRequest_=false;
    bool creatingBrowser_=false;
    bool firstDockShow_=true;
    int lastReportedTopmost_=-1;
    bool closingBrowser_=false;
    bool layoutQueued_=false;
    quint16 port_=kDefaultPort,previousPort_=kDefaultPort;
    bool portChangePending_=false,autoPortPending_=false,portDialogOpen_=false,portBindConflict_=false,startupConflictRetried_=false,frontendReady_=false;
    quint16 deferredAutoOld_=0,deferredAutoNew_=0;
    bool layoutApplying_=false;
    QString pendingSceneUuid_,portNotice_,portDiagnostic_;


public:
    DockController() : net_(this), tick_(this), diagnosticsTimer_(this)
    {
        net_.setProxy(QNetworkProxy(QNetworkProxy::NoProxy));port_=loadPort();
        tick_.setInterval(160);
        connect(&tick_,&QTimer::timeout,this,[this]{poll();});
        diagnosticsTimer_.setInterval(2500);hotkeyClock_.start();
        connect(&diagnosticsTimer_,&QTimer::timeout,this,[this]{pumpNativeControls();});
    }
    ~DockController() override { shutdown(false); }

    bool installDock()
    {
        auto *main=static_cast<QWidget *>(obs_frontend_get_main_window());
        if(!main)return false;
        auto *content=new SolidPanel;
        content->setObjectName(QStringLiteral("musicOverlayNativePanel"));
        content->setAccessibleName(QStringLiteral("MusicOverlay"));
        content->setMinimumSize(340,220);
        auto *outer=new QVBoxLayout(content);
        outer->setContentsMargins(0,0,0,0);
        outer->setSpacing(0);

        auto *header=new SolidPanel(content);
        header->setObjectName(QStringLiteral("musicOverlayNativeHeader"));
        header->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Fixed);
        auto *headerLayout=new QVBoxLayout(header);
        headerLayout->setContentsMargins(0,0,0,0);headerLayout->setSpacing(0);
        header_=header;
        auto *headerToggle=new QToolButton(header);
        headerToggle->setObjectName(QStringLiteral("musicOverlayToggleToolbar"));
        headerToggle->setAccessibleName(QStringLiteral("Свернуть или развернуть управление OBS"));
        headerToggle->setCheckable(true);headerToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        headerToggle->setText(QStringLiteral("Управление OBS"));
        headerToggle->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        headerToggle->setFixedHeight(qMax(25,headerToggle->fontMetrics().height()+9));
        headerToggle->setStyleSheet(QStringLiteral("QToolButton { background: palette(button); color: palette(button-text); border: 1px solid palette(mid); border-radius: 11px; padding: 2px 8px; } QToolButton:hover { border-color: palette(highlight); }"));
        toolbarToggle_=headerToggle;
        auto *toggleRow=new QHBoxLayout();toggleRow->setContentsMargins(0,0,0,0);toggleRow->setSpacing(4);toggleRow->addWidget(headerToggle,1);
        auto *panelToggle=new QToolButton(header);panelToggle_=panelToggle;panelToggle->setObjectName(QStringLiteral("musicOverlayToggleDock"));panelToggle->setAccessibleName(QStringLiteral("Свернуть док-панель"));panelToggle->setToolTip(QStringLiteral("Скрыть содержимое дока, не меняя плашку и звук в OBS"));panelToggle->setText(QStringLiteral("Свернуть док"));panelToggle->setCheckable(true);panelToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);panelToggle->setArrowType(Qt::UpArrow);panelToggle->setFixedHeight(headerToggle->height());panelToggle->setStyleSheet(headerToggle->styleSheet());toggleRow->addWidget(panelToggle,1);headerLayout->addLayout(toggleRow);
        auto *bar=new SolidPanel(header);toolbarRow_=bar;
        bar->setObjectName(QStringLiteral("musicOverlayNativeToolbar"));
        auto *row=new QHBoxLayout(bar);
        row->setContentsMargins(6,5,6,5);
        row->setSpacing(5);
        auto *pin=new QToolButton(bar);
        pin->setText(QStringLiteral("Поверх окон"));
        pin->setAccessibleName(QStringLiteral("Поверх окон"));
        pin->setToolTip(QStringLiteral("Отделить панель и закрепить поверх остальных окон"));
        pin->setCheckable(true);pin->setEnabled(true);pin->setToolButtonStyle(Qt::ToolButtonTextOnly);
        fitButton(pin);top_=pin;
        // Never give the pin toggle all horizontal slack. It should remain
        // compact at narrow dock widths while the other actions share space.
        pin->setMaximumWidth(qBound(104,pin->fontMetrics().horizontalAdvance(pin->text())+28,132));
        row->addWidget(pin,1);
        auto *back=new QToolButton(bar);
        back->setText(QStringLiteral("В OBS"));
        back->setAccessibleName(QStringLiteral("Вернуть в OBS"));
        back->setToolTip(QStringLiteral("Вернуть панель в основное окно OBS"));
        back->setToolButtonStyle(Qt::ToolButtonTextOnly);
        fitButton(back);return_=back;row->addWidget(back,1);
        auto *retry=new QToolButton(bar);
        retry->setText(QStringLiteral("Повторить"));
        retry->setAccessibleName(QStringLiteral("Повторить подключение MusicOverlay"));
        retry->setToolTip(QStringLiteral("Перезапустить только локальный сервер MusicOverlay"));
        retry->setToolButtonStyle(Qt::ToolButtonTextOnly);retry->setEnabled(false);
        fitButton(retry);retry_=retry;row->addWidget(retry,1);
        // Recovery only: when the dock cannot load, its retry menu remains reachable.
        auto *recoveryMenu=new QMenu(retry);auto *recoverPort=recoveryMenu->addAction(QStringLiteral("Настройки локального порта"));connect(recoverPort,&QAction::triggered,this,[this]{showPortDialog();});retry->setMenu(recoveryMenu);retry->setPopupMode(QToolButton::MenuButtonPopup);
        bar->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        headerLayout->addWidget(bar);
        auto *actions=new SolidPanel(header);actionsRow_=actions;
        auto *actionRows=new QVBoxLayout(actions);actionRows->setContentsMargins(6,0,6,6);actionRows->setSpacing(4);
        auto *sourceRow=new QHBoxLayout();sourceRow->setContentsMargins(0,0,0,0);sourceRow->setSpacing(5);actionRows->addLayout(sourceRow);
        auto *overlay=new QPushButton(QStringLiteral("+ Плашка"),actions);overlay->setObjectName(QStringLiteral("musicOverlayAddOverlay"));overlay->setAccessibleName(QStringLiteral("Добавить плашку в OBS"));overlay->setToolTip(QStringLiteral("Добавляет только прозрачную плашку без звука на весь холст выбранной сцены"));overlay->setEnabled(false);addOverlay_=overlay;fitButton(overlay);sourceRow->addWidget(overlay,1);
        auto *remove=new QToolButton(actions);remove->setText(QStringLiteral("×"));remove->setObjectName(QStringLiteral("musicOverlayRemoveOverlay"));remove->setAccessibleName(QStringLiteral("Удалить плашку из текущей сцены"));remove->setFixedWidth(27);fitButton(remove);remove->setEnabled(false);removeOverlay_=remove;sourceRow->addWidget(remove);
        connect(remove,&QToolButton::clicked,this,[this]{removeOwnedSource();});
        removalTimer_.setInterval(500);connect(&removalTimer_,&QTimer::timeout,this,[this]{refreshRemoveButtons();});removalTimer_.start();
        actions->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        headerLayout->addWidget(actions);
        auto setToolbarCollapsed=[this,headerToggle,bar,actions](bool collapsed,bool persist){
            headerToggle->setArrowType(collapsed?Qt::RightArrow:Qt::DownArrow);
            headerToggle->setToolTip(collapsed?QStringLiteral("Развернуть верхний блок управления OBS"):QStringLiteral("Свернуть верхний блок управления OBS"));
            toolbarCollapsed_=collapsed;bar->setVisible(!collapsed&&!panelCollapsed_);actions->setVisible(!collapsed&&!panelCollapsed_);
            if(persist&&!saveToolbarCollapsed(collapsed))blog(LOG_WARNING,"[MusicOverlay] could not save toolbar display preference");
            fitLayout();queueLayout();
        };
        const bool initiallyCollapsed=loadToolbarCollapsed();
        headerToggle->setChecked(initiallyCollapsed);
        setToolbarCollapsed(initiallyCollapsed,false);
        connect(headerToggle,&QToolButton::toggled,this,[setToolbarCollapsed](bool collapsed){setToolbarCollapsed(collapsed,true);});
        connect(overlay,&QPushButton::clicked,this,[this]{addOverlaySource();});

        auto *label=new QLabel(QStringLiteral("Запуск локального MusicOverlay…"),header);
        label->setWordWrap(true);
        label->setTextFormat(Qt::PlainText);
        label->setContentsMargins(8,8,8,8);
        label->setAccessibleName(QStringLiteral("Состояние MusicOverlay"));
        label->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Minimum);
        status_=label;headerLayout->addWidget(label);
        auto *separator=new QFrame(header);separator->setFrameShape(QFrame::HLine);
        separator->setFrameShadow(QFrame::Plain);separator->setFixedHeight(1);
        panelSeparator_=separator;headerLayout->addWidget(separator);outer->addWidget(header,0);
        auto *browserHost=new SolidPanel(content);
        browserHost->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
        browserHost->setMinimumHeight(64);
        // A native child clipping boundary separates the browser HWND from
        // toolbar painting in both docked and floating layouts.
        browserHost->setAttribute(Qt::WA_DontCreateNativeAncestors,true);
        browserHost->setAttribute(Qt::WA_NativeWindow,true);
        browserHost->setObjectName(QStringLiteral("musicOverlayBrowserHost"));
        auto *layout=new QVBoxLayout(browserHost);
        layout->setContentsMargins(0,0,0,0);layout->setSpacing(0);
        browserHost_=browserHost;browserLayout_=layout;outer->addWidget(browserHost,1);
        panel_=content;content->installEventFilter(this);

        if(!obs_frontend_add_dock_by_id(kDockId,kTitle,content)){
            delete content;panel_.clear();browserHost_.clear();browserLayout_=nullptr;return false;
        }
        dockRegistered_=true;
        QWidget *parent=content->parentWidget();
        while(parent&&!qobject_cast<QDockWidget*>(parent))parent=parent->parentWidget();
        dock_=qobject_cast<QDockWidget*>(parent);
        if(!dock_){
            obs_frontend_remove_dock(kDockId);dockRegistered_=false;return false;
        }
        // OBS owns this dock and its menu action. Start docked but hidden;
        // the host restores the user's own normal dock layout.
        dock_->resize(400,620);
        dock_->setMinimumSize(340,220);
        dock_->setFloating(false);
        dock_->hide();
        dock_->installEventFilter(this);
        connect(panelToggle,&QToolButton::toggled,this,[this](bool on){setPanelCollapsed(on,true);});
        connect(pin,&QToolButton::toggled,this,[this](bool on){setPinned(on);});
        connect(back,&QToolButton::clicked,this,[this]{redock();});
        connect(retry,&QToolButton::clicked,this,[this]{startupConflictRetried_=false;startBackend();});
        connect(dock_,&QDockWidget::topLevelChanged,this,[this](bool floating){
            if(!floating){
                pinned_=false;
                if(top_){QSignalBlocker blocker(top_);top_->setChecked(false);}
                blog(LOG_INFO,"[MusicOverlay] dock returned to OBS");
            } else {
                QTimer::singleShot(0,this,[this]{if(dock_&&dock_->isFloating())applyTopmost(pinned_);});
            }
            if(return_)return_->setEnabled(floating);
        });
        connect(dock_,&QDockWidget::visibilityChanged,this,[this](bool shown){
            if(shown&&firstDockShow_&&dock_&&!dock_->isFloating()){
                firstDockShow_=false;
                QTimer::singleShot(0,this,[this]{
                    if(!dock_||dock_->isFloating()||shutdown_)return;
                    if(auto *main=qobject_cast<QMainWindow*>(dock_->parentWidget()))
                        main->resizeDocks({dock_.data()},{370},Qt::Horizontal);
                });
            }
        });
        if(return_)return_->setEnabled(dock_->isFloating());
        if(loadDockPreferences().value("panelCollapsed").toBool(false)){QSignalBlocker block(panelToggle);panelToggle->setChecked(true);QTimer::singleShot(0,this,[this]{setPanelCollapsed(true,false);});}
        registerHotkeys();
        blog(LOG_INFO,"[MusicOverlay] registered actual OBS dock id=%s",kDockId);
        return true;
    }

    // OBS's Hotkeys settings page writes frontend bindings into the active profile.
    // Read only our three entries; do not install global hooks or default keys.
    void restoreProfileHotkeys()
    {
        auto *cfg=obs_frontend_get_profile_config();if(!cfg)return;
        for(auto &entry:hotkeys_){
            if(entry.id==OBS_INVALID_HOTKEY_ID)continue;
            const char *name=std::strcmp(entry.action,"next")==0?"MusicOverlay.NextTrack":std::strcmp(entry.action,"toggle-plate")==0?"MusicOverlay.TogglePlate":"MusicOverlay.PauseResume";
            const char *raw=config_get_string(cfg,"Hotkeys",name);
            DataPtr obj(raw&&*raw?obs_data_create_from_json(raw):nullptr,obs_data_release);
            obs_data_array_t *bindings=obj?obs_data_get_array(obj.get(),"bindings"):nullptr;
            if(!bindings)bindings=obs_data_array_create();
            if(bindings){obs_hotkey_load(entry.id,bindings);obs_data_array_release(bindings);}
        }
    }
    void begin(bool startupWait=false)
    {
        if(shutdown_||started_)return;
        started_=true;
        startBackend();
        // Module post-load precedes OBS scene loading. Wait only a short,
        // bounded startup interval for our owned child to listen so existing
        // browser sources do not race the localhost service.
        if(startupWait&&child_&&child_->state()!=QProcess::NotRunning){
            QElapsedTimer bounded;bounded.start();
            if(child_->state()==QProcess::Starting)child_->waitForStarted(400);
            while(!backendReady_&&child_->state()==QProcess::Running&&bounded.elapsed()<1100){
                child_->waitForReadyRead(100);readOutput();
            }
        }
    }
    void finishLayout()
    {
        // OBS restores saved layouts after plugin registration. When our
        // dock is hidden, default to the actual in-window dock, never a popup.
        if(dock_&&!dock_->isVisible()&&dock_->isFloating())dock_->setFloating(false);
        frontendReady_=true;
        // Module post-load starts the server before OBS has loaded the scene collection.
        // Migrate only after FINISHED_LOADING, on the next GUI turn, with verified owner.
        QTimer::singleShot(0,this,[this]{if(!shutdown_&&privateHealth_&&deferredAutoOld_&&deferredAutoNew_==port_){const quint16 old=deferredAutoOld_;deferredAutoOld_=deferredAutoNew_=0;const QString msg=migrateAutomaticPort(old,port_,QString());portDiagnostic_=QStringLiteral("Порт %1 был занят. Автоматически выбран %2. %3").arg(old).arg(port_).arg(msg);blog(LOG_INFO,"[MusicOverlay] deferred automatic source check completed after frontend load");}});
    }

    bool eventFilter(QObject *watched,QEvent *event) override
    {
        if(!shutdown_&&(watched==panel_||watched==dock_)&&
            (event->type()==QEvent::Resize||event->type()==QEvent::Show||event->type()==QEvent::WinIdChange||event->type()==QEvent::StyleChange))queueLayout();
        if(watched==dock_&&!shutdown_&&(event->type()==QEvent::WinIdChange||event->type()==QEvent::Show)){
            if(pinned_&&dock_&&dock_->isFloating())QTimer::singleShot(0,this,[this]{applyTopmost(true);});
        }
        return QObject::eventFilter(watched,event);
    }

    void startBackend()
    {
        if(shutdown_||stoppingChild_)return;
        if(child_&&child_->state()!=QProcess::NotRunning)return;
        if(!panel_)return;
        if(child_){delete child_;child_=nullptr;}
        closeJob();
        backendReady_=privateHealth_=seenDockRequest_=false;portBindConflict_=false;readBuf_.clear();
        resetNativeControls();
        if(healthReply_)healthReply_->abort();
        destroyBrowser();
        if(!cef_){
            const auto v=obs_browser_qcef_version();
            if(v!=kPanelVersion){
                error(QStringLiteral("Браузер OBS недоступен или несовместим. Нужен OBS 33.0.3 x64 с модулем Browser Source."));
                blog(LOG_INFO,"[MusicOverlay] compatible browser panel required; actual API=%d",v);return;
            }
            cef_.reset(obs_browser_init_panel());
            if(!cef_){error(QStringLiteral("Не удалось открыть встроенный браузер OBS."));return;}
            cef_->init_browser();  // nonblocking; initialized() polled on the UI timer
        }
        // Never attach to a process occupying our port, even if it imitates
        // MusicOverlay health. Only an owned child's private readiness pipe is trusted.
        QTcpServer probe;
        if(!probe.listen(QHostAddress::LocalHost,port_)){
            if(portChangePending_){error(QStringLiteral("Выбранный порт %1 занят. Данные не изменены.").arg(port_));return;}
            const quint16 old=port_;quint16 candidate=0;
            for(int offset=1;offset<=int(kMaxPort-kMinPort);++offset){const auto test=quint16(kMinPort+(int(old-kMinPort)+offset)%(kMaxPort-kMinPort+1));if(freePort(test)){candidate=test;break;}}
            if(!candidate){error(QStringLiteral("Все локальные порты заняты. Освободите один или откройте настройки стрелкой у кнопки повторного подключения."));blog(LOG_INFO,"[MusicOverlay] no local port available; no foreign process contacted");return;}
            if(!probe.listen(QHostAddress::LocalHost,candidate)){error(QStringLiteral("Свободный порт оказался занят. Повторите подключение."));return;}
            previousPort_=old;port_=candidate;portChangePending_=autoPortPending_=true;pendingSceneUuid_.clear();if(!outputsActive()){auto scene=selectedScene();if(scene)pendingSceneUuid_=QString::fromUtf8(obs_source_get_uuid(scene.get()));}
            portNotice_.clear();blog(LOG_INFO,"[MusicOverlay] saved port occupied; trying isolated free port %u",unsigned(port_));
        }
        probe.close();
        const QString node=ownFile("runtime/node.exe");
        const QString server=ownFile("app/server.cjs");
        if(node.isEmpty()||server.isEmpty()||!QFileInfo(node).isFile()||!QFileInfo(server).isFile()){
            error(QStringLiteral("Файлы плагина неполные. Переустановите MusicOverlay."));return;
        }
        token_=randomToken();clock_.start();
        child_=new QProcess(this);
        child_->setProcessChannelMode(QProcess::SeparateChannels);
        child_->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *args){
            args->flags|=CREATE_NO_WINDOW;
        });
        QProcessEnvironment env=QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("MUSICOVERLAY_NATIVE_INSTANCE"),QString::fromLatin1(token_));
        env.insert(QStringLiteral("MUSICOVERLAY_PORT"),QString::number(port_));
        if(env.value(QStringLiteral("MUSICOVERLAY_DATA")).isEmpty()){
            const QString data=portableDataDir();if(!data.isEmpty())env.insert(QStringLiteral("MUSICOVERLAY_DATA"),data);
        }
        child_->setProcessEnvironment(env);
        child_->setWorkingDirectory(QFileInfo(server).absolutePath());
        child_->setProgram(node);child_->setArguments({server});
        connect(child_,&QProcess::started,this,[this]{assignJob();});
        connect(child_,&QProcess::readyReadStandardOutput,this,[this]{readOutput();});
        connect(child_,&QProcess::readyReadStandardError,this,[this]{
            if(!child_)return;
            const QByteArray err=child_->readAllStandardError();
            if(err.contains("MODULE_NOT_FOUND"))blog(LOG_INFO,"[MusicOverlay] backend Node entry module was not found");
            else if(err.contains("MO_NATIVE_PORT_BUSY")){portBindConflict_=true;blog(LOG_INFO,"[MusicOverlay] owned backend reported port conflict");}
            else if(!err.isEmpty())blog(LOG_INFO,"[MusicOverlay] backend emitted a startup diagnostic (details withheld)");
        });
        connect(child_,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){
            if(shutdown_||stoppingChild_)return;
            if(e==QProcess::FailedToStart)error(QStringLiteral("Не удалось запустить локальный сервер. Проверьте установку."));
        });
        connect(child_,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),
                this,[this](int code,QProcess::ExitStatus){
            if(shutdown_||stoppingChild_)return;
            tick_.stop();backendReady_=privateHealth_=false;destroyBrowser();closeJob();
            blog(LOG_INFO,"[MusicOverlay] owned server stopped exit=%d",code);
            if(portBindConflict_&&!portChangePending_&&!startupConflictRetried_){startupConflictRetried_=true;QTimer::singleShot(0,this,[this]{if(!shutdown_)startBackend();});return;}
            error(QStringLiteral("Локальный сервер остановлен. Нажмите «Повторить»."));
        });
        loading(QStringLiteral("Запуск локального MusicOverlay…"));
        child_->start();
        tick_.start();
    }

    void shutdown(bool frontendAlive)
    {
        if(shutdown_)return;
        shutdown_=true;tick_.stop();
        unregisterHotkeys();resetNativeControls();removalTimer_.stop();
        if(healthReply_){healthReply_->abort();healthReply_.clear();}
        if(dock_&&pinned_)applyTopmost(false);
        destroyBrowser();
        stopChild();
        // Browser interface object belongs to the obs-browser module; destroy
        // before OBS begins module unload, while that library is still live.
        cef_.reset();
        if(frontendAlive&&dockRegistered_){
            obs_frontend_remove_dock(kDockId);dockRegistered_=false;
        }
        blog(LOG_INFO,"[MusicOverlay] orderly plugin shutdown complete");
    }

private:
    SourcePtr selectedScene()
    {
        return SourcePtr(obs_frontend_preview_program_mode_active()?obs_frontend_get_current_preview_scene():obs_frontend_get_current_scene(),obs_source_release);
    }
    bool outputsActive() const{return obs_frontend_streaming_active()||obs_frontend_recording_active()||obs_frontend_virtualcam_active();}
    bool readyForPortChange(QString &detail)
    {
        if(outputsActive()){detail=QStringLiteral("Остановите трансляцию, запись или виртуальную камеру.");return false;}
        if(portChangePending_){detail=QStringLiteral("Дождитесь проверки нового порта.");return false;}
        if(!child_||child_->state()==QProcess::NotRunning)return true;
        if(!privateHealth_){detail=QStringLiteral("Дождитесь окончания запуска или ошибки сервера.");return false;}
        QNetworkRequest req{QUrl(localUrl(port_,"/health"))};req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);req.setTransferTimeout(1600);req.setRawHeader("X-MusicOverlay-Native-Instance",token_);
        auto *reply=net_.get(req);QEventLoop loop;QTimer timer;timer.setSingleShot(true);
        connect(reply,&QNetworkReply::finished,&loop,&QEventLoop::quit);connect(&timer,&QTimer::timeout,&loop,&QEventLoop::quit);timer.start(1800);if(!reply->isFinished())loop.exec();timer.stop();
        const auto obj=QJsonDocument::fromJson(reply->readAll()).object();const bool valid=reply->isFinished()&&reply->error()==QNetworkReply::NoError&&reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()==200&&obj.value("nativeOwner").toBool()&&obj.value("version").toString()==QString::fromLatin1(kVersion)&&obj.value("port").toInt()==port_&&obj.value("busy").isBool();if(!reply->isFinished())reply->abort();reply->deleteLater();
        if(!valid){detail=QStringLiteral("Не удалось безопасно проверить состояние нашего плеера. Попробуйте позже.");return false;}
        if(obj.value("busy").toBool()){detail=QStringLiteral("Сначала остановите выбранный трек в пульте, чтобы смена порта не прервала воспроизведение.");return false;}
        return true;
    }
    static bool containsSource(obs_scene_t *scene,obs_source_t *needle,std::unordered_set<obs_scene_t *> &visited)
    {
        if(!scene||!visited.insert(scene).second)return false;
        struct C { obs_source_t *needle; std::unordered_set<obs_scene_t *> *visited; bool found; } ctx{needle,&visited,false};
        obs_scene_enum_items(scene,[](obs_scene_t *,obs_sceneitem_t *item,void *opaque){auto &c=*static_cast<C *>(opaque);auto *s=obs_sceneitem_get_source(item);
            if(s==c.needle)c.found=true;else if(obs_sceneitem_is_group(item))c.found=containsSource(obs_sceneitem_group_get_scene(item),c.needle,*c.visited);else if(s&&obs_source_is_scene(s))c.found=containsSource(obs_scene_from_source(s),c.needle,*c.visited);return !c.found;
        },&ctx);return ctx.found;
    }
    QString updateOwnedCurrentSources(quint16 oldPort,quint16 newPort,const QString &sceneUuid,bool automatic=false)
    {
        if(sceneUuid.isEmpty())return QStringLiteral("Старые источники не изменены; при необходимости обновите их URL вручную.");
        auto current=selectedScene();auto *scene=current?obs_scene_from_source(current.get()):nullptr;
        if(outputsActive()||!scene||QString::fromUtf8(obs_source_get_uuid(current.get()))!=sceneUuid)return QStringLiteral("Выбранная сцена изменилась или активен вывод; источники не изменены.");
        struct Candidate { SourcePtr source; QString kind; };
        struct C { QVector<obs_source_t *> sourceRefs; quint16 port; bool automatic; } ctx{{},oldPort,automatic};
        obs_scene_enum_items(scene,[](obs_scene_t *,obs_sceneitem_t *item,void *opaque){auto &c=*static_cast<C *>(opaque);auto *src=obs_sceneitem_get_source(item);if(!src)return true;
            DataPtr own(obs_source_get_private_settings(src),obs_data_release);if(!own||std::strcmp(obs_data_get_string(own.get(),"musicOverlayOwner"),"music-overlay-native")!=0||obs_data_get_int(own.get(),"musicOverlayPort")!=c.port)return true;
            const char *kind=obs_data_get_string(own.get(),"musicOverlayKind");if(std::strcmp(kind,"overlay")!=0)return true;const char *uuid=obs_data_get_string(own.get(),"musicOverlayOwnedUuid"),*ver=obs_data_get_string(own.get(),"musicOverlayCreatedVersion"),*actual=obs_source_get_uuid(src);if((*uuid&&(!actual||std::strcmp(uuid,actual)!=0))||(!*uuid&&*ver)||(c.automatic&&(!*uuid||!actual||std::strcmp(uuid,actual)!=0)))return true;
            const QByteArray url=localUrl(c.port,"/overlay").toUtf8();
            if(isOurBrowserSource(src,url.constData())&&!c.sourceRefs.contains(src)){auto *ref=obs_source_get_ref(src);if(ref)c.sourceRefs.append(ref);}return true;
        },&ctx);
        obs_frontend_source_list list{};obs_frontend_get_scenes(&list);int changed=0,skipped=0;
        for(auto *ref:ctx.sourceRefs){SourcePtr src(ref,obs_source_release);bool shared=false;
            for(size_t i=0;i<list.sources.num;++i){auto *other=list.sources.array[i];if(!other||other==current.get())continue;std::unordered_set<obs_scene_t *> visited;if(containsSource(obs_scene_from_source(other),src.get(),visited)){shared=true;break;}}
            if(shared){++skipped;continue;}
            DataPtr cfg(obs_source_get_settings(src.get()),obs_data_release),own(obs_source_get_private_settings(src.get()),obs_data_release);if(!cfg||!own){++skipped;continue;}
            const char *kind=obs_data_get_string(own.get(),"musicOverlayKind");const QByteArray url=localUrl(newPort,"/overlay").toUtf8();
            obs_data_set_string(cfg.get(),"url",url.constData());obs_source_update(src.get(),cfg.get());obs_data_set_int(own.get(),"musicOverlayPort",newPort);++changed;
        }
        obs_frontend_source_list_free(&list);if(changed)obs_frontend_save();
        blog(LOG_INFO,"[MusicOverlay] explicit current-scene port update changed=%d shared_skipped=%d",changed,skipped);
        return QStringLiteral("Обновлено принадлежащих плагину источников: %1. Общих пропущено: %2. Другие сцены и чужие источники не менялись.").arg(changed).arg(skipped);
    }
    QString migrateAutomaticPort(quint16 oldPort,quint16 newPort,const QString &requestedScene)
    {
        if(outputsActive())return QStringLiteral("Активен вывод OBS; источники не менялись. Проверьте адрес плашки после эфира.");
        QString target=requestedScene;if(target.isEmpty()){auto scene=selectedScene();if(scene)target=QString::fromUtf8(obs_source_get_uuid(scene.get()));}
        return updateOwnedCurrentSources(oldPort,newPort,target,true);
    }
    void showPortDialog()
    {
        if(!panel_||shutdown_||portDialogOpen_)return;portDialogOpen_=true;
        QDialog dialog(panel_);dialog.setWindowTitle(QStringLiteral("Локальный порт MusicOverlay"));dialog.setMinimumSize(480,400);dialog.resize(500,420);
        auto *layout=new QVBoxLayout(&dialog);auto *desc=new QLabel(QStringLiteral("Только 127.0.0.1. Если порт занят, найдите свободный. Смена порта перезапускает только сервер MusicOverlay; чужие процессы не трогаются."),&dialog);desc->setWordWrap(true);desc->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Minimum);layout->addWidget(desc);
        auto *row=new QHBoxLayout;auto *portLabel=new QLabel(QStringLiteral("Порт:"),&dialog);row->addWidget(portLabel);auto *spin=new QSpinBox(&dialog);spin->setRange(kMinPort,kMaxPort);spin->setValue(port_);spin->setAccessibleName(QStringLiteral("Локальный порт MusicOverlay"));portLabel->setBuddy(spin);row->addWidget(spin,1);
        auto *find=new QPushButton(QStringLiteral("Найти свободный"),&dialog);find->setAccessibleName(QStringLiteral("Найти свободный порт"));row->addWidget(find);layout->addLayout(row);
        auto *hint=new QLabel(QStringLiteral("Текущий порт: %1").arg(port_),&dialog);hint->setObjectName(QStringLiteral("musicOverlayPortStatus"));hint->setWordWrap(true);hint->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Minimum);hint->setMinimumHeight(hint->fontMetrics().height()*3+4);hint->setTextFormat(Qt::PlainText);layout->addWidget(hint);
        auto *change=new QCheckBox(QStringLiteral("Обновить мои источники в выбранной сцене"),&dialog);change->setAccessibleName(QStringLiteral("Обновить созданные плагином источники в выбранной сцене"));change->setChecked(false);layout->addWidget(change);
        auto *warn=new QLabel(QStringLiteral("Чужие и общие источники не меняются. Переключение порта возможно только без записи и эфира. Локальный порт не нужно открывать в роутере или брандмауэре."),&dialog);warn->setWordWrap(true);warn->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Minimum);warn->setMinimumHeight(warn->fontMetrics().height()*4+4);layout->addWidget(warn);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Cancel,&dialog);auto *apply=buttons->addButton(QStringLiteral("Применить"),QDialogButtonBox::AcceptRole);apply->setAccessibleName(QStringLiteral("Применить локальный порт"));layout->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        connect(find,&QPushButton::clicked,&dialog,[&]{const int start=spin->value();for(int i=0;i<=kMaxPort-kMinPort;++i){const int cand=kMinPort+(start-kMinPort+i)%(kMaxPort-kMinPort+1);if(cand==port_&&child_&&child_->state()==QProcess::Running)continue;if(freePort(static_cast<quint16>(cand))){spin->setValue(cand);hint->setText(QStringLiteral("Порт %1 свободен сейчас. Нажмите «Применить»; сервер подтвердит фактическое занятие порта.").arg(cand));return;}}hint->setText(QStringLiteral("Свободный порт в допустимом диапазоне не найден."));});
        connect(apply,&QPushButton::clicked,&dialog,[&]{const quint16 target=static_cast<quint16>(spin->value());if(target==port_){hint->setText(QStringLiteral("Этот порт уже выбран. Для повторного запуска используйте «Повторить»."));return;}
            QString msg;if(!readyForPortChange(msg)){hint->setText(msg);return;}if(!freePort(target)){hint->setText(QStringLiteral("Порт занят. Нажмите «Найти свободный»."));return;}
            pendingSceneUuid_.clear();if(change->isChecked()){auto scene=selectedScene();if(scene)pendingSceneUuid_=QString::fromUtf8(obs_source_get_uuid(scene.get()));}
            previousPort_=port_;port_=target;portChangePending_=true;autoPortPending_=false;deferredAutoOld_=deferredAutoNew_=0;startupConflictRetried_=false;portNotice_.clear();dialog.accept();
        });
        const int result=dialog.exec();portDialogOpen_=false;if(result==QDialog::Accepted&&portChangePending_&&!shutdown_){destroyBrowser();stopChild();startBackend();}
    }
    void setPanelCollapsed(bool collapsed,bool persist)
    {
        if(!panel_||!dock_||!panelToggle_||shutdown_)return;
        if(collapsed&&!panelCollapsed_)savedDockSize_=dock_->size();
        panelCollapsed_=collapsed;
        if(persist&&!saveDockFlag("panelCollapsed",collapsed))blog(LOG_WARNING,"[MusicOverlay] could not save dock display preference");
        {QSignalBlocker blocker(panelToggle_);panelToggle_->setChecked(collapsed);}
        panelToggle_->setText(collapsed?QStringLiteral("Развернуть MusicOverlay"):QStringLiteral("Свернуть док"));panelToggle_->setAccessibleName(collapsed?QStringLiteral("Развернуть док-панель"):QStringLiteral("Свернуть док-панель"));panelToggle_->setArrowType(collapsed?Qt::DownArrow:Qt::UpArrow);
        if(toolbarToggle_)toolbarToggle_->setVisible(!collapsed);if(toolbarRow_)toolbarRow_->setVisible(!collapsed&&!toolbarCollapsed_);if(actionsRow_)actionsRow_->setVisible(!collapsed&&!toolbarCollapsed_);if(panelSeparator_)panelSeparator_->setVisible(!collapsed);if(status_)status_->setVisible(!collapsed&&statusWanted_);if(browserHost_)browserHost_->setVisible(!collapsed);
        if(collapsed){const int h=panelToggle_->height()+4;const int frame=qBound(0,dock_->height()-panel_->height(),64);panel_->setMinimumHeight(0);panel_->setMaximumHeight(h);dock_->setMinimumHeight(0);dock_->setMaximumHeight(h+frame);if(dock_->isFloating())dock_->resize(qMax(340,dock_->width()),h+frame);else if(auto *main=qobject_cast<QMainWindow*>(dock_->parentWidget()))main->resizeDocks({dock_.data()},{h+frame},Qt::Vertical);}
        else{dock_->setMaximumHeight(QWIDGETSIZE_MAX);panel_->setMaximumHeight(QWIDGETSIZE_MAX);panel_->setMinimumHeight(220);dock_->setMinimumHeight(220);if(savedDockSize_.isValid()){if(dock_->isFloating())dock_->resize(savedDockSize_);else if(auto *main=qobject_cast<QMainWindow*>(dock_->parentWidget()))main->resizeDocks({dock_.data()},{qMax(220,savedDockSize_.height())},Qt::Vertical);}}
        fitLayout();queueLayout();blog(LOG_INFO,"[MusicOverlay] dock content collapsed=%d; overlay unaffected",collapsed);
    }
    void fitLayout()
    {
        if(!panel_||!header_||shutdown_)return;
        if(status_){
            if(status_->isHidden())status_->setMinimumHeight(0);
            else {
                int height=status_->heightForWidth(qMax(100,header_->width()));
                status_->setMinimumHeight(qMax(height,status_->fontMetrics().height()+16));
            }
        }
        if(header_->layout()){header_->layout()->invalidate();header_->layout()->activate();}
        if(panel_->layout()){panel_->layout()->invalidate();panel_->layout()->activate();}
        header_->update();if(toolbarRow_)toolbarRow_->update();if(actionsRow_)actionsRow_->update();
        if(browserHost_)browserHost_->update();
    }
    void queueLayout()
    {
        if(layoutQueued_||shutdown_)return;layoutQueued_=true;
        QTimer::singleShot(0,this,[this]{layoutQueued_=false;fitLayout();});
    }
    void setupStatus(const QString &message)
    {
        statusWanted_=true;if(status_){status_->setText(message);status_->setVisible(!panelCollapsed_);}fitLayout();queueLayout();
    }
    using SceneItemPtr=std::unique_ptr<obs_sceneitem_t,decltype(&obs_sceneitem_release)>;
    SceneItemPtr removalTarget(obs_scene_t *scene,QString &reason)
    {
        const auto bad=[&reason](const QString &message){reason=message;return SceneItemPtr(nullptr,obs_sceneitem_release);};
        if(!scene)return bad(QStringLiteral("Нет выбранной сцены OBS."));
        const QByteArray url=localUrl(port_,"/overlay").toUtf8();
        const char *kind="overlay";
        PlayerSceneScan scan;scanScene(scene,scan,url.constData());
        if(scan.otherPortFound)return bad(QStringLiteral("Источник на другом порту. Удалите вручную в OBS."));
        if(!scan.found)return bad(QStringLiteral("В выбранной сцене нет этого источника MusicOverlay."));
        if(scan.found!=1)return bad(QStringLiteral("Есть дубликаты. Удаление недоступно; проверьте источники OBS."));
        struct Match {const char *url,*kind;int port;obs_sceneitem_t *item=nullptr;unsigned count=0;} m{url.constData(),kind,int(port_)};
        obs_scene_enum_items(scene,[](obs_scene_t*,obs_sceneitem_t *item,void *opaque){
            auto &m=*static_cast<Match*>(opaque);auto *s=obs_sceneitem_get_source(item);
            if(!isOurBrowserSource(s,m.url))return true;
            ++m.count;
            DataPtr own(obs_source_get_private_settings(s),obs_data_release);
            if(!own)return true;
            const char *uuid=obs_data_get_string(own.get(),"musicOverlayOwnedUuid"),*ver=obs_data_get_string(own.get(),"musicOverlayCreatedVersion"),*actual=obs_source_get_uuid(s);
            const bool exact=*uuid&&actual&&std::strcmp(uuid,actual)==0;
            // Only 4.2.4 player/overlay sources used the legacy tuple. The
            // Next source was created with an exact owned UUID from its start.
            const bool legacy=!*uuid&&!*ver;
            if(std::strcmp(obs_data_get_string(own.get(),"musicOverlayOwner"),"music-overlay-native")!=0||
               std::strcmp(obs_data_get_string(own.get(),"musicOverlayKind"),m.kind)!=0||obs_data_get_int(own.get(),"musicOverlayPort")!=m.port||
               (!exact&&!legacy))return true;
            if(!m.item){obs_sceneitem_addref(item);m.item=item;}return true;
        },&m);
        SceneItemPtr target(m.item,obs_sceneitem_release);
        if(m.count!=1||!target)return bad(QStringLiteral("Источник ручной, изменённый или находится внутри группы. Удаление недоступно."));
        struct Global{const char *url;unsigned count=0;} global{url.constData()};
        obs_enum_sources([](void *opaque,obs_source_t *s){auto&g=*static_cast<Global*>(opaque);if(isOurBrowserSource(s,g.url))++g.count;return true;},&global);
        if(global.count!=1)return bad(QStringLiteral("Есть неоднозначные копии источника. Удалите нужную вручную в OBS."));
        reason=QStringLiteral("Удалить только плашку из выбранной сцены");
        return target;
    }
    void refreshRemoveButtons()
    {
        if(!removeOverlay_)return;
        auto sceneSource=selectedScene();auto *scene=sceneSource?obs_scene_from_source(sceneSource.get()):nullptr;QString reason;
        bool enabled=!shutdown_&&!removing_&&!portChangePending_&&privateHealth_&&child_&&child_->state()==QProcess::Running;
        if(!enabled)reason=QStringLiteral("Дождитесь запуска MusicOverlay.");else if(outputsActive()){enabled=false;reason=QStringLiteral("Остановите трансляцию, запись или виртуальную камеру перед удалением источника.");}else enabled=bool(removalTarget(scene,reason));
        removeOverlay_->setEnabled(enabled);removeOverlay_->setToolTip(reason);
    }
    void removeOwnedSource()
    {
        if(shutdown_||removing_||portChangePending_||!privateHealth_||outputsActive())return;
        auto selected=selectedScene();auto *scene=selected?obs_scene_from_source(selected.get()):nullptr;QString reason;auto item=removalTarget(scene,reason);
        if(!item){setupStatus(reason);refreshRemoveButtons();return;}
        const QString sceneName=QString::fromUtf8(obs_source_get_name(selected.get()));removing_=true;refreshRemoveButtons();
        auto finish=[this]{removing_=false;refreshRemoveButtons();};
        if(QMessageBox::question(panel_,QStringLiteral("MusicOverlay"),QStringLiteral("Удалить плашку MusicOverlay из сцены «%1»? Копии в других сценах сохранятся.").arg(sceneName),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes){finish();return;}
        auto now=selectedScene();if(!now||now.get()!=selected.get()||shutdown_||portChangePending_||!privateHealth_||outputsActive()){finish();return;}
        auto checked=removalTarget(scene,reason);if(!checked||checked.get()!=item.get()){finish();return;}
        // Remove only this scene item, preserve other references and user scenes.
        obs_sceneitem_remove(item.get());obs_frontend_save();setupStatus(QStringLiteral("Плашка удалена из выбранной сцены."));finish();blog(LOG_INFO,"[MusicOverlay] removed one owned overlay scene item; source references preserved");
    }
    void addOverlaySource()
    {
        const QByteArray address=localUrl(port_,"/overlay").toUtf8();const char *url=address.constData();const char *baseName=kOverlayName;
        if(shutdown_||removing_||!privateHealth_||!browser_||!child_||child_->state()!=QProcess::Running){setupStatus(QStringLiteral("Дождитесь запуска MusicOverlay."));return;}
        if(outputsActive()){setupStatus(QStringLiteral("Остановите трансляцию, запись или виртуальную камеру. Сцена не изменена."));return;}
        auto sceneSource=selectedScene();auto *scene=sceneSource?obs_scene_from_source(sceneSource.get()):nullptr;if(!scene){setupStatus(QStringLiteral("Выберите сцену OBS."));return;}
        const auto sceneName=QString::fromUtf8(obs_source_get_name(sceneSource.get()));PlayerSceneScan scan;scanScene(scene,scan,url);
        if(scan.found){setupStatus(QStringLiteral("Плашка уже есть в сцене «%1». Дубликат не создан.").arg(sceneName));blog(LOG_INFO,"[MusicOverlay] existing overlay reused in current scene; no changes");return;}
        if(scan.otherPortFound){setupStatus(QStringLiteral("Этот источник уже есть на другом локальном порте. Дубликат не создан."));return;}
        struct Existing {const char *url;obs_source_t *source=nullptr;unsigned count=0;} existing{url};
        obs_enum_sources([](void *data,obs_source_t *src){auto &state=*static_cast<Existing *>(data);if(isOurBrowserSource(src,state.url)){if(!state.source)state.source=obs_source_get_ref(src);++state.count;}return true;},&existing);
        SourcePtr plate(existing.source,obs_source_release);if(existing.count>1){setupStatus(QStringLiteral("Найдено несколько одинаковых источников. Выберите нужный вручную."));return;}
        obs_video_info vi{};if(!obs_get_video_info(&vi)||vi.base_width<480||vi.base_height<270||vi.base_width>8192||vi.base_height>8192){setupStatus(QStringLiteral("Допустимое разрешение холста: 480 × 270 — 8192 × 8192."));return;}
        if(!plate){QString name=QString::fromUtf8(baseName);bool free=false;for(int i=1;i<=100;++i){if(i>1)name=QString::fromUtf8(baseName)+QStringLiteral(" (%1)").arg(i);SourcePtr collision(obs_get_source_by_name(name.toUtf8().constData()),obs_source_release);if(!collision){free=true;break;}}
            if(!free){setupStatus(QStringLiteral("Не удалось найти свободное имя."));return;}DataPtr cfg(obs_data_create(),obs_data_release);if(!cfg)return;
            obs_data_set_string(cfg.get(),"url",url);obs_data_set_bool(cfg.get(),"is_local_file",false);obs_data_set_int(cfg.get(),"width",vi.base_width);obs_data_set_int(cfg.get(),"height",vi.base_height);obs_data_set_bool(cfg.get(),"shutdown",true);obs_data_set_bool(cfg.get(),"restart_when_active",false);obs_data_set_bool(cfg.get(),"reroute_audio",false);obs_data_set_int(cfg.get(),"webpage_control_level",0);
            plate.reset(obs_source_create("browser_source",name.toUtf8().constData(),cfg.get(),nullptr));if(!plate){setupStatus(QStringLiteral("Не удалось создать браузер-источник. Проверьте Browser Source."));return;}
            DataPtr own(obs_source_get_private_settings(plate.get()),obs_data_release);if(own){obs_data_set_string(own.get(),"musicOverlayOwner","music-overlay-native");obs_data_set_string(own.get(),"musicOverlayKind","overlay");obs_data_set_int(own.get(),"musicOverlayPort",port_);obs_data_set_string(own.get(),"musicOverlayCreatedVersion",kVersion);obs_data_set_string(own.get(),"musicOverlayOwnedUuid",obs_source_get_uuid(plate.get()));}
        }
        auto *item=obs_scene_add(scene,plate.get());if(!item){setupStatus(QStringLiteral("Не удалось добавить источник в сцену."));return;}vec2 pos{};obs_sceneitem_set_pos(item,&pos);obs_frontend_save();refreshRemoveButtons();
        setupStatus(QStringLiteral("Плашка добавлена в сцену «%1». Источник без звука.").arg(sceneName));blog(LOG_INFO,"[MusicOverlay] added one silent overlay to selected scene; reused=%d",existing.count==1);
    }
    void loading(const QString &s)
    {
        statusWanted_=true;if(status_){status_->setText(s);status_->setVisible(!panelCollapsed_);}fitLayout();queueLayout();
        if(retry_)retry_->setEnabled(false);
        if(addOverlay_)addOverlay_->setEnabled(false);
    }
    void error(const QString &s)
    {
        tick_.stop();
        if(portChangePending_){
            // No config/source changes before genuine readiness. Roll back only
            // our previous child and port; never contact or kill a foreign process.
            const quint16 failed=port_;const bool automatic=autoPortPending_;port_=previousPort_;portChangePending_=autoPortPending_=false;pendingSceneUuid_.clear();
            portNotice_=QStringLiteral("Порт %1 не запущен. Возврат к %2. %3").arg(failed).arg(port_).arg(s);portDiagnostic_=portNotice_;
            QTimer::singleShot(0,this,[this,automatic]{if(!shutdown_){destroyBrowser();stopChild();if(!automatic)startBackend();}});
        }
        statusWanted_=true;if(status_){status_->setText(s);status_->setVisible(!panelCollapsed_);}fitLayout();queueLayout();
        if(retry_)retry_->setEnabled(true);
        if(addOverlay_)addOverlay_->setEnabled(false);
    }

    void assignJob()
    {
        if(!child_||!child_->processId())return;
        closeJob();
        auto job=CreateJobObjectW(nullptr,nullptr);
        if(!job)return;
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim{};
        lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if(!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&lim,sizeof(lim))){
            CloseHandle(job);return;
        }
        HANDLE proc=OpenProcess(PROCESS_SET_QUOTA|PROCESS_TERMINATE,FALSE,static_cast<DWORD>(child_->processId()));
        const bool ok=proc&&AssignProcessToJobObject(job,proc);
        if(proc)CloseHandle(proc);
        if(!ok){CloseHandle(job);return;} // the parent's stdin EOF watchdog remains in force
        job_=job;
        blog(LOG_INFO,"[MusicOverlay] owned server process supervised PID=%lld",
             static_cast<long long>(child_->processId()));
    }
    void closeJob(){if(job_){CloseHandle(job_);job_=nullptr;}}
    void stopChild()
    {
        if(!child_){closeJob();return;}
        stoppingChild_=true;
        if(child_->state()!=QProcess::NotRunning){
            child_->closeWriteChannel(); // child receives EOF and gracefully stops its server.
            if(!child_->waitForFinished(2400)){
                child_->kill();
                child_->waitForFinished(1200);
            }
        }
        closeJob();
        stoppingChild_=false;
    }

    void readOutput()
    {
        if(!child_||shutdown_)return;
        readBuf_+=child_->readAllStandardOutput();
        if(readBuf_.size()>16384){readBuf_.clear();return;}
        qsizetype i;
        while((i=readBuf_.indexOf('\n'))>=0){
            QByteArray line=readBuf_.left(i).trimmed();
            readBuf_.remove(0,i+1);
            if(!backendReady_&&line==QByteArray("MO_NATIVE_READY ")+token_){
                backendReady_=true;
                blog(LOG_INFO,"[MusicOverlay] owned local backend private readiness verified");
                checkHealth();
            } else if(line=="MO_NATIVE_HTTP /dock"&&!seenDockRequest_&&privateHealth_){
                seenDockRequest_=true;
                blog(LOG_INFO,"[MusicOverlay] embedded dock UI served from owned loopback backend");
            } else if(line=="MO_NATIVE_HTTP /api/state"&&privateHealth_){
                blog(LOG_INFO,"[MusicOverlay] embedded Chromium dock initialized and polling state");
            }
        }
    }

    void checkHealth()
    {
        if(healthReply_||!backendReady_||!child_||child_->state()!=QProcess::Running||shutdown_)return;
        QNetworkRequest req{QUrl(localUrl(port_,"/health"))};
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        req.setTransferTimeout(1800);
        req.setRawHeader("X-MusicOverlay-Native-Instance",token_);
        QNetworkReply *reply=net_.get(req);
        healthReply_=reply;
        connect(reply,&QNetworkReply::finished,this,[this,reply]{
            if(healthReply_==reply)healthReply_.clear();
            const auto code=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const auto doc=QJsonDocument::fromJson(reply->readAll());
            const auto obj=doc.object();
            const bool authentic=reply->error()==QNetworkReply::NoError&&code==200&&
                obj.value("ok").toBool()&&obj.value("product").toString()=="MusicOverlay"&&
                obj.value("version").toString()==QString::fromLatin1(kVersion)&&obj.value("nativeOwner").toBool()&&obj.value("port").toInt()==port_;
            reply->deleteLater();
            if(shutdown_)return;
            if(authentic&&child_&&child_->state()==QProcess::Running){
                privateHealth_=true;
                if(portChangePending_){
                    if(!savePort(port_)){error(QStringLiteral("Не удалось сохранить новый порт в конфигурации OBS."));return;}
                    const quint16 old=previousPort_;const bool automatic=autoPortPending_;portChangePending_=autoPortPending_=false;
                    QString migrated;
                    if(automatic&&!frontendReady_){deferredAutoOld_=old;deferredAutoNew_=port_;migrated=QStringLiteral("Ожидание загрузки сцены OBS для безопасной проверки источника.");}
                    else if(automatic)migrated=migrateAutomaticPort(old,port_,pendingSceneUuid_);
                    else migrated=updateOwnedCurrentSources(old,port_,pendingSceneUuid_);
                    pendingSceneUuid_.clear();
                    portNotice_=automatic?QStringLiteral("Порт %1 был занят. Автоматически выбран %2. %3").arg(old).arg(port_).arg(migrated):QStringLiteral("Порт %1 сохранён. %2").arg(port_).arg(migrated);portDiagnostic_=portNotice_;startupConflictRetried_=false;
                    blog(LOG_INFO,"[MusicOverlay] selected port committed after authenticated readiness port=%u",unsigned(port_));
                }
                loading(QStringLiteral("Загрузка встроенного браузера OBS…"));
                blog(LOG_INFO,"[MusicOverlay] backend product/version/owner check passed");
                createBrowser();
            }
        });
    }

    void poll()
    {
        if(shutdown_){tick_.stop();return;}
        if(!child_){tick_.stop();return;}
        if(child_->state()==QProcess::NotRunning){
            tick_.stop();
            if(!browser_)error(QStringLiteral("Локальный сервер не запущен. Нажмите «Повторить»."));
            return;
        }
        if(!backendReady_||!privateHealth_){
            if(clock_.elapsed()>18000){
                stopChild();
                error(QStringLiteral("Не удалось безопасно подтвердить запуск локального сервера. Нажмите «Повторить»."));
            } else if(backendReady_&&!healthReply_)checkHealth();
            return;
        }
        if(browser_){tick_.stop();return;}
        if(clock_.elapsed()>30000){
            stopChild();
            error(QStringLiteral("Встроенный браузер OBS не готов. Перезапустите OBS или повторите подключение."));
            return;
        }
        createBrowser();
    }

    void createBrowser()
    {
        if(shutdown_||creatingBrowser_||browser_||!privateHealth_||!cef_||!cef_->initialized()||!browserHost_||!browserLayout_)return;
        creatingBrowser_=true;
        // Retire the startup label BEFORE creating/showing the native CEF child;
        // otherwise its former clipped text can briefly persist at the seam.
        statusWanted_=false;if(status_)status_->hide();if(retry_)retry_->hide();fitLayout();
        const QByteArray dockAddress=localUrl(port_,"/dock").toUtf8();
        auto *widget=cef_->create_widget(browserHost_,dockAddress.constData(),nullptr);
        creatingBrowser_=false;
        if(!widget){statusWanted_=true;if(status_)status_->setVisible(!panelCollapsed_);if(retry_)retry_->show();fitLayout();return;}
        browser_=widget;
        widget->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
        widget->setObjectName(QStringLiteral("musicOverlayEmbeddedCEF"));
        widget->setAccessibleName(QStringLiteral("MusicOverlay встроенный пульт"));
        // Default upstream OBS popup handler opens links in the user's
        // normal browser. No in-dock media player or additional sound source.
        widget->allowAllPopups(false);
        browserLayout_->addWidget(widget,1);
        browserLayout_->activate();fitLayout();widget->show();queueLayout();
        if(addOverlay_)addOverlay_->setEnabled(true);queueLayout();
        tick_.stop();diagnosticsTimer_.start();pumpNativeControls();
        if(!portNotice_.isEmpty()){if(portDiagnostic_.isEmpty())portDiagnostic_=portNotice_;portNotice_.clear();}
        blog(LOG_INFO,"[MusicOverlay] native QCef widget created with OBS browser API %d",kPanelVersion);
    }
    void destroyBrowser()
    {
        if(closingBrowser_)return;
        closingBrowser_=true;
        if(browser_){
            auto *widget=browser_.data();browser_.clear();
            widget->closeBrowser();delete widget;
        }
        if(retry_)retry_->show();
        fitLayout();queueLayout();
        if(addOverlay_)addOverlay_->setEnabled(false);
        closingBrowser_=false;
    }

    // Frontend hotkeys are configurable in OBS Settings. No default global
    // bindings, no operating-system keyboard hooks, no scene mutation.
    static void onHotkey(void *opaque,obs_hotkey_id,obs_hotkey_t *,bool pressed)
    {
        if(!pressed||!opaque)return;
        auto *entry=static_cast<HotkeyEntry *>(opaque);auto *owner=entry->owner;
        if(!owner||!entry->action)return;
        const QString action=QString::fromLatin1(entry->action);
        QMetaObject::invokeMethod(owner,[owner,action]{owner->requestHotkey(action);},Qt::QueuedConnection);
    }
    void registerHotkeys()
    {
        static const char *names[]={"MusicOverlay.TogglePlate"};
        static const char *labels[]={"MusicOverlay: Показать / скрыть плашку"};
        static const char *actions[]={"toggle-plate"};
        for(unsigned i=0;i<1;i++){hotkeys_[i].owner=this;hotkeys_[i].action=actions[i];hotkeys_[i].id=obs_hotkey_register_frontend(names[i],labels[i],onHotkey,&hotkeys_[i]);if(hotkeys_[i].id!=OBS_INVALID_HOTKEY_ID)++hotkeysRegistered_;}
        blog(LOG_INFO,"[MusicOverlay] configurable native hotkeys registered=%u",hotkeysRegistered_);
    }
    void unregisterHotkeys()
    {
        for(auto &entry:hotkeys_)if(entry.id!=OBS_INVALID_HOTKEY_ID){obs_hotkey_unregister(entry.id);entry.id=OBS_INVALID_HOTKEY_ID;}
        hotkeysRegistered_=0;
    }
    void resetNativeControls()
    {
        diagnosticsTimer_.stop();pendingHotkey_.clear();nativeCsrf_.clear();
        if(controlsReply_){auto *r=controlsReply_.data();controlsReply_.clear();r->abort();}
    }
    static QString sceneSourceStatus(obs_scene_t *scene,quint16 port,const char *path)
    {
        if(!scene)return QStringLiteral("unknown");
        // Scan only scene metadata, never mutate or show a source. The backend
        // separately checks the actual visible official player authorization.
        const QByteArray url=localUrl(port,path).toUtf8();PlayerSceneScan scan;scanScene(scene,scan,url.constData());
        if(scan.found>1)return QStringLiteral("duplicate");
        if(scan.otherPortFound)return QStringLiteral("other-port");
        if(!scan.found)return QStringLiteral("missing");
        // URL alone is not ownership. Reject copied markers with the wrong UUID,
        // ambiguous source instances across the collection, and foreign ports.
        struct Guard { const char *url,*kind;int port;unsigned count=0;bool owned=false; };
        Guard guard{url.constData(),path+1,int(port)};
        obs_enum_sources([](void *opaque,obs_source_t *src){
            auto &g=*static_cast<Guard*>(opaque);if(!isOurBrowserSource(src,g.url))return true;
            ++g.count;DataPtr mark(obs_source_get_private_settings(src),obs_data_release);
            if(!mark)return true;
            const char *uuid=obs_data_get_string(mark.get(),"musicOverlayOwnedUuid"),*ver=obs_data_get_string(mark.get(),"musicOverlayCreatedVersion");
            const char *actual=obs_source_get_uuid(src);
            g.owned=std::strcmp(obs_data_get_string(mark.get(),"musicOverlayOwner"),"music-overlay-native")==0&&std::strcmp(obs_data_get_string(mark.get(),"musicOverlayKind"),g.kind)==0&&obs_data_get_int(mark.get(),"musicOverlayPort")==g.port&&
                ((!*uuid&&!*ver)||(*uuid&&actual&&std::strcmp(uuid,actual)==0));
            return true;
        },&guard);
        if(guard.count>1)return QStringLiteral("duplicate");
        if(guard.count!=1||!guard.owned)return QStringLiteral("unowned");
        return scan.shown?QStringLiteral("ready"):QStringLiteral("hidden");
    }
    QJsonObject diagnosticSnapshot()
    {
        SourcePtr program(obs_frontend_get_current_scene(),obs_source_release);
        auto preview=selectedScene();auto *pg=program?obs_scene_from_source(program.get()):nullptr;auto *pv=preview?obs_scene_from_source(preview.get()):nullptr;
        const bool studio=obs_frontend_preview_program_mode_active();
        return {{"program",pg!=nullptr},{"preview",studio&&pv!=nullptr},{"studio",studio},{"outputs",outputsActive()},
                {"programPlate",sceneSourceStatus(pg,port_,"/overlay")},{"selectedPlate",studio?sceneSourceStatus(pv,port_,"/overlay"):QStringLiteral("unknown")},{"hotkeys",int(hotkeysRegistered_)},{"portNote",portDiagnostic_}};
    }
    void requestHotkey(const QString &action)
    {
        if(shutdown_||removing_||!privateHealth_||!child_||child_->state()!=QProcess::Running||portChangePending_)return;
        if(!pendingHotkey_.isEmpty()||hotkeyClock_.elapsed()-lastHotkeyMs_<250)return;
        lastHotkeyMs_=hotkeyClock_.elapsed();pendingHotkey_=action;pumpNativeControls();
    }
    void pumpNativeControls()
    {
        if(shutdown_||!privateHealth_||!child_||child_->state()!=QProcess::Running||portChangePending_||controlsReply_)return;
        const bool handshake=nativeCsrf_.isEmpty();const QString command=handshake?QString():pendingHotkey_;
        const char *endpoint=handshake?"/api/native/controls":command.isEmpty()?"/api/native/diagnostics":"/api/native/hotkey";
        const QByteArray owner=token_;const quint16 requestPort=port_;
        QNetworkRequest req{QUrl(localUrl(port_,endpoint))};
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);req.setTransferTimeout(1800);req.setRawHeader("X-MusicOverlay-Native-Instance",owner);
        QNetworkReply *reply=nullptr;
        if(handshake)reply=net_.get(req);
        else{auto snapshot=diagnosticSnapshot();QJsonObject body=command.isEmpty()?snapshot:QJsonObject{{"action",command},{"snapshot",snapshot}};
            if(!command.isEmpty())pendingHotkey_.clear();
            req.setHeader(QNetworkRequest::ContentTypeHeader,QStringLiteral("application/json"));req.setRawHeader("Origin",localUrl(port_,"").toUtf8());req.setRawHeader("X-Overlay-CSRF",nativeCsrf_);
            reply=net_.post(req,QJsonDocument(body).toJson(QJsonDocument::Compact));
        }
        if(!reply){pendingHotkey_.clear();return;}controlsReply_=reply;
        connect(reply,&QNetworkReply::finished,this,[this,reply,handshake,owner,requestPort,command]{
            if(controlsReply_==reply)controlsReply_.clear();
            const bool ok=reply->error()==QNetworkReply::NoError&&reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()==200;
            const auto body=ok?QJsonDocument::fromJson(reply->readAll()).object():QJsonObject{};reply->deleteLater();
            if(shutdown_||owner!=token_||requestPort!=port_||!privateHealth_)return;
            if(handshake){const QByteArray csrf=body.value("csrf").toString().toLatin1();const bool valid=csrf.size()==64&&std::all_of(csrf.cbegin(),csrf.cend(),[](char c){return(c>='0'&&c<='9')||(c>='a'&&c<='f');});
                if(ok&&valid&&body.value("version").toString()==QString::fromLatin1(kVersion)){nativeCsrf_=csrf;pumpNativeControls();}
                else pendingHotkey_.clear();return;
            }
            if(!ok){nativeCsrf_.clear();pendingHotkey_.clear();return;} // never retry a potentially executed command
            if(!command.isEmpty())blog(LOG_INFO,"[MusicOverlay] registered hotkey command acknowledged=%d",body.value("ok").toBool()?1:0);
            if(command.isEmpty()&&body.value("openPortDialog").toBool()&&!portDialogOpen_){QTimer::singleShot(0,this,[this,owner,requestPort]{if(!shutdown_&&owner==token_&&requestPort==port_&&privateHealth_&&browser_&&!portDialogOpen_)showPortDialog();});}
            if(!pendingHotkey_.isEmpty())pumpNativeControls();
        });
    }
    void setPinned(bool on)
    {
        if(shutdown_||!dock_)return;
        pinned_=on;
        if(on){
            if(!dock_->isFloating()){
                dock_->setFloating(true);
                // The web UI is designed for 320px and wider. A user who
                // pins the control window gets a readable initial width.
                dock_->resize(qMax(420,dock_->width()),qBound(380,dock_->height(),760));
            }
            dock_->show();dock_->raise();
            QTimer::singleShot(0,this,[this]{if(pinned_)applyTopmost(true);});
        } else {
            applyTopmost(false);
        }
    }
    void applyTopmost(bool on)
    {
        if(!dock_||!dock_->isFloating()){
            pinned_=false;
            if(top_){QSignalBlocker blocker(top_);top_->setChecked(false);}
            return;
        }
        HWND hwnd=reinterpret_cast<HWND>(dock_->winId());
        const bool success=IsWindow(hwnd)&&SetWindowPos(hwnd,on?HWND_TOPMOST:HWND_NOTOPMOST,
            0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE)!=FALSE;
        const bool actual=IsWindow(hwnd)&&(GetWindowLongPtrW(hwnd,GWL_EXSTYLE)&WS_EX_TOPMOST)!=0;
        pinned_=actual;
        if(top_){QSignalBlocker blocker(top_);top_->setChecked(actual);}
        if(return_)return_->setEnabled(true);
        if(!success||actual!=on)blog(LOG_INFO,"[MusicOverlay] topmost could not be changed");
        else if(lastReportedTopmost_!=(actual?1:0)){lastReportedTopmost_=actual?1:0;blog(LOG_INFO,"[MusicOverlay] floating window actual topmost=%d",lastReportedTopmost_);}
    }
    void redock()
    {
        if(shutdown_||!dock_)return;
        if(dock_->isFloating()){applyTopmost(false);dock_->setFloating(false);}
        pinned_=false;
        if(top_){QSignalBlocker blocker(top_);top_->setChecked(false);}
        dock_->show();dock_->raise();
    }
};

DockController *controller=nullptr;
bool frontendExited=false;
void onFrontend(enum obs_frontend_event event,void *)
{
    if(!controller)return;
    if(event==OBS_FRONTEND_EVENT_FINISHED_LOADING){controller->restoreProfileHotkeys();controller->finishLayout();controller->begin();}
    else if(event==OBS_FRONTEND_EVENT_PROFILE_CHANGED){controller->restoreProfileHotkeys();}
    else if(event==OBS_FRONTEND_EVENT_EXIT){
        frontendExited=true;
        obs_frontend_remove_event_callback(onFrontend,nullptr);
        controller->shutdown(true);
    }
}
}

bool obs_module_load(void)
{
    if(obs_get_version()!=LIBOBS_API_VER||std::strcmp(obs_get_version_string(),kObsVersion)!=0||
       std::strcmp(qVersion(),kQtVersion)!=0){
        blog(LOG_WARNING,"[MusicOverlay] incompatible OBS/Qt version; native dock requires OBS 33.0.3 x64 Qt 6.11.1");
        return false;
    }
    if(!qApp||QThread::currentThread()!=qApp->thread()){
        blog(LOG_WARNING,"[MusicOverlay] main GUI thread unavailable");
        return false;
    }
    frontendExited=false;
    controller=new DockController;
    if(!controller->installDock()){
        delete controller;controller=nullptr;return false;
    }
    obs_frontend_add_event_callback(onFrontend,nullptr);
    blog(LOG_INFO,"[MusicOverlay] native module %s loaded (OBS %s Qt %s)",kVersion,kObsVersion,kQtVersion);
    return true;
}
void obs_module_post_load(void)
{
    if(controller)controller->begin(true);
}
void obs_module_unload(void)
{
    if(!controller)return;
    if(!frontendExited){
        obs_frontend_remove_event_callback(onFrontend,nullptr);
        controller->shutdown(true);
    }
    delete controller;controller=nullptr;
}
const char *obs_module_name(void){return "MusicOverlay Native";}
const char *obs_module_description(void){return "MusicOverlay 4.1 native dock and floating controls for OBS";}
const char *obs_module_author(void){return "SHADNI";}

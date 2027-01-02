// SerialAgent M3.5 offscreen QML render & R0 skeleton logic verification (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cstdio>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFont>
#include <QGuiApplication>
#include <QImage>
#include <QMetaObject>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <QTimer>

#include "Acquisition/WizardController.h"
#include "Agent/AgentController.h"

namespace {

int g_qmlErrors = 0;
void renderMsgHandler(QtMsgType type, const QMessageLogContext&, const QString& msg)
{
  if (type == QtInfoMsg) {
    fprintf(stderr, "%s\n", msg.toUtf8().constData());
    return;
  }
  if (type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg) {
    if (msg.contains("ReferenceError") || msg.contains("TypeError") || msg.contains("undefined")
        || msg.contains("Unable to assign") || msg.contains("is not a function")
        || msg.contains("Cannot assign") || msg.contains("Non-existent property")) {
      ++g_qmlErrors;
      fprintf(stderr, "QML_ERR: %s\n", msg.toUtf8().constData());
    }
  }
}

class ThemeStub : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantMap colors READ colors CONSTANT)
  Q_PROPERTY(QVariantMap styles READ styles CONSTANT)
public:
  QVariantMap styles() const { return {}; }
  QVariantMap colors() const {
    return {
      {QStringLiteral("base"), QStringLiteral("#ffffff")},
      {QStringLiteral("groupbox_border"), QStringLiteral("#d0d4d8")},
      {QStringLiteral("groupbox_background"), QStringLiteral("#f2f3f5")},
      {QStringLiteral("text"), QStringLiteral("#1c1e21")},
      {QStringLiteral("placeholder_text"), QStringLiteral("#888888")},
      {QStringLiteral("pane_background"), QStringLiteral("#ffffff")},
      {QStringLiteral("pane_caption_bg_top"), QStringLiteral("#e6e9ee")},
      {QStringLiteral("pane_caption_bg_bottom"), QStringLiteral("#dfe3e8")},
      {QStringLiteral("pane_caption_border"), QStringLiteral("#c5cbd3")},
      {QStringLiteral("pane_caption_foreground"), QStringLiteral("#1c1e21")},
    };
  }
};

class FontsStub : public QObject {
  Q_OBJECT
public:
  Q_INVOKABLE QFont customUiFont(qreal scale, bool bold) const {
    QFont f; f.setPointSizeF(10.0 * scale); f.setBold(bold); return f;
  }
  Q_PROPERTY(QFont uiFont READ uiFont CONSTANT)
  QFont uiFont() const { return QFont(); }
};

class IconRegistryStub : public QObject {
  Q_OBJECT
public:
  QString m_svgPath;
  Q_INVOKABLE QString iconByIdOn(const QString&, const QString&, int) { return m_svgPath; }
};

class AlarmsStub : public QObject {
  Q_OBJECT
public:
  Q_INVOKABLE void playEvent(const QString&) {}
};

class IoManagerStub : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool isConnected READ isConnected CONSTANT)
public:
  bool isConnected() const { return false; }
  Q_INVOKABLE void disconnectDevice() {}
};

class MainWindowStub : public QObject {
  Q_OBJECT
  Q_PROPERTY(int workbenchView MEMBER m_view NOTIFY stateChanged)
  Q_PROPERTY(bool workbenchPanelOpen MEMBER m_open NOTIFY stateChanged)
  Q_PROPERTY(bool workbenchAutoCollapse MEMBER m_auto NOTIFY stateChanged)
  Q_PROPERTY(int workbenchRightView MEMBER m_rightView NOTIFY stateChanged)
public:
  int m_view = 0;
  bool m_open = true;
  bool m_auto = true;
  int m_rightView = 0;
signals:
  void stateChanged();
};

class AppStub : public QObject {
  Q_OBJECT
public:
  Q_INVOKABLE void mainWindowShowDashboard() {}
};

void pumpMs(int ms)
{
  QElapsedTimer t;
  t.start();
  while (t.elapsed() < ms) {
    QEventLoop loop;
    QTimer::singleShot(25, &loop, &QEventLoop::quit);
    loop.exec();
  }
}

int countObjectsByClassName(QObject* o, const QByteArray& needle)
{
  if (!o) return 0;
  int n = 0;
  if (QByteArray(o->metaObject()->className()).contains(needle))
    n += 1;
  const auto kids = o->children();
  for (QObject* c : kids)
    n += countObjectsByClassName(c, needle);
  return n;
}

} // namespace

int main(int argc, char* argv[])
{
  QGuiApplication app(argc, argv);
  QCoreApplication::setOrganizationName("SerialAgentTests");
  QCoreApplication::setApplicationName("sa_serial_qml_render");
  const QStringList args = app.arguments();
  qInstallMessageHandler(renderMsgHandler);
  const QString outDir = args.size() > 1 ? args.at(1) : QDir::temp().absoluteFilePath("sa_serial_qml_shots");
  QDir().mkpath(outDir);
  const QString src = QStringLiteral(SA_SOURCE_DIR);

  QTemporaryDir tmpDir;
  qputenv("SA_PROFILE_DIR", tmpDir.path().toUtf8());
  qputenv("SA_GEAR_DIR", (tmpDir.path() + "/gears").toUtf8());
  qputenv("SA_AGENT_TEST_KEY", "1");

  auto& wc = Sa::WizardController::instance();
  ThemeStub theme; FontsStub fonts; AlarmsStub alarms; IoManagerStub ioStub; AppStub appStub;
  MainWindowStub mwStub;
  IconRegistryStub iconStub;
  iconStub.m_svgPath = QUrl::fromLocalFile(src + "/app/rcc/icons/buttons/workspace-settings.svg").toString();

  int failures = 0;
  auto assertTrue = [&](bool ok, const char* label) {
    fprintf(stderr, "%s %s\n", ok ? "[PASS]" : "[FAIL]", label);
    if (!ok) ++failures;
  };

  auto setupEngine = [&](QQmlEngine& e) {
    e.addImportPath(src + "/app/qml");
    e.rootContext()->setContextProperty("Cpp_Acquisition", &wc);
    e.rootContext()->setContextProperty("Cpp_Agent", &Sa::AgentController::instance());
    e.rootContext()->setContextProperty("Cpp_ThemeManager", &theme);
    e.rootContext()->setContextProperty("Cpp_Misc_CommonFonts", &fonts);
    e.rootContext()->setContextProperty("Cpp_UI_Alarms", &alarms);
    e.rootContext()->setContextProperty("Cpp_IO_Manager", &ioStub);
    e.rootContext()->setContextProperty("app", &appStub);
    e.rootContext()->setContextProperty("Cpp_Misc_IconRegistry", &iconStub);
    e.rootContext()->setContextProperty("mainWindow", &mwStub);
  };

  // 1. Render WizardFormTab in RS-232 and RS-485 modes
  auto renderForm = [&](const QString& proto, const QString& pngName, int h) {
    wc.setProtocol(proto);
    wc.setPort(QStringLiteral("/dev/ttyUSB0"));
    QQmlEngine engine;
    setupEngine(engine);
    QQuickView view(&engine, nullptr);
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.resize(440, h);
    view.setSource(QUrl::fromLocalFile(src + "/app/qml/MainWindow/Acquisition/WizardFormTab.qml"));
    view.show();
    pumpMs(400);
    QImage img = view.grabWindow();
    const bool ok = view.rootObject() && !img.isNull() && img.save(outDir + "/" + pngName);
    assertTrue(ok, qPrintable(QString("Render form ") + proto));
    QObject* pCombo = view.rootObject() ? view.rootObject()->findChild<QObject*>("protocolSelect") : nullptr;
    const QVariantList pModel = pCombo ? pCombo->property("model").toList() : QVariantList();
    bool noGear = (pModel.size() == 4);
    for (const auto& v : pModel)
      if (v.toString() == QStringLiteral("gear")) noGear = false;
    assertTrue(pCombo != nullptr && noGear,
               qPrintable(QString("Gear hidden from protocol dropdown (") + proto + ")"));
    bool gearPanelHidden = false;
    if (view.rootObject()) {
      for (QObject* c : view.rootObject()->findChildren<QObject*>()) {
        if (c->property("title").toString() == QStringLiteral("③ Gear 插件（本地沙箱运行）")
            && c->property("visible").isValid()) {
          gearPanelHidden = !c->property("visible").toBool();
          break;
        }
      }
    }
    assertTrue(gearPanelHidden, "Wizard Gear plugin panel is not visible");
    view.hide();
  };
  renderForm("serial-232", "form_rs232.png", 1350);
  renderForm("serial-485", "form_rs485.png", 1500);

  // 2. Full AcquisitionWorkbench R0 with stub Console.qml sibling
  QTemporaryDir workRoot;
  const QString base = workRoot.path();
  QDir().mkpath(base + "/MainWindow/Panes");
  QFile::link(src + "/app/qml/Widgets", base + "/Widgets");
  QFile::link(src + "/app/qml/MainWindow/Acquisition", base + "/MainWindow/Acquisition");
  {
    QFile stubConsole(base + "/MainWindow/Panes/Console.qml");
    stubConsole.open(QIODevice::WriteOnly);
    stubConsole.write("import QtQuick\nRectangle { property bool headerVisible: true; property bool compactToolbar: false; property bool flexibleWidth: false; color: '#1e272e'; radius: 4\n"
                      "  Text { anchors.centerIn: parent; color: '#dfe6e9'; text: 'Console 显示区（测试桩）' }\n}\n");
    stubConsole.close();

    QFile srcWb(src + "/app/qml/MainWindow/Panes/AcquisitionWorkbench.qml");
    srcWb.open(QIODevice::ReadOnly);
    QFile dstWb(base + "/MainWindow/Panes/AcquisitionWorkbench.qml");
    dstWb.open(QIODevice::WriteOnly);
    dstWb.write(srcWb.readAll());
    dstWb.close();
  }

  wc.setProtocol("modbus-rtu");
  QQmlEngine wbEngine;
  setupEngine(wbEngine);
  QQuickView wbView(&wbEngine, nullptr);
  wbView.setResizeMode(QQuickView::SizeRootObjectToView);
  wbView.resize(1280, 760);
  wbView.setSource(QUrl::fromLocalFile(base + "/MainWindow/Panes/AcquisitionWorkbench.qml"));
  wbView.show();
  pumpMs(500);
  QObject* rootObj = wbView.rootObject();
  assertTrue(rootObj != nullptr, "AcquisitionWorkbench R0 root loads");

  if (rootObj) {
    assertTrue(rootObj->property("panelOpen").toBool() && rootObj->property("currentView").toInt() == 0,
               "Default state is parameter form panel open (no tabs)");
    assertTrue(rootObj->findChild<QObject*>("leftTabs") == nullptr, "Left TabBar (leftTabs) does not exist");
    assertTrue(rootObj->findChild<QObject*>("leftRail") == nullptr, "Left vertical rail removed (switcher moved to top toolbar)");
    assertTrue(rootObj->findChild<QObject*>("rightTabs") == nullptr, "Right TabBar row removed (view switcher moved to top toolbar)");
    assertTrue(rootObj->property("autoCollapseOnAcquire").toBool(), "autoCollapseOnAcquire defaults to true");

    assertTrue(rootObj->findChild<QObject*>("workbenchControlBar") == nullptr,
               "Separate top control bar removed (all controls merged into bottom bar)");
    QQuickItem* bottomBar0 = rootObj->findChild<QQuickItem*>("workbenchStatusBar");
    bool bottomFits = false;
    bool hasAllActions = false;
    if (bottomBar0 && rootObj->inherits("QQuickItem")) {
      QQuickItem* ri = qobject_cast<QQuickItem*>(rootObj);
      const QPointF br = bottomBar0->mapToItem(ri, QPointF(bottomBar0->width(), 0));
      bottomFits = br.x() <= ri->width() + 1.0;
      bool foundCsv = false, foundProbe = false, foundStart = false, foundDash = false;
      for (QObject* c : bottomBar0->findChildren<QObject*>()) {
        const QString t = c->property("text").toString();
        if (t == QStringLiteral("CSV 记录")) foundCsv = true;
        if (t == QStringLiteral("只读试采")) foundProbe = true;
        if (t == QStringLiteral("开始采集")) foundStart = true;
        if (t == QStringLiteral("大屏看板")) foundDash = true;
      }
      hasAllActions = foundCsv && foundProbe && foundStart && !foundDash;
    }
    assertTrue(bottomFits, "Bottom merged status/action bar fits inside window root width");
    assertTrue(hasAllActions, "Bottom bar has CSV 记录 / 只读试采 / 开始采集 and 大屏看板 moved to top toolbar");
    QImage imgDefault = wbView.grabWindow();
    assertTrue(!imgDefault.isNull() && imgDefault.save(outDir + "/workbench_default.png"),
               "Saved workbench_default.png");

    // Rail icon switching via function
    QVariant aIdx(1), aExp(true);
    const bool fnOk = QMetaObject::invokeMethod(rootObj, "openLeftView", Qt::DirectConnection,
                                                QGenericArgument("QVariant", &aIdx),
                                                QGenericArgument("QVariant", &aExp));
    mwStub.setProperty("workbenchView", 1);
    mwStub.setProperty("workbenchPanelOpen", true);
    pumpMs(200);
    assertTrue(rootObj->property("currentView").toInt() == 1, "Switch left view to AI via property update");
    assertTrue(fnOk, "openLeftView invokable callable");

    // Collapse left panel -> leftPanel width shrinks to 0
    mwStub.setProperty("workbenchPanelOpen", false);
    mwStub.setProperty("workbenchView", 0);
    pumpMs(300);
    QQuickItem* lp = rootObj->findChild<QQuickItem*>("leftPanel");
    assertTrue(lp && (!lp->isVisible() || lp->width() < 1), "Left panel collapsed leaves full width to data area");
    QImage imgCollapsed = wbView.grabWindow();
    imgCollapsed.save(outDir + "/workbench_collapsed.png");

    // Status bar sits at the very bottom of the workbench
    QQuickItem* statusBar = rootObj->findChild<QQuickItem*>("workbenchStatusBar");
    bool statusAtBottom = false;
    if (statusBar) {
      QQuickItem* ri = qobject_cast<QQuickItem*>(rootObj);
      const QPointF p = statusBar->mapToItem(ri, QPointF(0, 0));
      statusAtBottom = p.y() >= ri->height() - 46 && p.y() > ri->height() * 0.8
                       && qAbs(p.y() + statusBar->height() - ri->height()) < 2.0;
    }
    assertTrue(statusBar != nullptr && statusAtBottom, "Status bar is placed at the bottom of workbench");

    // Reopen and switch to serial-485 -> right view 0 = 原始报文 shows serial bars and bottom send input
    mwStub.setProperty("workbenchPanelOpen", true);
    wc.setProtocol("serial-485");
    mwStub.setProperty("workbenchRightView", 0);
    pumpMs(400);
    QQuickItem* sendInput = rootObj->findChild<QQuickItem*>("bottomSendInput");
    QQuickItem* captionTitle = rootObj->findChild<QQuickItem*>("rightViewCaptionTitle");
    assertTrue(rootObj->property("rightView").toInt() == 0, "Right content view switched to 调试台 (index 0, first)");
    assertTrue(captionTitle && captionTitle->property("text").toString() == QStringLiteral("调试台"),
               "Pane-style top caption bar shows 调试台");
    assertTrue(sendInput && sendInput->isVisible(), "Serial-485 mode shows bottom raw send bar in raw tab");
    mwStub.setProperty("workbenchRightView", 1);
    pumpMs(150);
    assertTrue(rootObj->property("rightView").toInt() == 1 && captionTitle
               && captionTitle->property("text").toString() == QStringLiteral("数值表"),
               "Right view index 1 maps to 数值表 with top caption border");
    mwStub.setProperty("workbenchRightView", 2);
    pumpMs(150);
    assertTrue(rootObj->property("rightView").toInt() == 2 && captionTitle
               && captionTitle->property("text").toString() == QStringLiteral("实时曲线"),
               "Right view index 2 maps to 实时曲线 with top caption border");
    mwStub.setProperty("workbenchRightView", 0);
    pumpMs(150);
    QImage imgSerial = wbView.grabWindow();
    imgSerial.save(outDir + "/workbench_serial485.png");
  }
  // Verify auto-collapse on real acquisition start signal (use nonexistent port so worker fails cleanly offline)
  if (rootObj) {
    mwStub.setProperty("workbenchPanelOpen", true);
    mwStub.setProperty("workbenchAutoCollapse", true);
    wc.setProtocol("modbus-rtu");
    wc.setPort("nonexistent-port-zzz");
    mwStub.setProperty("workbenchAutoCollapse", true);
    // Trigger onAcquiringChanged via startAcquisition (passes port non-empty validation, sets m_acquiring=true synchronously).
    wc.setPollIntervalMs(200);
    wc.startAcquisition();
    pumpMs(40);
    assertTrue(!rootObj->property("panelOpen").toBool(), "startAcquisition auto-collapses left panel when setting enabled");
    wc.stopAcquisition();
    pumpMs(80);
  }
  wbView.hide();

  fprintf(stderr, "QML binding errors: %d, failed checks: %d\n", g_qmlErrors, failures);
  return (g_qmlErrors == 0 && failures == 0) ? 0 : 1;
}

#include "sa_serial_qml_render.moc"

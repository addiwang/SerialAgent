// SerialAgent M3 offscreen QML render verification (GPL-3.0-or-later)
// Renders the real WizardFormTab.qml and ProfilesTab.qml via software scene graph
// (QT_QPA_PLATFORM=offscreen) and fails if QML warnings/errors occur.
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFont>
#include <QImage>
#include <QQmlEngine>
#include <QQmlContext>
#include <QTemporaryDir>
#include <QQmlError>
#include <QQuickView>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>
#include <QVariantMap>
#include <QVector>

#include "Acquisition/WizardController.h"
#include "Gear/GearLibrary.h"

namespace {

int g_qmlWarnErrors = 0;
void renderMsgHandler(QtMsgType type, const QMessageLogContext&, const QString& msg) {

  if (type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg) {
    if (msg.contains("ReferenceError") || msg.contains("TypeError") || msg.contains("undefined")
        || msg.contains("Unable to assign") || msg.contains("is not a function")
        || msg.contains("Cannot assign") || msg.contains("Non-existent property")) {
      ++g_qmlWarnErrors;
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
    };
  }
};

class FontsStub : public QObject {
  Q_OBJECT
public:
  Q_INVOKABLE QFont customUiFont(qreal scale, bool bold) const {
    QFont f;
    f.setPointSizeF(10.0 * scale);
    f.setBold(bold);
    return f;
  }
};

class AlarmsStub : public QObject {
  Q_OBJECT
public:
  Q_INVOKABLE void playEvent(const QString&) {}
};

void pumpMs(int ms)
{
  QElapsedTimer t;
  t.start();
  while (t.elapsed() < ms) {
    QEventLoop loop;
    QTimer::singleShot(30, &loop, &QEventLoop::quit);
    loop.exec();
  }
}

} // namespace

int main(int argc, char* argv[])
{
  QGuiApplication app(argc, argv);
  qInstallMessageHandler(renderMsgHandler);
  const QStringList args = app.arguments();
  const QString outDir = args.size() > 1 ? args.at(1) : QDir::temp().absoluteFilePath("sa_m3_qml_shots");
  QDir().mkpath(outDir);

  QTemporaryDir gearTmp;
  QTemporaryDir profTmp;
  qputenv("SA_GEAR_DIR", gearTmp.path().toUtf8());
  qputenv("SA_PROFILE_DIR", profTmp.path().toUtf8());

  // Pre-populate Gear library via real importer (uses Rust fixture binaries).
  QString err;
  const QString srcDir = QStringLiteral(SA_SOURCE_DIR);
  const QString f1 = srcDir + QStringLiteral("/tests/fixtures/gears/bin/serial_frame_v1.wasm");
  const QString f2 = srcDir + QStringLiteral("/tests/fixtures/gears/bin/serial_frame_v2.wasm");
  const QString sid = Sa::GearLibrary::importWasm(f1, &err);
  Sa::GearLibrary::importWasm(f2, &err);
  if (sid.isEmpty()) {
    qWarning() << "Gear import failed" << err;
    return 2;
  }

  auto& wc = Sa::WizardController::instance();
  wc.selectGear(sid, 1);
  wc.replayGearHex(QStringLiteral("AA 55 19 3C 7F"));
  pumpMs(700);

  int qmlErrors = 0;
  auto renderFile = [&](const QString& qmlRel, const QString& pngName, int w, int h) {
    QQmlEngine engine;
    engine.addImportPath(srcDir + QStringLiteral("/app/qml"));
    engine.rootContext()->setContextProperty(QStringLiteral("Cpp_Acquisition"), &wc);
    ThemeStub theme;
    FontsStub fonts;
    AlarmsStub alarms;
    engine.rootContext()->setContextProperty(QStringLiteral("Cpp_ThemeManager"), &theme);
    engine.rootContext()->setContextProperty(QStringLiteral("Cpp_Misc_CommonFonts"), &fonts);
    engine.rootContext()->setContextProperty(QStringLiteral("Cpp_UI_Alarms"), &alarms);

    QQuickView view(&engine, nullptr);
    QObject::connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError>& list) {
      for (const auto& e : list) {
        qWarning().noquote() << QStringLiteral("QML-WARN: %1").arg(e.toString());
        ++qmlErrors;
      }
    });
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.resize(w, h);
    view.setSource(QUrl::fromLocalFile(srcDir + QLatin1Char('/') + qmlRel));
    if (!view.rootObject()) {
      qWarning() << "Failed to load QML root:" << qmlRel;
      return false;
    }
    view.show();
    pumpMs(600);
    QImage img = view.grabWindow();
    const bool saved = !img.isNull() && img.save(outDir + QLatin1Char('/') + pngName);
    qInfo() << (saved ? "Rendered OK:" : "Render FAILED:") << pngName << img.size();
    view.hide();
    return saved;
  };

  // Render Gear protocol form directly (selectGear already set protocol=gear).
  bool ok1 = renderFile(QStringLiteral("app/qml/MainWindow/Acquisition/WizardFormTab.qml"),
                        QStringLiteral("wizard_gear.png"), 420, 1080);
  // Render Modbus form by switching protocol via controller before creating fresh engine.
  wc.setProtocol(QStringLiteral("modbus-tcp"));
  bool ok2 = renderFile(QStringLiteral("app/qml/MainWindow/Acquisition/WizardFormTab.qml"),
                        QStringLiteral("wizard_modbus.png"), 420, 880);
  // Render ProfilesTab (Gear library section with v1 & v2 rows).
  wc.selectGear(sid, 2);
  bool ok3 = renderFile(QStringLiteral("app/qml/MainWindow/Acquisition/ProfilesTab.qml"),
                        QStringLiteral("profiles_gears.png"), 420, 760);

  qInfo() << "QML binding warnings:" << g_qmlWarnErrors;
  return (ok1 && ok2 && ok3 && g_qmlWarnErrors == 0) ? 0 : 1;
}

#include "sa_m3_qml_render.moc"

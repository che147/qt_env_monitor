#include "core/database.h"
#include "core/databaseworker.h"
#include "core/thresholdservice.h"
#include "net/tcpserver.h"
#include "protocol.h"
#include "ui/logindialog.h"
#include "ui/mainwindow.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QPalette>
#include <QStyleFactory>
#include <QThread>
#include <QtGlobal>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
#endif

namespace {

void applyLightTheme(QApplication &app)
{
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    QPalette palette;
    palette.setColor(QPalette::Window, QColor(QStringLiteral("#f3f5f9")));
    palette.setColor(QPalette::WindowText, QColor(QStringLiteral("#1f2937")));
    palette.setColor(QPalette::Base, QColor(QStringLiteral("#ffffff")));
    palette.setColor(QPalette::AlternateBase, QColor(QStringLiteral("#f8fafc")));
    palette.setColor(QPalette::ToolTipBase, QColor(QStringLiteral("#ffffff")));
    palette.setColor(QPalette::ToolTipText, QColor(QStringLiteral("#111827")));
    palette.setColor(QPalette::Text, QColor(QStringLiteral("#1f2937")));
    palette.setColor(QPalette::Button, QColor(QStringLiteral("#ffffff")));
    palette.setColor(QPalette::ButtonText, QColor(QStringLiteral("#1f2937")));
    palette.setColor(QPalette::BrightText, QColor(QStringLiteral("#ffffff")));
    palette.setColor(QPalette::Link, QColor(QStringLiteral("#2563eb")));
    palette.setColor(QPalette::Highlight, QColor(QStringLiteral("#2563eb")));
    palette.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#ffffff")));
    palette.setColor(QPalette::PlaceholderText, QColor(QStringLiteral("#9ca3af")));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor(QStringLiteral("#9ca3af")));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(QStringLiteral("#9ca3af")));
    palette.setColor(QPalette::Disabled, QPalette::WindowText, QColor(QStringLiteral("#9ca3af")));
    app.setPalette(palette);

    app.setStyleSheet(QStringLiteral(R"QSS(
QWidget {
    font-family: "Microsoft YaHei UI", "Microsoft YaHei", "Segoe UI", sans-serif;
    font-size: 13px;
    color: #1f2937;
}
QMainWindow, QDialog { background: #f3f5f9; }
QDialog { background: #ffffff; }
#headerBar { background: #ffffff; border-bottom: 1px solid #e5e7eb; }
#appTitle { font-size: 20px; font-weight: 700; color: #0f172a; }
#appSubtitle { font-size: 12px; color: #64748b; }
#userChip {
    background: #eff6ff; color: #1d4ed8; border: 1px solid #bfdbfe;
    border-radius: 13px; padding: 5px 14px; font-weight: 600;
}
QTabWidget#mainTabs::pane { border: none; background: #f3f5f9; margin-top: -1px; }
QTabBar::tab {
    background: #e8edf5; color: #475569; padding: 9px 24px; margin-right: 3px;
    border-top-left-radius: 6px; border-top-right-radius: 6px;
}
QTabBar::tab:selected { background: #f3f5f9; color: #1d4ed8; font-weight: 700; border-bottom: 2px solid #2563eb; }
QTabBar::tab:hover:!selected { background: #dde5f1; }
QGroupBox {
    background: #ffffff; border: 1px solid #e5e7eb; border-radius: 8px;
    margin-top: 10px; font-weight: 600; color: #334155;
}
QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; left: 12px; padding: 0 4px; color: #334155; }
QTableView {
    background: #ffffff; alternate-background-color: #f8fafc;
    border: 1px solid #e5e7eb; border-radius: 6px; outline: none;
    selection-background-color: #dbeafe; selection-color: #0f172a;
}
QHeaderView::section {
    background: #f1f5f9; color: #475569; padding: 7px 8px; border: none;
    border-bottom: 1px solid #e2e8f0; border-right: 1px solid #e2e8f0; font-weight: 600;
}
QPushButton {
    background: #ffffff; border: 1px solid #cbd5e1; border-radius: 6px;
    padding: 6px 14px; color: #1f2937;
}
QPushButton:hover { background: #f1f5f9; }
QPushButton:pressed { background: #e2e8f0; }
QPushButton:disabled { background: #f1f5f9; color: #94a3b8; border-color: #e2e8f0; }
QPushButton#primaryButton { background: #2563eb; border-color: #2563eb; color: #ffffff; font-weight: 600; }
QPushButton#primaryButton:hover { background: #1d4ed8; }
QPushButton#primaryButton:pressed { background: #1e40af; }
QPushButton#primaryButton:disabled { background: #93c5fd; border-color: #93c5fd; color: #eff6ff; }
QPushButton#dangerButton { background: #ffffff; border-color: #fca5a5; color: #b91c1c; }
QPushButton#dangerButton:hover { background: #fef2f2; }
QComboBox, QLineEdit, QSpinBox, QDoubleSpinBox, QDateTimeEdit {
    background: #ffffff; border: 1px solid #cbd5e1; border-radius: 6px; padding: 5px 8px; min-height: 20px;
}
QComboBox:focus, QLineEdit:focus, QDoubleSpinBox:focus, QSpinBox:focus, QDateTimeEdit:focus { border: 1px solid #2563eb; }
QComboBox:disabled, QLineEdit:disabled, QDoubleSpinBox:disabled, QDateTimeEdit:disabled {
    background: #f8fafc; color: #94a3b8;
}
QCheckBox { color: #334155; spacing: 6px; }
QCheckBox:disabled { color: #94a3b8; }
QFrame#valueCard { background: #f8fafc; border: 1px solid #e2e8f0; border-radius: 8px; }
#cardTitle { color: #64748b; font-size: 12px; }
#cardHint { color: #6b7280; font-size: 11px; }
#sectionTitle { font-size: 16px; font-weight: 700; color: #0f172a; }
#actuatorState { color: #6b7280; font-weight: 600; }
#feedbackLabel { color: #6b7280; font-size: 12px; }
#hintLabel { color: #64748b; font-size: 12px; }
#statusLabel { color: #475569; font-size: 12px; }
QStatusBar { background: #ffffff; border-top: 1px solid #e5e7eb; }
QStatusBar::item { border: none; }
#loginTitle { font-size: 20px; font-weight: 700; color: #0f172a; }
#loginSubtitle { font-size: 12px; color: #64748b; }
#errorLabel { color: #dc2626; font-size: 12px; }
)QSS"));
}

#ifdef Q_OS_WIN
void forceLightTitleBar(QWidget *widget)
{
    if (!widget) {
        return;
    }
    const HWND hwnd = reinterpret_cast<HWND>(widget->winId());
    const BOOL dark = FALSE;
    // DWMWA_USE_IMMERSIVE_DARK_MODE = 20，强制浅色标题栏，避免系统深色模式下截图发灰
    DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));
}
#endif

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("envmonitor"));
    app.setOrganizationName(QStringLiteral("DGUT-Qt-CourseDesign"));
    applyLightTheme(app);

    // 命令行参数：--port 9527 / --db <path> / --login user:password（自动化验证时跳过登录框）
    quint16 port = Protocol::DefaultPort;
    QString dbPath = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("envmonitor.db"));
    QString loginSpec;
    const QStringList args = QCoreApplication::arguments();
    for (int i = 1; i < args.size(); ++i) {
        const QString &arg = args.at(i);
        if (arg == QLatin1String("--port") && i + 1 < args.size()) {
            port = static_cast<quint16>(args.at(++i).toUShort());
        } else if (arg == QLatin1String("--db") && i + 1 < args.size()) {
            dbPath = args.at(++i);
        } else if (arg == QLatin1String("--login") && i + 1 < args.size()) {
            loginSpec = args.at(++i);
        }
    }

    QString error;
    if (!Database::open(dbPath, &error)) {
        QMessageBox::critical(nullptr, QStringLiteral("启动失败"),
                              QStringLiteral("数据库初始化失败：%1").arg(error));
        return 1;
    }

    ThresholdService thresholds;
    if (!thresholds.reload(&error)) {
        QMessageBox::warning(nullptr, QStringLiteral("启动提示"),
                             QStringLiteral("阈值加载失败：%1").arg(error));
    }

    // 后台写库线程：所有遥测与命令记录通过队列连接写入 SQLite
    QThread workerThread;
    auto *worker = new DatabaseWorker(dbPath);
    worker->moveToThread(&workerThread);
    QObject::connect(&workerThread, &QThread::started, worker, &DatabaseWorker::initialize);
    QObject::connect(&workerThread, &QThread::finished, worker, &QObject::deleteLater);
    workerThread.start();

    TcpServer server;
    if (!server.listen(port)) {
        QMessageBox::critical(nullptr, QStringLiteral("启动失败"),
                              QStringLiteral("无法监听 127.0.0.1:%1，请检查端口是否被占用。").arg(port));
        workerThread.quit();
        workerThread.wait();
        Database::close();
        return 1;
    }

    QString userName;
    bool admin = false;
    bool loggedIn = false;
    if (!loginSpec.isEmpty()) {
        const int sep = loginSpec.indexOf(QLatin1Char(':'));
        if (sep > 0) {
            const QString user = loginSpec.left(sep);
            const QString password = loginSpec.mid(sep + 1);
            LoginDialog::Role role = LoginDialog::Role::Guest;
            if (LoginDialog::validateCredentials(user, password, &role)) {
                userName = user;
                admin = (role == LoginDialog::Role::Admin);
                loggedIn = true;
            }
        }
        if (!loggedIn) {
            QMessageBox::critical(nullptr, QStringLiteral("登录失败"),
                                  QStringLiteral("--login 参数格式应为 user:password，且账号密码需正确。"));
            server.stop();
            workerThread.quit();
            workerThread.wait();
            Database::close();
            return 1;
        }
    } else {
        LoginDialog dialog;
        if (dialog.exec() != QDialog::Accepted) {
            server.stop();
            workerThread.quit();
            workerThread.wait();
            Database::close();
            return 0;
        }
        userName = dialog.userName();
        admin = dialog.isAdmin();
    }

    MainWindow window(&server, &thresholds, worker, userName, admin);
    window.show();
#ifdef Q_OS_WIN
    forceLightTitleBar(&window);
#endif

    const int exitCode = app.exec();
    server.stop();
    workerThread.quit();
    workerThread.wait();
    Database::close();
    return exitCode;
}

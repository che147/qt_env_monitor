#include "simulatorwindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QPalette>
#include <QStyleFactory>
#include <QTimer>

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
    palette.setColor(QPalette::Text, QColor(QStringLiteral("#1f2937")));
    palette.setColor(QPalette::Button, QColor(QStringLiteral("#ffffff")));
    palette.setColor(QPalette::ButtonText, QColor(QStringLiteral("#1f2937")));
    palette.setColor(QPalette::Highlight, QColor(QStringLiteral("#2563eb")));
    palette.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#ffffff")));
    app.setPalette(palette);

    app.setStyleSheet(QStringLiteral(R"QSS(
QWidget {
    font-family: "Microsoft YaHei UI", "Microsoft YaHei", "Segoe UI", sans-serif;
    font-size: 13px;
    color: #1f2937;
}
QGroupBox {
    background: #ffffff; border: 1px solid #e5e7eb; border-radius: 8px;
    margin-top: 10px; font-weight: 600; color: #334155;
}
QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; left: 12px; padding: 0 4px; color: #334155; }
QLineEdit, QSpinBox, QDoubleSpinBox {
    background: #ffffff; border: 1px solid #cbd5e1; border-radius: 6px; padding: 5px 8px; min-height: 20px;
}
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus { border: 1px solid #2563eb; }
QLineEdit:disabled, QSpinBox:disabled { background: #f8fafc; color: #94a3b8; }
QPushButton {
    background: #ffffff; border: 1px solid #cbd5e1; border-radius: 6px;
    padding: 6px 14px; color: #1f2937;
}
QPushButton:hover { background: #f1f5f9; }
QPushButton:disabled { background: #f1f5f9; color: #94a3b8; border-color: #e2e8f0; }
QPushButton#primaryButton { background: #2563eb; border-color: #2563eb; color: #ffffff; font-weight: 600; }
QPushButton#primaryButton:hover { background: #1d4ed8; }
QPushButton#primaryButton:disabled { background: #93c5fd; border-color: #93c5fd; color: #eff6ff; }
QCheckBox { color: #334155; spacing: 6px; }
#hintLabel { color: #64748b; font-size: 11px; }
QPlainTextEdit#simLog {
    background: #f8fafc; border: 1px solid #e5e7eb; border-radius: 6px;
    font-family: "Cascadia Mono", Consolas, "Microsoft YaHei", monospace; font-size: 12px; color: #334155;
}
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
    DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));
}
#endif

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("simulator"));
    app.setOrganizationName(QStringLiteral("DGUT-Qt-CourseDesign"));
    applyLightTheme(app);

    SimulatorWindow window;
    window.show();
#ifdef Q_OS_WIN
    forceLightTitleBar(&window);
#endif
    if (QCoreApplication::arguments().contains(QStringLiteral("--autoconnect"))) {
        QTimer::singleShot(500, &window, [&window]() { window.startAutoConnect(); });
    }
    return app.exec();
}

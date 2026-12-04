#include "gui/main_window.hpp"

#include <QApplication>
#include <QColor>
#include <QIcon>
#include <QPalette>
#include <QStyleFactory>

namespace {

void applyDarkFusionTheme(QApplication& app) {
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    QPalette palette;
    const QColor windowBg(24, 26, 32);
    const QColor panelBg(32, 35, 43);
    const QColor altBg(39, 43, 52);
    const QColor textColor(232, 236, 243);
    const QColor mutedText(152, 160, 176);
    const QColor accentColor(59, 130, 246);
    const QColor disabledText(110, 116, 130);

    palette.setColor(QPalette::Window, windowBg);
    palette.setColor(QPalette::WindowText, textColor);
    palette.setColor(QPalette::Base, panelBg);
    palette.setColor(QPalette::AlternateBase, altBg);
    palette.setColor(QPalette::ToolTipBase, panelBg);
    palette.setColor(QPalette::ToolTipText, textColor);
    palette.setColor(QPalette::Text, textColor);
    palette.setColor(QPalette::PlaceholderText, mutedText);
    palette.setColor(QPalette::Button, panelBg);
    palette.setColor(QPalette::ButtonText, textColor);
    palette.setColor(QPalette::BrightText, Qt::white);
    palette.setColor(QPalette::Link, accentColor);
    palette.setColor(QPalette::Highlight, accentColor);
    palette.setColor(QPalette::HighlightedText, Qt::white);

    palette.setColor(QPalette::Disabled, QPalette::Text, disabledText);
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);
    palette.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);

    app.setPalette(palette);

    app.setStyleSheet(QStringLiteral(
        "QToolTip { color: #e8ecf3; background-color: #20232b; border: 1px solid #3b82f6; padding: 4px; }"
        "QGroupBox { border: 1px solid #323744; border-radius: 6px; margin-top: 10px; padding-top: 8px; font-weight: 600; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: #9aa5b8; }"
        "QTabWidget::pane { border: 1px solid #323744; border-radius: 4px; }"
        "QTabBar::tab { background: #20232b; color: #9aa5b8; padding: 8px 16px; border-top-left-radius: 4px; border-top-right-radius: 4px; margin-right: 2px; }"
        "QTabBar::tab:selected { background: #2b303c; color: #e8ecf3; border-bottom: 2px solid #3b82f6; }"
        "QHeaderView::section { background-color: #252932; color: #c7d0df; padding: 5px 8px; border: none; border-right: 1px solid #323744; border-bottom: 1px solid #323744; font-weight: 600; }"
        "QPushButton { background-color: #2b303c; border: 1px solid #3d4454; border-radius: 4px; padding: 5px 12px; }"
        "QPushButton:hover { background-color: #353b4a; border-color: #4b5569; }"
        "QPushButton:pressed { background-color: #232833; }"
        "QPushButton:disabled { color: #6e7482; background-color: #1f222a; }"
        "QComboBox, QLineEdit { background-color: #20232b; border: 1px solid #3d4454; border-radius: 4px; padding: 4px 8px; }"
        "QComboBox:focus, QLineEdit:focus { border-color: #3b82f6; }"
    ));
}

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/app.ico")));
    QApplication::setApplicationName(QStringLiteral("See-It-All"));
    QApplication::setOrganizationName(QStringLiteral("SeeItAll"));
    QApplication::setApplicationVersion(QStringLiteral("1.0.0"));

    applyDarkFusionTheme(app);

    seeitall::gui::MainWindow window;
    window.show();

    return app.exec();
}

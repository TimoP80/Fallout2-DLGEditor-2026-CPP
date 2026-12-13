#include <QApplication>
#include <QIcon>
#include "main_window.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    // Set application metadata
    app.setApplicationName("Fallout 2 Dialogue Editor");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("Codebuff ModTools");
    app.setWindowIcon(QIcon(":/app/icon.png"));

    // Create and show the main window
    Fallout2::MainWindow mainWindow;
    mainWindow.show();

    return app.exec();
}
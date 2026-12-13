#include <QApplication>
#include <QIcon>

#include "wizard_window.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    app.setApplicationName("VaultScript Plugin Wizard");
    app.setApplicationVersion("1.1.0");
    app.setOrganizationName("Codebuff ModTools");
    app.setWindowIcon(QIcon(":/app/icon.png"));

    WizardWindow window;
    window.show();

    return app.exec();
}

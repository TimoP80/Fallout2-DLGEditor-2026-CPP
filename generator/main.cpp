#include <QApplication>
#include <QIcon>

#include "generator/generator_wizard.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    app.setApplicationName("VaultScript Generator");
    app.setApplicationVersion("1.1.0");
    app.setOrganizationName("Codebuff ModTools");
    app.setWindowIcon(QIcon(":/app/icon.png"));

    Fallout2::GeneratorWizard wizard;
    wizard.show();

    return app.exec();
}

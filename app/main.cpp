#include <QApplication>
#include <QElapsedTimer>
#include <QIcon>
#include <QPixmap>
#include <QScreen>
#include <QSplashScreen>
#include <QThread>

#include "main_window.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    // Set application metadata
    app.setApplicationName("VaultScript");
    app.setApplicationVersion("1.1.0");
    app.setOrganizationName("Codebuff ModTools");
    app.setWindowIcon(QIcon(":/app/icon.png"));

    // Startup image. Shrink it when the screen is smaller than the picture.
    QPixmap splashImage(":/app/splash.png");
    if (!splashImage.isNull()) {
        if (const QScreen* screen = QGuiApplication::primaryScreen()) {
            const QRect area = screen->availableGeometry();
            if (splashImage.width() > area.width() || splashImage.height() > area.height()) {
                splashImage = splashImage.scaled(area.size() * 0.9, Qt::KeepAspectRatio,
                                                 Qt::SmoothTransformation);
            }
        }
    }

    QSplashScreen splash(splashImage);
    splash.show();
    app.processEvents();

    // Create and show the main window
    Fallout2::MainWindow mainWindow;
    mainWindow.show();

    // Keep the image on screen for a moment, so it stays readable on a fast start
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 1500) {
        app.processEvents();
        QThread::msleep(30);
    }
    splash.finish(&mainWindow);

    return app.exec();
}

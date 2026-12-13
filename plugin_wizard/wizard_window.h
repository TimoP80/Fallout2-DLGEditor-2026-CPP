#pragma once

#include <QDialog>

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;

//! \brief Plugin creation tool
/*!
 * Asks for the plugin details, then writes a ready-to-build plugin project:
 * the API header, a C++ source file, a CMake project, a build script and a
 * README.
 */
class WizardWindow : public QDialog
{
    Q_OBJECT

public:
    explicit WizardWindow(QWidget* parent = nullptr);

private slots:
    void onBrowse();
    void onGenerate();
    void onOpenFolder();

private:
    bool writeProject(QString* error, QString* targetFolder);

    QLineEdit* m_nameEdit{nullptr};
    QLineEdit* m_idEdit{nullptr};
    QLineEdit* m_authorEdit{nullptr};
    QLineEdit* m_labelEdit{nullptr};
    QLineEdit* m_outputEdit{nullptr};
    QPlainTextEdit* m_descriptionEdit{nullptr};
    QComboBox* m_categoryCombo{nullptr};
    QLabel* m_resultLabel{nullptr};
    QPushButton* m_openButton{nullptr};

    QString m_lastFolder;
};

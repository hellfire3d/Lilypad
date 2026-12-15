#include "studio.h"
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>

namespace {
class ContentDialog final:public QDialog {
    QFormLayout form{this};
    QProcess importer;
    QLineEdit *archive, *program, *music, *retroMusic, *retroSecond, *zoneMusic, *subZoneMusic, *destination;
    QLabel status;
    QDialogButtonBox buttons;
    QLineEdit* picker(QString title,QString filter) {
        auto field=new QLineEdit;
        field->setMinimumWidth(field->fontMetrics().horizontalAdvance(QString(46,'m')));
        auto browse=new QPushButton("Browse...");
        auto row=new QHBoxLayout;
        row->addWidget(field);
        row->addWidget(browse);
        form.addRow(title,row);
        connect(browse,&QPushButton::clicked,this,[=,this] {
            QString path;
            if (filter.isEmpty()) {
                auto parent=QFileDialog::getExistingDirectory(this,"Choose parent folder",QFileInfo(field->text()).absolutePath());
                if (!parent.isEmpty()) path=QDir(parent).filePath("Frogger");
            } else {
                path=QFileDialog::getOpenFileName(this,title,QFileInfo(archive->text()).absolutePath(),filter);
            }
            if (!path.isEmpty()) field->setText(QDir::toNativeSeparators(path));
        });
        return field;
    }
    void busy(bool active) {
        buttons.setEnabled(!active);
        for (auto widget:findChildren<QLineEdit*>()) widget->setEnabled(!active);
        for (auto widget:findChildren<QPushButton*>()) widget->setEnabled(!active);
    }
    void reject() override {
        if (importer.state()==QProcess::NotRunning) QDialog::reject();
    }
    void start() {
        if (!QFileInfo(archive->text()).isFile() || !QFileInfo(program->text()).isFile()) {
            status.setText("Select both files from the same US PlayStation release.");
            return;
        }
        if (destination->text().isEmpty() || !QDir::isAbsolutePath(destination->text()) || QFileInfo::exists(destination->text())) {
            status.setText("Choose a full path for a new folder. Existing folders are left untouched.");
            return;
        }
        busy(true);
        status.setText("Checking the archive and PlayStation executable...");
        auto root=QCoreApplication::applicationDirPath();
        QStringList args{"-3","-B","-u",root+"/tools/install.py",destination->text(),
                         "--mwd",archive->text(),"--exe",program->text()};
        if (!music->text().isEmpty()) args<<"--music"<<music->text();
        if (!retroMusic->text().isEmpty()) args<<"--retro-music"<<retroMusic->text();
        if (!retroSecond->text().isEmpty()) args<<"--retro-second"<<retroSecond->text();
        if (!zoneMusic->text().isEmpty()) args<<"--zone-music"<<zoneMusic->text();
        if (!subZoneMusic->text().isEmpty()) args<<"--sub-zone-music"<<subZoneMusic->text();
        importer.start("py.exe",args);
    }
public:
    explicit ContentDialog(QWidget* owner):QDialog(owner) {
        setWindowTitle("Install Frogger Content");
        form.addRow(new QLabel("Select the matching US Build 71 files. The executable is read as data only."));
        archive=picker("PSX archive","Frogger archive (*.mwd);;All files (*)");
        program=picker("PSX executable","PlayStation executable (*.exe SLUS_*);;All files (*)");
        music=picker("Music stream 1 (optional)","L_TUNES1.STR (L_TUNES1.STR)");
        retroMusic=picker("Music stream 2 (optional)","L_TUNES2.STR (L_TUNES2.STR)");
        retroSecond=picker("Music stream 3 (optional)","L_TUNES3.STR (L_TUNES3.STR)");
        zoneMusic=picker("Music stream 4 (optional)","L_TUNES4.STR (L_TUNES4.STR)");
        subZoneMusic=picker("Music stream 5 (optional)","L_TUNES5.STR (L_TUNES5.STR)");
        destination=picker("New content folder",{});
        destination->setText(QDir::toNativeSeparators(QStandardPaths::writableLocation(
                              QStandardPaths::DocumentsLocation)+"/Lilypad/Frogger"));
        status.setText("Installs all 34 single-player levels with their models and textures.");
        status.setTextFormat(Qt::PlainText);
        status.setWordWrap(true);
        form.addRow(&status);
        buttons.setStandardButtons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        buttons.button(QDialogButtonBox::Ok)->setText("Install");
        form.addRow(&buttons);
        connect(&buttons,&QDialogButtonBox::accepted,this,&ContentDialog::start);
        connect(&buttons,&QDialogButtonBox::rejected,this,&ContentDialog::reject);
        connect(&importer,&QProcess::readyReadStandardOutput,this,[this] {
            auto message=QString::fromLocal8Bit(importer.readAllStandardOutput()).trimmed();
            if (!message.isEmpty()) status.setText(message.section('\n',-1));
        });
        connect(&importer,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){
            if (e==QProcess::FailedToStart) {
                busy(false);
                status.setText("Cannot start py.exe. Install Python 3 with the Windows launcher.");
            }
        });
        connect(&importer,&QProcess::finished,this,[this](int code,QProcess::ExitStatus exit){
            if (!code && exit==QProcess::NormalExit && QFileInfo::exists(startup())) {
                accept();
                return;
            }
            busy(false);
            auto error=QString::fromLocal8Bit(importer.readAllStandardError()).trimmed().section('\n',-1);
            status.setText(error.isEmpty()?"Import failed. Check that both files match.":error);
        });
    }
    QString startup() const { return QDir(destination->text()).filePath("maps/SUB1.ffs"); }
};
}
void Studio::install() {
    if (!confirmClose()) return;
    ContentDialog dialog(this);
    if (dialog.exec()==QDialog::Accepted) {
        QSettings().setValue("installedStartup",dialog.startup());
        load(dialog.startup());
    }
}

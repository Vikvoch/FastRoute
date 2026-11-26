// Tests for the document-related dialogs (fork A of the dialogs port): FileSelectorControl, DragDropManager,
// FileLoader, ImageManipulator, RefreshDevicesProgressIndicator, CreateNewForm, AddSessionsForm,
// OpenMultipleFilesInGoogleEarthDialog. Dialogs are instantiated and grabbed without exec().
#include "core/ApplicationSettings.h"
#include "core/Document.h"
#include "core/Map.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "core/SessionInfo.h"
#include "core/SessionPerson.h"
#include "core/importers/ImportResult.h"
#include "ui/dialogs/AddSessionsForm.h"
#include "ui/dialogs/CreateNewForm.h"
#include "ui/dialogs/FileLoader.h"
#include "ui/dialogs/ImageManipulator.h"
#include "ui/dialogs/OpenMultipleFilesInGoogleEarthDialog.h"
#include "ui/dialogs/RefreshDevicesProgressIndicator.h"
#include "ui/widgets/DragDropManager.h"
#include "ui/widgets/FileSelectorControl.h"

#if __has_include("core/exporters/KmlMultipleFileExporterProperties.h")
#include "core/exporters/KmlMultipleFileExporterProperties.h"
#define HAVE_KML_PROPS 1
#endif

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPdfWriter>
#include <QPushButton>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QtTest>

using namespace fr;
using namespace fr::ui;

class TestUiDocuments : public QObject {
    Q_OBJECT

private:
    QTemporaryDir tmp_;
    QString grabDir_;
    DocumentPtr document_;

    void saveGrab(QWidget& w, const QString& name) {
        const QPixmap pm = w.grab();
        QVERIFY(!pm.isNull());
        QVERIFY(pm.save(grabDir_ + "/" + name + ".png"));
    }

    QString makePng(int w, int h) {
        QImage img(w, h, QImage::Format_RGB32);
        img.fill(Qt::white);
        QPainter p(&img);
        p.setPen(QPen(Qt::red, 5));
        p.drawEllipse(10, 10, w - 20, h - 20);
        p.end();
        const QString fn = tmp_.filePath(QString("map_%1x%2.png").arg(w).arg(h));
        img.save(fn);
        return fn;
    }

    QString gpxFile() const {
        const QString fn = QString(FR_TESTDATA_DIR) + QString::fromUtf8("/choceň.gpx");
        return QFile::exists(fn) ? fn : QString();
    }

    // Closes message boxes that would otherwise block a test.
    void startMessageBoxCloser() {
        auto* timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, [] {
            if (auto* mb = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                qWarning() << "Closing message box:" << mb->windowTitle() << mb->text();
                mb->reject();
            }
        });
        timer->start(200);
    }

private slots:
    void initTestCase() {
        QVERIFY(tmp_.isValid());
        grabDir_ = qEnvironmentVariable("FR_GRAB_DIR", QDir::tempPath() + "/fastroute_grabs");
        QDir().mkpath(grabDir_);
        startMessageBoxCloser();
    }

    void fileSelectorControl() {
        FileSelectorControl c({"a.qrt", "b.jpg"}, false);
        QSignalSpy spy(&c, &FileSelectorControl::filesChanged);
        QCOMPARE(c.fileNames().size(), size_t(2));
        QVERIFY(!c.allowUrlAdding());
        c.setAllowUrlAdding(true);
        QVERIFY(c.allowUrlAdding());
        c.addFile("c.qrt");
        c.removeFile("a.qrt");
        QCOMPARE(spy.count(), 2);
        QCOMPARE(c.fileNames(), (std::vector<QString>{"b.jpg", "c.qrt"}));
        QCOMPARE(winFormsFilterToQtFilters("Gpx (*.gpx)|*.gpx|Tiff (*.tiff; *.tif)|*.tiff;*.tif"),
                 (QStringList{"Gpx (*.gpx)", "Tiff (*.tiff *.tif)"}));
        c.resize(414, 138);
        saveGrab(c, "FileSelectorControl");
    }

    void dragDropManager() {
        QMimeData data;
        data.setUrls({QUrl::fromLocalFile("C:/x/a.qrt"), QUrl::fromLocalFile("C:/x/b.gpx")});
        DragDropManager m;
        QCOMPARE(m.getDroppedFileNames(&data).size(), size_t(2));
        const auto filtered = m.getDroppedFileNames(&data, std::vector<QString>{".QRT"});
        QCOMPARE(filtered.size(), size_t(1));
        QMimeData text;
        text.setText("http://example.com/map.jpg");
        QCOMPARE(m.getDroppedFileNames(&text), (std::vector<QString>{"http://example.com/map.jpg"}));
    }

    void fileLoader() {
        const QString fn = makePng(20, 10);
        FileLoader loader(fn);
        QSignalSpy loaded(&loader, &FileLoader::loaded);
        loader.load();
        QCOMPARE(loaded.count(), 1);
        FileLoader bad("not a file or url");
        QSignalSpy error(&bad, &FileLoader::error);
        bad.load();
        QCOMPARE(error.count(), 1);
        QVERIFY(FileLoader::isWellFormedAbsoluteUrl("https://example.com/a.jpg"));
        QVERIFY(!FileLoader::isWellFormedAbsoluteUrl("C:\\maps\\a.jpg"));
    }

    void imageManipulator() {
        QImage img(400, 200, QImage::Format_RGB32);
        img.fill(Qt::darkGreen);
        {
            QPainter p(&img);
            p.fillRect(50, 50, 100, 50, Qt::yellow);
        }
        ImageManipulator m(img);
        QCOMPARE(m.imageScale(), 1.0);
        QCOMPARE(m.imageRotationInDegrees(), 0.0);
        QVERIFY(!m.imageCropRectangle().has_value());
        QCOMPARE(m.manipulatedImage().size(), QSize(400, 200));
        m.rotateClockwise();
        QCOMPARE(m.imageRotationInDegrees(), 90.0);
        QCOMPARE(m.transformedImage().size(), QSize(200, 400));
        m.changeScale(0.5);
        QCOMPARE(m.imageScale(), 0.5);
        QCOMPARE(m.transformedImage().size(), QSize(100, 200));
        // Original quirk (kept): ChangeScale resets "edge" crop corners from the unrotated OriginalImage size, so after
        // rotate + scale the crop rectangle is no longer the full image.

        ImageManipulator cropped(img, 1.0, 0.0, QRect(10, 20, 100, 50));
        QCOMPARE(cropped.imageCropRectangle().value(), QRect(10, 20, 100, 50));
        QCOMPARE(cropped.manipulatedImage().size(), QSize(100, 50));
        cropped.resize(700, 450);
        saveGrab(cropped, "ImageManipulator");

        ImageManipulator rotated(img, 1.0, 180.0, std::nullopt);
        QCOMPARE(rotated.imageRotationInDegrees(), 180.0);
        QCOMPARE(rotated.transformedImage().size(), QSize(400, 200));
    }

    void refreshDevicesProgressIndicator() {
        RefreshDevicesProgressIndicator d;
        QCOMPARE(d.statusText(), QString());
        d.refreshProgressChanged("Looking for supported devices... (1/5)", 20);
        QCOMPARE(d.statusText(), QString("Looking for supported devices... (1/5)"));
        QCOMPARE(d.progressValue(), 20);
        saveGrab(d, "RefreshDevicesProgressIndicator");
    }

    void createNewForm() {
        auto settings = std::make_shared<ApplicationSettings>();
        CreateNewForm f(QString(), settings);
        auto p1 = std::make_shared<SessionPerson>();
        p1->setName("Mats");
        p1->setClub("OK Ravinen");
        auto p2 = std::make_shared<SessionPerson>();
        p2->setName("Anna");
        f.setPersons({p1, p2});
        QCOMPARE(f.person(), p1);
        f.setPerson(p2);
        QCOMPARE(f.person(), p2);
        QCOMPARE(f.fileNameProposal(), QString("Untitled.qrt"));
        QVERIFY(f.document() == nullptr);

        const QString png = makePng(300, 200);
        f.setMapImageFileName(png);
        QCOMPARE(f.transformedImage().size(), QSize(300, 200));
        QVERIFY2(f.imageSizeLabelText().contains("300 x 200"), qPrintable(f.imageSizeLabelText()));
        QCOMPARE(f.fileNameProposal(), QString("map_300x200.qrt"));
        QVERIFY(!f.pdfOptionsVisible());

        // PDF map: page and DPI controls.
        const QString pdf = tmp_.filePath("map.pdf");
        {
            QPdfWriter writer(pdf);
            writer.setPageSize(QPageSize(QPageSize::A5));
            writer.setResolution(72);
            QPainter p(&writer);
            p.drawText(100, 100, "Page 1");
            writer.newPage();
            p.drawText(100, 100, "Page 2");
        }
        f.setMapImageFileName(pdf);
        QVERIFY(f.pdfOptionsVisible());
        const QSize size300 = f.transformedImage().size();
        QVERIFY(!size300.isEmpty());
        f.setPdfDpi(72);
        const QSize size72 = f.transformedImage().size();
        QVERIFY2(size72.width() < size300.width(), qPrintable(QString("%1 %2").arg(size72.width()).arg(size300.width())));
        f.setPdfPage(2);
        QCOMPARE(f.pdfPage(), 2);
        f.adjustSize();
        saveGrab(f, "CreateNewForm_pdf");

        f.setMapImageFileName(png);
        QVERIFY(!f.pdfOptionsVisible());
        saveGrab(f, "CreateNewForm");

        // Full import with a real route file.
        const QString gpx = gpxFile();
        if (gpx.isEmpty()) QSKIP("testdata gpx missing");
        f.setRouteFromFile(true);
        f.setRouteFileName(gpx);
        QPushButton* ok = nullptr;
        for (QPushButton* b : f.findChildren<QPushButton*>())
            if (b->text() == "OK") ok = b;
        QVERIFY(ok);
        ok->click();
        QCOMPARE(f.result(), int(QDialog::Accepted));
        QVERIFY(f.map());
        QVERIFY(f.importResult() && f.importResult()->succeeded());
        document_ = f.document();
        QVERIFY(document_);
        QCOMPARE(document_->sessions()->count(), 1);
        QCOMPARE((*document_->sessions())[0]->sessionInfo()->person(), p2);
        QCOMPARE(settings->recentMapImageFileNames().size(), size_t(1));
    }

    void addSessionsForm() {
        if (!document_) QSKIP("no document from createNewForm");
        AddSessionsForm f(document_, std::make_shared<ApplicationSettings>());
        QCOMPARE(f.sessions()->count(), 1);
        QCOMPARE(f.sessionGridRowCount(), 1);
        f.setRouteFromFile(true);
        f.setRouteFileName(gpxFile());
        f.import();
        QCOMPARE(f.sessions()->count(), 2);
        QCOMPARE(f.sessionGridRowCount(), 2);
        QCOMPARE(document_->sessions()->count(), 1);  // the document is not changed by the dialog
        saveGrab(f, "AddSessionsForm");
    }

    void openMultipleFilesInGoogleEarthDialog() {
#ifdef HAVE_KML_PROPS
        auto props = std::make_shared<exporters::KmlMultipleFileExporterProperties>();
        OpenMultipleFilesInGoogleEarthDialog d({}, props);
        QVERIFY(!d.okEnabled());
        d.fileSelector()->addFile("C:/a.qrt");
        QVERIFY(d.okEnabled());
        QCOMPARE(d.fileNames().size(), size_t(1));
        const auto p = d.multipleFileProperties();
        QCOMPARE(p->includeRoutes(), props->includeRoutes());
        QCOMPARE(p->massStart(), props->massStart());
        QCOMPARE(p->replayTimeInterval(), props->replayTimeInterval());
        QCOMPARE(p->hasReplayTails(), props->hasReplayTails());
        saveGrab(d, "OpenMultipleFilesInGoogleEarthDialog");
#else
        QSKIP("core/exporters/KmlMultipleFileExporterProperties.h not available");
#endif
    }
};

QTEST_MAIN(TestUiDocuments)
#include "test_ui_documents.moc"

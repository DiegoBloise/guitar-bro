#include "mainwindow.h"

#include <QApplication>
#include <QFileDialog>
#include <QFileInfo>
#include <QFuture>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QProgressBar>
#include <QStatusBar>
#include <QToolBar>
#include <QtConcurrent/QtConcurrent>

#include "io/scoreio.h"
#include "tabwidget.h"

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("GuitarBro"));
    resize(1100, 760);

    m_tab = new TabWidget(this);
    setCentralWidget(m_tab);

    createActions();

    m_statusLabel = new QLabel(QStringLiteral("Pronto"), this);
    m_progress = new QProgressBar(this);
    m_progress->setVisible(false);
    m_progress->setMaximumWidth(240);
    auto *statusBar = new QStatusBar(this);
    statusBar->addWidget(m_statusLabel, 1);
    statusBar->addPermanentWidget(m_progress);
    setStatusBar(statusBar);

    newScore();
}

void MainWindow::createActions() {
    auto *fileMenu = menuBar()->addMenu(QStringLiteral("&Arquivo"));

    auto *newAct = fileMenu->addAction(QStringLiteral("&Nova partitura"), this,
                                       &MainWindow::newScore, QKeySequence::New);
    newAct->setIcon(QIcon::fromTheme(QStringLiteral("document-new")));
    auto *openAct = fileMenu->addAction(QStringLiteral("&Abrir..."), this,
                                        &MainWindow::openScore, QKeySequence::Open);
    openAct->setIcon(QIcon::fromTheme(QStringLiteral("document-open")));
    auto *saveAct = fileMenu->addAction(QStringLiteral("&Salvar como..."), this,
                                        &MainWindow::saveScore, QKeySequence::SaveAs);
    saveAct->setIcon(QIcon::fromTheme(QStringLiteral("document-save-as")));
    auto *exportAct = fileMenu->addAction(QStringLiteral("&Exportar..."), this,
                                          &MainWindow::exportScore);
    exportAct->setIcon(QIcon::fromTheme(QStringLiteral("document-export")));
    auto *scanAct = fileMenu->addAction(QStringLiteral("&Verificar pasta de tabs..."), this,
                                        &MainWindow::scanFolder);
    scanAct->setIcon(QIcon::fromTheme(QStringLiteral("folder-open")));
    fileMenu->addSeparator();
    fileMenu->addAction(QStringLiteral("&Sair"), qApp, &QApplication::quit,
                        QKeySequence::Quit);

    auto *helpMenu = menuBar()->addMenu(QStringLiteral("&Ajuda"));
    helpMenu->addAction(QStringLiteral("&Sobre o GuitarBro"), this,
                        &MainWindow::showAbout);

    auto *toolBar = addToolBar(QStringLiteral("Principal"));
    toolBar->addAction(newAct);
    toolBar->addAction(openAct);
    toolBar->addAction(saveAct);
    toolBar->addAction(exportAct);
    toolBar->addAction(scanAct);
}

void MainWindow::setStatus(const QString &text) {
    if (m_statusLabel)
        m_statusLabel->setText(text);
}

void MainWindow::newScore() {
    m_score = ScoreIO::demoScore();
    m_currentPath.clear();
    m_tab->setScore(m_score);
    setWindowTitle(QStringLiteral("GuitarBro — nova partitura"));
    setStatus(QStringLiteral("Nova partitura criada"));
}

void MainWindow::openScore() {
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Abrir partitura"), QString(),
        QStringLiteral("Partituras (*.gp *.gpx *.gp3 *.gp4 *.gp5 *.gpf *.xml *.musicxml *.mid);;Todos os arquivos (*)"));
    if (path.isEmpty())
        return;
    loadScore(path);
}

void MainWindow::loadScore(const QString &path) {
    ScoreIO::Result result = ScoreIO::readFile(path);
    if (!result.score.tracks.isEmpty()) {
        m_score = std::move(result.score);
        m_currentPath = path;
        m_tab->setScore(m_score);
        setWindowTitle(QStringLiteral("GuitarBro — %1").arg(m_currentPath));
        setStatus(result.notes.join(QStringLiteral(" · ")));
    } else {
        setStatus(QStringLiteral("Falha ao abrir: %1").arg(result.notes.join(QStringLiteral("; "))));
        QMessageBox::warning(this, QStringLiteral("GuitarBro"),
                             QStringLiteral("Não foi possível ler a partitura:\n%1")
                                 .arg(result.notes.join(QStringLiteral("\n"))));
    }
}

void MainWindow::saveScore() {
    writeScore(QStringLiteral("Partitura GuitarBro (*.json)"), QStringLiteral("json"));
}

void MainWindow::exportScore() {
    writeScore(QStringLiteral("MusicXML (*.musicxml *.xml);;MIDI (*.mid);;Tab ASCII (*.txt);;Todos (*)"),
               QStringLiteral("musicxml"));
}

void MainWindow::writeScore(const QString &filter, const QString &defaultSuffix) {
    QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Salvar partitura"),
                                                m_currentPath, filter);
    if (path.isEmpty())
        return;
    if (QFileInfo(path).suffix().isEmpty())
        path += QStringLiteral(".") + defaultSuffix;
    if (!ScoreIO::writeFile(path, m_score)) {
        QMessageBox::warning(this, QStringLiteral("GuitarBro"),
                             QStringLiteral("Não foi possível salvar o arquivo."));
        return;
    }
    m_currentPath = path;
    setWindowTitle(QStringLiteral("GuitarBro — %1").arg(path));
    setStatus(QStringLiteral("Salvo: %1").arg(path));
}

void MainWindow::scanFolder() {
    const QString folder = QFileDialog::getExistingDirectory(
        this, QStringLiteral("Pasta com tablaturas"), QStringLiteral("/run/media/system/hd_n4/Tablaturas"));
    if (folder.isEmpty())
        return;

    setStatus(QStringLiteral("Procurando arquivos..."));
    m_progress->setVisible(true);
    m_progress->setRange(0, 0);

    auto *watcher = new QFutureWatcher<ScoreIO::BatchResult>(this);
    connect(watcher, &QFutureWatcher<ScoreIO::BatchResult>::progressValueChanged,
            this, &MainWindow::onBatchProgress);
    connect(watcher, &QFutureWatcher<ScoreIO::BatchResult>::finished, this,
            [this, watcher]() {
                const auto r = watcher->future().result();
                onBatchFinished(r.ok, r.failed);
                watcher->deleteLater();
            });

    // Captura `folder` por valor; a varredura roda em thread separada e não toca a UI.
    QFuture<ScoreIO::BatchResult> future = QtConcurrent::run(
        [folder]() { return ScoreIO::scanDirectory(folder); });
    watcher->setFuture(future);
}

void MainWindow::onBatchProgress(int done) {
    m_progress->setValue(done % qMax(1, m_progress->width()));
    setStatus(QStringLiteral("Verificando arquivos... (%1)").arg(done));
}

void MainWindow::onBatchFinished(int ok, int failed) {
    m_progress->setVisible(false);
    setStatus(QStringLiteral("Varredura concluída: %1 compatíveis, %2 com falha").arg(ok).arg(failed));
    QMessageBox::information(this, QStringLiteral("GuitarBro"),
                             QStringLiteral("Varredura concluída.\n%1 arquivos compatíveis.\n%2 falhas.")
                                 .arg(ok).arg(failed));
}

void MainWindow::showAbout() {
    QMessageBox::about(
        this, QStringLiteral("Sobre o GuitarBro"),
        QStringLiteral("<h3>GuitarBro</h3><p>Editor de tablaturas livre, escrito do zero em C++/Qt.</p>"
                       "<p>Compatibilidade é feita por adaptadores plugáveis. Nesta versão já é "
                       "possível abrir e inspecionar arquivos .gpx (GPX 6.0/7.0), MusicXML e MIDI.</p>"));
}

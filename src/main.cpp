#include <QApplication>
#include <QCoreApplication>
#include <QStringList>
#include <cstdio>

#include "io/scoreio.h"
#include "mainwindow.h"

namespace {
void printLine(const QString &text) {
    const QByteArray bytes = text.toUtf8();
    std::fwrite(bytes.constData(), 1, bytes.size(), stdout);
    std::fputc('\n', stdout);
}
} // namespace

int main(int argc, char *argv[]) {
    QStringList args;
    for (int i = 0; i < argc; ++i)
        args << QString::fromLocal8Bit(argv[i]);

    // Modo inspeção: usado nos testes de compatibilidade e no CI.
    if (args.size() >= 4 && args[1] == QStringLiteral("--convert")) {
        QCoreApplication app(argc, argv);
        const ScoreIO::Result r = ScoreIO::readFile(args[2]);
        if (r.score.tracks.isEmpty()) {
            printLine(QStringLiteral("Falha na leitura: %1").arg(r.notes.join(QStringLiteral("; "))));
            return 1;
        }
        if (!ScoreIO::writeFile(args[3], r.score)) {
            printLine(QStringLiteral("Falha na escrita: %1").arg(args[3]));
            return 1;
        }
        printLine(QStringLiteral("convertido: %1 -> %2").arg(args[2], args[3]));
        return 0;
    }

    if (args.size() >= 3 && (args[1] == QStringLiteral("--inspect") ||
                             args[1] == QStringLiteral("--scan"))) {
        QCoreApplication app(argc, argv);
        QCoreApplication::setApplicationName(QStringLiteral("GuitarBro"));

        if (args[1] == QStringLiteral("--inspect")) {
            const ScoreIO::Result r = ScoreIO::readFile(args[2]);
            int noteCount = 0;
            for (const Track &t : r.score.tracks)
                for (const Measure &m : t.measures)
                    for (const Beat &b : m.beats)
                        noteCount += b.notes.size();
            printLine(QStringLiteral("tracks=%1 notes=%2")
                          .arg(r.score.tracks.size()).arg(noteCount));
            for (const QString &note : r.notes)
                printLine(note);
            if (!r.score.tracks.isEmpty())
                printLine(QStringLiteral("title=%1 artist=%2")
                              .arg(r.score.title, r.score.artist));
        } else {
            const ScoreIO::BatchResult r = ScoreIO::scanDirectory(args[2]);
            printLine(QStringLiteral("ok=%1 failed=%2").arg(r.ok).arg(r.failed));
        }
        return 0;
    }

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("GuitarBro"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    MainWindow window;
    window.show();
    return app.exec();
}

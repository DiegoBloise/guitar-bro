#pragma once

#include <QString>
#include <QVector>

// Modelo canônico do GuitarBro. Todos os formatos de entrada/saída são
// adaptadores para este modelo; a UI nunca conversa diretamente com um formato.
namespace gb {

struct Note {
    int string = 0;   // 0 = primeira corda (mais aguda), 5 = sexta corda
    int fret = -1;    // -1 = nota invisível / silêncio
    int velocity = 96;
    bool dead = false;
    bool bend = false;
    bool slide = false;
    bool hammer = false;
    bool vibrato = false;
};

struct Beat {
    QVector<Note> notes;
    double startTime = 0.0;  // em tempos desde o início da partitura
    double duration = 1.0;   // em tempos
    bool rest = false;
};

struct Measure {
    QVector<Beat> beats;
    int number = 1;
    int numerator = 4;
    int denominator = 4;
};

struct Track {
    QString name = QStringLiteral("Guitar");
    QVector<int> tuning;     // MIDI pitch da corda mais aguda para a mais grave
    int strings() const { return qMax(1, tuning.size()); }
    QVector<Measure> measures;
};

struct Score {
    QString title = QStringLiteral("Untitled");
    QString subtitle;
    QString artist;
    QString composer;
    QVector<Track> tracks;
};

} // namespace gb

using Score = gb::Score;
using Track = gb::Track;
using Measure = gb::Measure;
using Beat = gb::Beat;
using Note = gb::Note;

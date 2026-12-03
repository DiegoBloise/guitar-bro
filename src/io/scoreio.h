#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include "model/score.h"

namespace ScoreIO {

struct Result {
    Score score;
    QStringList notes;
};

struct BatchResult {
    int ok = 0;
    int failed = 0;
};

Result readFile(const QString &path);
bool writeFile(const QString &path, const Score &score);
BatchResult scanDirectory(const QString &folder);
Score demoScore();

// Converte uma altura MIDI para a melhor corda/casa na afinação da faixa.
bool fretForPitch(const Track &track, int midiPitch, int &string, int &fret);

} // namespace ScoreIO

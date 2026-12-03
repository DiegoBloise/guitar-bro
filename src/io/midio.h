#pragma once

#include <QByteArray>

#include "scoreio.h"

namespace MidiIO {

ScoreIO::Result read(const QByteArray &data);
QByteArray write(const Score &score);

} // namespace MidiIO

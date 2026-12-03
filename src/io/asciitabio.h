#pragma once

#include <QByteArray>

#include "scoreio.h"

namespace AsciiTabIO {

ScoreIO::Result read(const QString &text);
QByteArray write(const Score &score);

} // namespace AsciiTabIO

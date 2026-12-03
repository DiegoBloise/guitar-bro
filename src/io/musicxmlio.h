#pragma once

#include <QByteArray>

#include "scoreio.h"

namespace MusicXmlIO {

ScoreIO::Result read(const QByteArray &data);
QByteArray write(const Score &score);

} // namespace MusicXmlIO

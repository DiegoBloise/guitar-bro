#pragma once

#include <QByteArray>

#include "scoreio.h"

namespace JsonIO {

ScoreIO::Result read(const QByteArray &data);
QByteArray write(const Score &score);

} // namespace JsonIO

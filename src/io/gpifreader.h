#pragma once

#include <QByteArray>

#include "scoreio.h"

class GpifReader {
public:
    ScoreIO::Result read(const QByteArray &xml) const;
};

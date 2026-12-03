#pragma once

#include "scoreio.h"

class GpxReader {
public:
    ScoreIO::Result read(const QString &path) const;
};

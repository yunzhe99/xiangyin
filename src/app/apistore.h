// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

namespace ApiStore
{
struct Config {
    QString endpoint;
    QString model;
    QString key;
};

// A missing record is a successful load of an empty config. Clear is idempotent.
bool load(Config &out, QString &error);
bool save(const Config &cfg, QString &error);
bool clear(QString &error);
} // namespace ApiStore

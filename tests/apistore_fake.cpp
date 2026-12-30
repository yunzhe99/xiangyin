// SPDX-License-Identifier: GPL-3.0-or-later
// Isolated test binary never accesses Windows credentials.
#include "app/apistore.h"
namespace ApiStore
{
static Config memory;
bool load(Config &out, QString &error)
{
    error.clear();
    out = memory;
    return true;
}
bool save(const Config &cfg, QString &error)
{
    error.clear();
    memory = cfg;
    return true;
}
bool clear(QString &error)
{
    return save({}, error);
}
} // namespace ApiStore

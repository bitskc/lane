#pragma once

#include <QString>

namespace Lane
{

bool autostartEnabled();
void setAutostart(bool enabled);
// One Exec= argument, quoted by the desktop entry rules when it needs to be.
QString desktopExecArgument(const QString &argument);

} // namespace Lane

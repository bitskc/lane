#pragma once

#include <QStringList>

namespace Lane
{

// The links in a command line, lane:// wrappers opened.
QStringList handoffLinks(const QStringList &args);

// For a process that could not hand its command to the running Lane: says so
// and keeps the link on screen. Returns when the user closes it, or at once if
// such a window is already open and took the link. Links are never logged.
void showHandoffNotice(const QStringList &args);

} // namespace Lane

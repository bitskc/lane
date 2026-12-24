#pragma once

#include <QStringList>

namespace Lane
{

// A forwarded argv always includes argv[0]. On macOS, only a secondary
// Finder/Spotlight launch with nothing after argv[0] opens Settings. Commands
// such as --clipboard own the window they open and must retain its focus.
inline bool isBareForwardedInvocation(const QStringList &args)
{
    return args.size() <= 1;
}

// Windows pastes a clicked link into Lane's command line as plain text, so a
// quote in the link can end the argument and add options, such as Qt's
// -platformpluginpath, which loads code. A real click is a link and nothing
// else. `args` leaves out argv[0].
inline bool hasOptionsAfterLink(const QStringList &args)
{
    if (args.isEmpty() || !args.first().startsWith(QLatin1String("http"), Qt::CaseInsensitive)) {
        return false;
    }
    for (const QString &arg : args) {
        if (arg.startsWith(QLatin1Char('-'))) {
            return true;
        }
    }
    return false;
}

} // namespace Lane

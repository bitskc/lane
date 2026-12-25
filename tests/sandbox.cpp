// Compiled into every test (see CMakeLists.txt), so it takes effect before main().

#include <QByteArray>
#include <QtGlobal>

namespace
{

const bool sandboxed = [] {
    if (qEnvironmentVariableIsSet("LANE_TEST_SANDBOX")) {
        return true; // a child of a test: keep the folders its parent chose
    }
    qputenv("LANE_TEST_SANDBOX", "1");
    // Where Linux looks for installed browsers. Tests that fake some set these again.
    qputenv("XDG_DATA_DIRS", "/nonexistent");
    qputenv("XDG_DATA_HOME", "/nonexistent");
    return true;
}();

} // namespace

#include "app/platform/x11_platform/xlib_platform.h"

#include "test_util.h"

namespace {

using gargantua::platform::OutputGeometry;
using gargantua::platform::selectOutputGeometry;

void testSelectsNamedOutput() {
    const std::vector<OutputGeometry> outputs = {
        {"DP-1", -1920, 0, 1920, 1080, false},
        {"HDMI-A-0", 0, 0, 1920, 1080, true},
    };
    OutputGeometry selected;
    std::string error;

    CHECK(selectOutputGeometry(outputs, "DP-1", selected, error));
    CHECK(selected.name == "DP-1");
    CHECK(selected.x == -1920);
    CHECK(selected.width == 1920);
    CHECK(error.empty());
}

void testDefaultsToPrimaryOutput() {
    const std::vector<OutputGeometry> outputs = {
        {"DP-1", -1920, 0, 1920, 1080, false},
        {"HDMI-A-0", 0, 0, 1920, 1080, true},
    };
    OutputGeometry selected;
    std::string error;

    CHECK(selectOutputGeometry(outputs, "", selected, error));
    CHECK(selected.name == "HDMI-A-0");
    CHECK(selected.primary);
}

void testFallsBackToFirstWhenServerHasNoPrimary() {
    const std::vector<OutputGeometry> outputs = {
        {"DP-1", -1920, 0, 1920, 1080, false},
        {"HDMI-A-0", 0, 0, 1920, 1080, false},
    };
    OutputGeometry selected;
    std::string error;

    CHECK(selectOutputGeometry(outputs, "", selected, error));
    CHECK(selected.name == "DP-1");
}

void testRejectsUnknownExplicitOutput() {
    const std::vector<OutputGeometry> outputs = {
        {"HDMI-A-0", 0, 0, 1920, 1080, true},
    };
    OutputGeometry selected;
    std::string error;

    CHECK(!selectOutputGeometry(outputs, "DP-9", selected, error));
    CHECK(!error.empty());
}

void testRejectsEmptyOutputList() {
    OutputGeometry selected;
    std::string error;

    CHECK(!selectOutputGeometry({}, "", selected, error));
    CHECK(!error.empty());
}

}  // namespace

int main() {
    testSelectsNamedOutput();
    testDefaultsToPrimaryOutput();
    testFallsBackToFirstWhenServerHasNoPrimary();
    testRejectsUnknownExplicitOutput();
    testRejectsEmptyOutputList();
    return test::finish("Xlib platform tests");
}

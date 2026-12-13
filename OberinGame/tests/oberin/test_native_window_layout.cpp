#include <array>
#include <cstring>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "NativeWindowLayout.h"
#include "ServerFilesDisplay.h"

namespace
{
using Panels = std::array<NativeWindowFrame, 3>;

Panels defaultPanels()
{
    return {{{526, 32, 238, 105, 32, 6, 6, 6},
             {526, 112, 238, 308, 32, 6, 6, 6},
             {526, 442, 147, 131, 32, 6, 6, 6}}};
}

void checkVisibleStack(const Panels& panels, const NativeWindowWorkArea& area)
{
    for (size_t i = 0; i < panels.size(); ++i)
    {
        const auto& panel = panels[i];
        CHECK(panel.x - panel.left >= area.x);
        CHECK(panel.y - panel.top >= area.y);
        CHECK(panel.x + panel.width + panel.right <= area.x + area.width);
        CHECK(panel.y + panel.height + panel.bottom <= area.y + area.height);
        if (i > 0)
        {
            const auto& previous = panels[i - 1];
            CHECK(panel.y - panel.top >= previous.y + previous.height + previous.bottom + 6);
        }
    }
}

std::vector<unsigned char> preferenceTail;

int readTail(void* value, long size)
{
    if (size < 0 || preferenceTail.size() < static_cast<size_t>(size))
    {
        return -1;
    }
    std::memcpy(value, preferenceTail.data(), static_cast<size_t>(size));
    return 0;
}

int writeTail(void* value, long size)
{
    const auto* bytes = static_cast<unsigned char*>(value);
    preferenceTail.assign(bytes, bytes + size);
    return 0;
}
}

TEST_CASE("Fresh native panels include actual frame heights", "[oberin][native_window_layout][unit]")
{
    auto panels = defaultPanels();
    const NativeWindowFrame main = {6, 32, 512, 536, 32, 6, 6, 6};
    const NativeWindowWorkArea area = {0, 0, 1364, 1024};
    REQUIRE(nwl_PlanDefaultPanelStack(true, &main, &area, panels.data()));
    checkVisibleStack(panels, area);
    CHECK(panels[0].x - panels[0].left >= main.x + main.width + main.right + 6);
    CHECK(panels[1].y == 181);
    CHECK(panels[2].y == 533);
}

TEST_CASE("Native layout respects work areas and differing decorations", "[oberin][native_window_layout][unit]")
{
    auto panels = defaultPanels();
    panels[0].top = 24;
    panels[1].top = 40;
    panels[2].top = 28;
    const NativeWindowFrame main = {-1358, 60, 512, 536, 32, 6, 6, 6};
    const NativeWindowWorkArea area = {-1364, 28, 1364, 720};
    REQUIRE(nwl_PlanDefaultPanelStack(true, &main, &area, panels.data()));
    checkVisibleStack(panels, area);
    CHECK(panels[0].y - panels[0].top == 28);
}

TEST_CASE("Native layout can place the stack left of a right-hand main window", "[oberin][native_window_layout][unit]")
{
    auto panels = defaultPanels();
    const NativeWindowFrame main = {850, 32, 512, 536, 32, 6, 6, 6};
    const NativeWindowWorkArea area = {0, 0, 1364, 768};
    REQUIRE(nwl_PlanDefaultPanelStack(true, &main, &area, panels.data()));
    checkVisibleStack(panels, area);
    CHECK(panels[0].x + panels[0].width + panels[0].right < main.x - main.left);
}

TEST_CASE("Saved positions and displays without space are left unchanged", "[oberin][native_window_layout][unit]")
{
    auto panels = defaultPanels();
    const auto before = panels;
    const NativeWindowFrame main = {6, 32, 512, 536, 32, 6, 6, 6};
    NativeWindowWorkArea area = {0, 0, 1364, 1024};
    CHECK_FALSE(nwl_PlanDefaultPanelStack(false, &main, &area, panels.data()));
    CHECK(std::memcmp(panels.data(), before.data(), sizeof(panels)) == 0);
    area.height = 600;
    CHECK_FALSE(nwl_PlanDefaultPanelStack(true, &main, &area, panels.data()));
    CHECK(std::memcmp(panels.data(), before.data(), sizeof(panels)) == 0);
    area.height = 1024;
    area.width = 600;
    CHECK_FALSE(nwl_PlanDefaultPanelStack(true, &main, &area, panels.data()));
    CHECK(std::memcmp(panels.data(), before.data(), sizeof(panels)) == 0);
}

TEST_CASE("Optional layout preference preserves old files and pending first login", "[oberin][native_window_layout][unit]")
{
    preferenceTail.clear(); // An older file ends before the new optional field.
    CHECK_FALSE(nwl_ReadPendingDefaultLayout(readTail));
    preferenceTail.assign(2, 1); // A truncated field is not permission to move windows.
    CHECK_FALSE(nwl_ReadPendingDefaultLayout(readTail));
    REQUIRE(nwl_WritePendingDefaultLayout(writeTail, true) == 0);
    CHECK(nwl_ReadPendingDefaultLayout(readTail)); // Restart on the login screen.
    REQUIRE(nwl_WritePendingDefaultLayout(writeTail, nwl_ReadPendingDefaultLayout(readTail)) == 0);
    CHECK(nwl_ReadPendingDefaultLayout(readTail)); // Another preferences write.
    REQUIRE(nwl_WritePendingDefaultLayout(writeTail, false) == 0);
    CHECK_FALSE(nwl_ReadPendingDefaultLayout(readTail)); // First layout completed.
}

TEST_CASE("Server folder URLs preserve exact filenames on each platform", "[oberin][server_files][unit]")
{
    using namespace oberin_server_files;
    CHECK(file_url("/Users/test/Local World/#one?100%", false) ==
          "file:///Users/test/Local%20World/%23one%3F100%25");
    CHECK(file_url("/tmp/caf\xC3\xA9", false) == "file:///tmp/caf%C3%A9");
    CHECK(file_url("/tmp/a\\b", false) == "file:///tmp/a%5Cb");
    CHECK(file_url("C:\\Users\\tester\\Local World\\", true) ==
          "file:///C:/Users/tester/Local%20World");
    CHECK(file_url("\\\\server\\share\\Oberin & Friends", true) ==
          "file://server/share/Oberin%20%26%20Friends");
    CHECK(file_url("C:relative", true).empty());
    CHECK(file_url("relative/path", false).empty());
    CHECK(file_url("", false).empty());
    CHECK(file_url("/root-relative", true).empty());
}

TEST_CASE("Server folder display abbreviates only the actual home directory", "[oberin][server_files][unit]")
{
    using namespace oberin_server_files;
    CHECK(display_path("/Users/test/Library/Application Support/Oberin/Server/", "/Users/test", false) ==
          "~/Library/Application Support/Oberin/Server");
    CHECK(display_path("/Users/tester/World", "/Users/test", false) == "/Users/tester/World");
    CHECK(display_path("/srv/world", nullptr, false) == "/srv/world");
    CHECK(display_path("C:\\Users\\tester\\World", "C:\\Users\\tester\\", true) == "~/World");
}

TEST_CASE("Server folder display wraps and preserves Unicode boundaries and tail", "[oberin][server_files][unit]")
{
    using namespace oberin_server_files;
    auto measure = [](const std::string& s) {
        int length = 0;
        for (size_t i = 0; i < s.size(); i = next_character(s, i)) ++length;
        return length;
    };
    const std::string path = "/Users/test/Library/Local World";
    const auto full = path_lines(path, 12, 10, measure);
    std::string joined;
    for (const auto& line : full)
    {
        CHECK(measure(line) <= 12);
        joined += line;
    }
    CHECK(joined == path);
    const auto shortPath = path_lines(path, 12, 2, measure);
    REQUIRE(shortPath.size() == 2);
    CHECK(shortPath.back() == "...cal World");
    const auto unicode = path_lines("/\xC3\xA9\xC3\xA9\xC3\xA9/World", 3, 10, measure);
    joined.clear();
    for (const auto& line : unicode)
    {
        CHECK(measure(line) <= 3);
        joined += line;
    }
    CHECK(joined == "/\xC3\xA9\xC3\xA9\xC3\xA9/World");
    const auto deep = path_lines(std::string(1024, 'a') + "/Local World", 12, 2, [](const std::string& text) {
        REQUIRE(text.size() < 255);
        return static_cast<int>(text.size());
    });
    REQUIRE(deep.size() == 2);
    CHECK(deep.back() == "...cal World");
    CHECK(path_lines(path, 2, 1, measure).empty());
    CHECK(path_lines(path, 12, 0, measure).empty());
}

#include "SidebarKeyboard.h"
#include <cassert>

int main()
{
    using ditto::ui::MoveSidebarSelection;
    assert(MoveSidebarSelection(0, 0x28, 6) == 1);
    assert(MoveSidebarSelection(5, 0x28, 6) == 0);
    assert(MoveSidebarSelection(0, 0x26, 6) == 5);
    assert(MoveSidebarSelection(5, 0x26, 6) == 4);
    assert(MoveSidebarSelection(0, 0x27, 6) == 1);
    assert(MoveSidebarSelection(0, 0x25, 6) == 5);
    assert(MoveSidebarSelection(2, 0x24, 6) == 0);
    assert(MoveSidebarSelection(2, 0x23, 6) == 5);
    assert(MoveSidebarSelection(2, 0x20, 6) == 2);
    assert(MoveSidebarSelection(2, 0x0D, 6) == 2);
    assert(MoveSidebarSelection(-1, 0x28, 6) == 0);
    assert(MoveSidebarSelection(6, 0x26, 6) == 5);
    assert(MoveSidebarSelection(0, 0x28, 0) == -1);
    assert(MoveSidebarSelection(2, 0x09, 6) == -1);
    assert(MoveSidebarSelection(-1, 'A', 6) == -1);
    assert(MoveSidebarSelection(-1, 0x23, 6) == 5);
    assert(MoveSidebarSelection(2, 0x0D, 6, true) == -1);
    assert(MoveSidebarSelection(2, 0x24, 6, true) == -1);
}

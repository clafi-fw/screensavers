#include "Screens.h"

namespace ClaFiScreensavers
{
    const Screen* playbackScreen(const Screens& screens, std::wstring_view selected)
    {
        const auto it = selected.empty() ? std::ranges::find(screens, true, &Screen::primary)
                                         : std::ranges::find(screens, selected, &Screen::id);
        return it == screens.end() ? nullptr : &*it;
    }
}

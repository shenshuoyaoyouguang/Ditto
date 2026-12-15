#pragma once

#include <cstddef>
#include <cstdint>

namespace ditto
{
namespace theme
{

struct ThemeRefreshPolicy
{
	static bool ReloadOnClose(bool changed, bool previewed)
	{
		return changed || previewed;
	}

	static bool NeedsBrushRefresh(bool hasBrushes,
		std::uint32_t oldSurfaceBase,
		std::uint32_t oldSurfaceElevated,
		std::uint32_t newSurfaceBase,
		std::uint32_t newSurfaceElevated)
	{
		return !hasBrushes ||
			oldSurfaceBase != newSurfaceBase ||
			oldSurfaceElevated != newSurfaceElevated;
	}

	template <typename GetPage, typename IsFluentPage, typename RefreshPage>
	static void ForEachFluentPage(std::size_t pageCount, GetPage getPage,
		IsFluentPage isFluentPage, RefreshPage refreshPage)
	{
		for (std::size_t i = 0; i < pageCount; ++i)
		{
			auto* page = getPage(i);
			if (page != nullptr && isFluentPage(page))
				refreshPage(page);
		}
	}
};

} // namespace theme
} // namespace ditto

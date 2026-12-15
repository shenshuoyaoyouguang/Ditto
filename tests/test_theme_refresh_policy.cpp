#include "ThemeRefreshPolicy.h"

#include <cassert>
#include <cstdint>

using ditto::theme::ThemeRefreshPolicy;

int main()
{
	const std::uint32_t base = 0x00112233u;
	const std::uint32_t elevated = 0x00445566u;

	assert(ThemeRefreshPolicy::NeedsBrushRefresh(false, base, elevated, base, elevated));
	assert(!ThemeRefreshPolicy::NeedsBrushRefresh(true, base, elevated, base, elevated));
	assert(ThemeRefreshPolicy::NeedsBrushRefresh(true, base, elevated, 0x00778899u, elevated));
	assert(ThemeRefreshPolicy::NeedsBrushRefresh(true, base, elevated, base, 0x00AABBCCu));

	struct Page { bool created; int refreshCount; };
	Page pages[] = { { true, 0 }, { true, 0 }, { false, 0 } };
	ThemeRefreshPolicy::ForEachFluentPage(4,
		[&](std::size_t index) { return index == 3 ? nullptr : &pages[index]; },
		[](Page* page) { return page->created; },
		[](Page* page) { ++page->refreshCount; });
	assert(pages[0].refreshCount == 1);
	assert(pages[1].refreshCount == 1);
	assert(pages[2].refreshCount == 0);
	assert(ThemeRefreshPolicy::ReloadOnClose(false, true));
	assert(ThemeRefreshPolicy::ReloadOnClose(true, false));
	assert(!ThemeRefreshPolicy::ReloadOnClose(false, false));

	return 0;
}

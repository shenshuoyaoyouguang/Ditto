#include "../src/FontCachePolicy.h"

#include <cassert>

int main()
{
	// 控件只持有借用的句柄，另一扇窗口请求不同字体时不能替换原对象。
	struct FontSet { int bodyHeight = 0; };
	ditto::fonts::FontCache<FontSet> cache;
	auto& first = cache.Get(96, L"Segoe UI");
	first.bodyHeight = 14;
	auto& second = cache.Get(144, L"Segoe UI");
	second.bodyHeight = 21;
	assert(&first != &second);
	assert(&cache.Get(96, L"Arial") != &first);
	assert(&cache.Get(96, L"Segoe UI") == &first);
	assert(cache.Get(0, L"Segoe UI").bodyHeight == 14);
	assert(cache.Get(144, L"Segoe UI").bodyHeight == 21);

	using ditto::fonts::ResolveFontSlot;
	assert(ResolveFontSlot(Font_Caption, true, true) == Font_Caption);
	assert(ResolveFontSlot(Font_Caption, true, false) == Font_Body);
	assert(ResolveFontSlot(Font_BodyStrong, true, false) == Font_Body);
	assert(ResolveFontSlot(Font_Body, true, true) == Font_Body);
	assert(ResolveFontSlot(Font_Body, true, false) == -1);
	assert(ResolveFontSlot(Font_Body, false, false) == -1);
	assert(ResolveFontSlot(Font_Caption, false, true) == -1);
	return 0;
}

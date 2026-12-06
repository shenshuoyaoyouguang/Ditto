#include "../src/PasteUpdateDecision.h"

#include <cstdio>

static int g_failures = 0;

#define CHECK_TRUE(condition) do { \
	if (!(condition)) { \
		++g_failures; \
		std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #condition); \
	} \
} while (0)

static void TestIndependentPasteSettings()
{
	struct SettingsCase
	{
		bool normalPaste;
		bool copySelection;
		bool expectedNormal;
		bool expectedCopy;
	};
	const SettingsCase cases[] = {
		{ false, false, false, false },
		{ false, true, false, true },
		{ true, false, true, false },
		{ true, true, true, true }
	};

	for (const SettingsCase& settings : cases)
	{
		const auto normal = SnapshotPasteUpdateDecision(settings.normalPaste, true, true, false);
		const auto copy = SnapshotPasteUpdateDecision(settings.copySelection, true, true, true);
		CHECK_TRUE(normal.updateClipOrder == settings.expectedNormal);
		CHECK_TRUE(copy.updateClipOrder == settings.expectedCopy);
		CHECK_TRUE(!normal.pastedFromGroup);
		CHECK_TRUE(copy.pastedFromGroup);

		const auto specialNormal = SnapshotPasteUpdateDecision(settings.normalPaste, false, true, false);
		const auto specialCopy = SnapshotPasteUpdateDecision(settings.copySelection, false, true, true);
		CHECK_TRUE(!specialNormal.updateClipOrder);
		CHECK_TRUE(!specialCopy.updateClipOrder);
	}
}

static void TestSettingsChangedAfterSnapshot()
{
	bool normalPaste = true;
	bool copySelection = false;
	bool refreshView = true;
	bool fromGroup = true;
	const auto normal = SnapshotPasteUpdateDecision(normalPaste, true, refreshView, fromGroup);
	const auto copy = SnapshotPasteUpdateDecision(copySelection, true, !refreshView, !fromGroup);

	normalPaste = false;
	copySelection = true;
	refreshView = false;
	fromGroup = false;

	CHECK_TRUE(normal.updateClipOrder);
	CHECK_TRUE(normal.refreshViewAfterPasting);
	CHECK_TRUE(normal.pastedFromGroup);
	CHECK_TRUE(!copy.updateClipOrder);
	CHECK_TRUE(!copy.refreshViewAfterPasting);
	CHECK_TRUE(!copy.pastedFromGroup);

	const auto nextNormal = SnapshotPasteUpdateDecision(normalPaste, true, refreshView, fromGroup);
	const auto nextCopy = SnapshotPasteUpdateDecision(copySelection, true, !refreshView, !fromGroup);
	CHECK_TRUE(!nextNormal.updateClipOrder);
	CHECK_TRUE(!nextNormal.refreshViewAfterPasting);
	CHECK_TRUE(!nextNormal.pastedFromGroup);
	CHECK_TRUE(nextCopy.updateClipOrder);
	CHECK_TRUE(nextCopy.refreshViewAfterPasting);
	CHECK_TRUE(nextCopy.pastedFromGroup);
}

int main()
{
	TestIndependentPasteSettings();
	TestSettingsChangedAfterSnapshot();
	std::printf("Paste update decision: %d failure(s)\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}

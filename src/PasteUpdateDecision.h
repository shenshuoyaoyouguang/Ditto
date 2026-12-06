#pragma once

struct PasteUpdateDecision
{
	bool updateClipOrder;
	bool refreshViewAfterPasting;
	bool pastedFromGroup;
};

inline PasteUpdateDecision SnapshotPasteUpdateDecision(bool updateClipOrderOnPaste,
	bool updateClipOrder, bool refreshViewAfterPasting, bool pastedFromGroup)
{
	return { updateClipOrderOnPaste && updateClipOrder, refreshViewAfterPasting,
		pastedFromGroup };
}

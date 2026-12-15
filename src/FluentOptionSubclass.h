#pragma once

#include <windows.h>
#include "FluentOptionKind.h"

struct FluentControlState
{
	HWND hwnd;
	FluentOptionKind::Kind kind;
	bool bHover;
	bool bPressed;
	bool bEnabled;
	bool bDirtyWidth;
};

namespace FluentOptionPaint
{
	LRESULT Paint(HWND hwnd, const FluentControlState& state);
	void PaintComboItem(const DRAWITEMSTRUCT* item);
	void UpdateComboDropWidth(HWND hwnd);
}

namespace FluentOptionSubclass
{
	// 在所属 UI 线程初始化后安装，可重复调用。父窗口 OnDestroy 中移除。
	void Install(HWND parent);
	void Remove(HWND parent);
	void RefreshControls(HWND parent, COLORREF background, COLORREF text,
		COLORREF treeBackground, COLORREF treeText, int rowHeight);
	// 仅处理已安装的 CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS。
	// 父窗口转发 WM_DRAWITEM，返回 false 时继续原有处理。
	bool DrawItem(const DRAWITEMSTRUCT* drawItem);
}

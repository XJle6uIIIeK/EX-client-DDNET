#pragma once
#include <game/client/ui.h>

class IEditorAction;
class CEditor;
class CEditorMap;
class CLocalServer;
namespace EditorStudio
{
	void Toolbar(CEditor &Editor, CUIRect &Bar);
	CUIRect Layout(CEditor &Editor, CUIRect &Canvas);
	void Panel(CEditor &Editor, CUIRect View);
	bool HitNote(CEditor &Editor, const CUIRect &View);
	void Update(CEditor &Editor, CLocalServer &Server);
	void Render(CEditor &Editor, const CUIRect &View);
	void Select(CEditor &Editor, CUIRect Area);
	bool CanApply(CEditor &Editor, const IEditorAction *pAction);
	bool Locked(CEditor &Editor, CUIRect Area);
	void Forget(CEditorMap *pMap);
	void ResetRoom(CEditorMap *pMap);
	void Saved(CEditor &Editor, const char *pPath, bool Success);
}

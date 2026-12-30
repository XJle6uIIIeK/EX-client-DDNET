#include "editor_history.h"

#include "editor.h"
#include "editor_actions.h"
#include "studio.h"

#include <engine/shared/config.h>
#include <base/time.h>
#include <base/str.h>

void CEditorHistory::RecordAction(const std::shared_ptr<IEditorAction> &pAction)
{
	RecordAction(pAction, nullptr);
}

void CEditorHistory::Execute(const std::shared_ptr<IEditorAction> &pAction, const char *pDisplay)
{
	if(pAction->TryRedo())
		RecordAction(pAction, pDisplay);
}

void CEditorHistory::RecordAction(const std::shared_ptr<IEditorAction> &pAction, const char *pDisplay)
{
	if(m_IsBulk)
	{
		m_vpBulkActions.push_back(pAction);
		return;
	}

	m_vpRedoActions.clear();

	while((int)m_vpUndoActions.size() >= g_Config.m_ClEditorMaxHistory)
	{
		m_vpUndoActions.pop_front();
	}

	if(pDisplay == nullptr)
		m_vpUndoActions.emplace_back(pAction);
	else
		m_vpUndoActions.emplace_back(std::make_shared<CEditorActionBulk>(Map(), std::vector<std::shared_ptr<IEditorAction>>{pAction}, pDisplay));
	auto &Record = *m_vpUndoActions.back();
	str_timestamp_format(Record.m_aTime, sizeof(Record.m_aTime), "%H:%M:%S");
	str_copy(Record.m_aAuthor, g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : "Player");
}

bool CEditorHistory::Redo()
{
	if(m_vpRedoActions.empty())
		return false;
	const auto pLastAction = m_vpRedoActions.back();
	if(!EditorStudio::CanApply(*Editor(), pLastAction.get()) || !pLastAction->TryRedo())
		return false;
	m_vpUndoActions.emplace_back(pLastAction);
	m_vpRedoActions.pop_back();
	return true;
}

bool CEditorHistory::Undo()
{
	if(m_vpUndoActions.empty())
		return false;

	auto pLastAction = m_vpUndoActions.back();
	if(!EditorStudio::CanApply(*Editor(), pLastAction.get()))
		return false;
	m_vpUndoActions.pop_back();

	pLastAction->Undo();

	m_vpRedoActions.emplace_back(pLastAction);
	return true;
}

void CEditorHistory::BeginBulk()
{
	m_IsBulk = true;
	m_vpBulkActions.clear();
}

void CEditorHistory::EndBulk(const char *pDisplay)
{
	if(!m_IsBulk)
		return;
	m_IsBulk = false;

	// Record bulk action
	if(!m_vpBulkActions.empty())
		RecordAction(std::make_shared<CEditorActionBulk>(Map(), m_vpBulkActions, pDisplay, true));

	m_vpBulkActions.clear();
}

void CEditorHistory::EndBulk(int DisplayToUse)
{
	EndBulk((DisplayToUse < 0 || DisplayToUse >= (int)m_vpBulkActions.size()) ? nullptr : m_vpBulkActions[DisplayToUse]->DisplayText());
}

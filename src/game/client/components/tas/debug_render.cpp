#include "debug_render.h"

#include "tasnet.h"

#include <game/client/gameclient.h>

#include <engine/graphics.h>
#include <engine/textrender.h>

#include <base/color.h>
#include <base/system.h>

namespace tas
{

CDebugRender::CDebugRender()
	: m_pTasNet(nullptr)
	, m_pGameClient(nullptr)
	, m_pGraphics(nullptr)
	, m_pTextRender(nullptr)
	, m_DebugLevel(1)
{
	// Инициализация цветов
	m_Colors.m_PathSafe = ColorRGBA(0.2f, 1.0f, 0.35f, 1.0f);
	m_Colors.m_PathHazard = ColorRGBA(1.0f, 1.0f, 0.0f, 1.0f);
	m_Colors.m_PathDeath = ColorRGBA(1.0f, 0.2f, 0.2f, 1.0f);
	m_Colors.m_PathFreeze = ColorRGBA(0.2f, 0.5f, 1.0f, 1.0f);
	m_Colors.m_PathHook = ColorRGBA(1.0f, 0.65f, 0.0f, 1.0f);
	m_Colors.m_PathAirborne = ColorRGBA(0.0f, 0.5f, 1.0f, 1.0f);
	m_Colors.m_PathExecution = ColorRGBA(0.25f, 1.0f, 0.35f, 1.0f);
	m_Colors.m_DebugPath = ColorRGBA(0.3f, 0.3f, 1.0f, 0.5f);
	m_Colors.m_BufferedMacro = ColorRGBA(0.7f, 1.0f, 0.7f, 0.35f);
	m_Colors.m_BufferedMacroHook = ColorRGBA(1.0f, 0.7f, 0.2f, 0.25f);
	m_Colors.m_GoalMarker = ColorRGBA(1.0f, 0.0f, 0.0f, 0.8f);
	m_Colors.m_GoalCross = ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f);
	m_Colors.m_StartMarker = ColorRGBA(0.0f, 1.0f, 0.0f, 0.8f);
	m_Colors.m_ExecutionMarker = ColorRGBA(0.0f, 1.0f, 0.0f, 0.8f);
	m_Colors.m_HudBackground = ColorRGBA(0.0f, 0.0f, 0.0f, 0.55f);
	m_Colors.m_HudText = ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f);
	m_Colors.m_HudWarning = ColorRGBA(1.0f, 1.0f, 0.0f, 1.0f);
	m_Colors.m_HudError = ColorRGBA(1.0f, 0.25f, 0.25f, 1.0f);
	m_Colors.m_PredictedState = ColorRGBA(0.25f, 1.0f, 0.35f, 0.55f);
	m_Colors.m_PredictedStateHook = ColorRGBA(1.0f, 0.65f, 0.0f, 0.55f);
}

CDebugRender::~CDebugRender()
{
	m_pTasNet = nullptr;
	m_pGameClient = nullptr;
	m_pGraphics = nullptr;
	m_pTextRender = nullptr;
}

void CDebugRender::Init(CTasNet *pTasNet, CGameClient *pGameClient, IGraphics *pGraphics, ITextRender *pTextRender)
{
	m_pTasNet = pTasNet;
	m_pGameClient = pGameClient;
	m_pGraphics = pGraphics;
	m_pTextRender = pTextRender;
}

bool CDebugRender::GetSegmentColor(const CState &State, float &OutR, float &OutG, float &OutB) const
{
	if(!State.m_Alive)
	{
		OutR = m_Colors.m_PathDeath.r;
		OutG = m_Colors.m_PathDeath.g;
		OutB = m_Colors.m_PathDeath.b;
		return true;
	}

	if(State.m_IsInFreeze || State.m_DeepFrozen || State.m_LiveFrozen)
	{
		OutR = m_Colors.m_PathFreeze.r;
		OutG = m_Colors.m_PathFreeze.g;
		OutB = m_Colors.m_PathFreeze.b;
		return true;
	}

	if(State.m_HookState == HOOK_FLYING || State.m_HookState == HOOK_GRABBED)
	{
		OutR = m_Colors.m_PathHook.r;
		OutG = m_Colors.m_PathHook.g;
		OutB = m_Colors.m_PathHook.b;
		return false;
	}

	if(!State.m_Grounded)
	{
		OutR = m_Colors.m_PathAirborne.r;
		OutG = m_Colors.m_PathAirborne.g;
		OutB = m_Colors.m_PathAirborne.b;
		return false;
	}

	OutR = m_Colors.m_PathSafe.r;
	OutG = m_Colors.m_PathSafe.g;
	OutB = m_Colors.m_PathSafe.b;
	return false;
}

void CDebugRender::DrawRect(float X, float Y, float W, float H, const ColorRGBA &Color) const
{
	m_pGraphics->SetColor(Color);
	IGraphics::CQuadItem Quad(X, Y, W, H);
	m_pGraphics->QuadsDrawTL(&Quad, 1);
}

void CDebugRender::DrawMarker(vec2 Pos, float Size, const ColorRGBA &Color) const
{
	m_pGraphics->TextureClear();
	m_pGraphics->SetColor(Color);

	// Квадрат-маркер
	IGraphics::CQuadItem Quad(Pos.x - Size / 2.0f, Pos.y - Size / 2.0f, Size, Size);
	m_pGraphics->QuadsDrawTL(&Quad, 1);

	// Перекрестие
	m_pGraphics->LinesBegin();
	m_pGraphics->SetColor(ColorRGBA(Color.r, Color.g, Color.b, Color.a * 1.2f));
	IGraphics::CLineItem Lines[2] = {
		IGraphics::CLineItem(Pos.x - Size, Pos.y, Pos.x + Size, Pos.y),
		IGraphics::CLineItem(Pos.x, Pos.y - Size, Pos.x, Pos.y + Size)};
	m_pGraphics->LinesDraw(Lines, 2);
	m_pGraphics->LinesEnd();
}

void CDebugRender::DrawProgressBar(float X, float Y, float W, float H, float Progress, const ColorRGBA &Color) const
{
	// Ограничиваем прогресс
	Progress = std::clamp(Progress, 0.0f, 1.0f);

	// Фон
	DrawRect(X, Y, W, H, ColorRGBA(0.2f, 0.2f, 0.2f, 0.7f));

	// Заполнение
	if(Progress > 0.0f)
	{
		float FillW = W * Progress;
		DrawRect(X, Y, FillW, H, Color);
	}

	// Рамка
	m_pGraphics->LinesBegin();
	m_pGraphics->SetColor(ColorRGBA(0.6f, 0.6f, 0.6f, 0.8f));
	IGraphics::CLineItem BorderLines[5] = {
		IGraphics::CLineItem(X, Y, X + W, Y),
		IGraphics::CLineItem(X + W, Y, X + W, Y + H),
		IGraphics::CLineItem(X + W, Y + H, X, Y + H),
		IGraphics::CLineItem(X, Y + H, X, Y),
		IGraphics::CLineItem(X + W * Progress, Y, X + W * Progress, Y + H)};
	m_pGraphics->LinesDraw(BorderLines, 5);
	m_pGraphics->LinesEnd();
}

// ============================================================================
// RenderPath — полная отрисовка предсказанного пути
// ============================================================================

void CDebugRender::RenderPath()
{
	if(!m_pTasNet || !m_pGameClient || !m_pGraphics)
		return;

	// Получаем данные из TAS компонента
	vec2 GoalPos(-1.0f, -1.0f);
	bool DrawGoal = false;

	if(m_pTasNet->HasTarget())
	{
		GoalPos = m_pGameClient->m_LocalCharacterPos;
		// Если есть конкретная цель, используем её
		if(m_pTasNet->GetTargetPos().x >= 0.0f && m_pTasNet->GetTargetPos().y >= 0.0f)
		{
			GoalPos = m_pTasNet->GetTargetPos();
			DrawGoal = true;
		}
	}

	const std::vector<CState> &vPredictedStates = m_pTasNet->GetPredictedStates();
	const std::vector<vec2> &vDebugPath = m_pTasNet->GetDebugPath();
	int ExecuteTick = m_pTasNet->GetExecuteTick();

	// Если ничего нет для отрисовки — выходим
	if(vPredictedStates.empty() && vDebugPath.empty() && !DrawGoal)
		return;

	// Настраиваем камеру для рендеринга в мировых координатах
	vec2 ScreenCenter = m_pGameClient->m_Camera.m_Center;
	float Zoom = m_pGameClient->m_Camera.m_Zoom;
	float ScreenWidth = m_pGraphics->ScreenWidth() / Zoom;
	float ScreenHeight = m_pGraphics->ScreenHeight() / Zoom;

	m_pGraphics->MapScreen(
		ScreenCenter.x - ScreenWidth / 2.0f,
		ScreenCenter.y - ScreenHeight / 2.0f,
		ScreenCenter.x + ScreenWidth / 2.0f,
		ScreenCenter.y + ScreenHeight / 2.0f);

	// ---- Линейная отрисовка ----

	m_pGraphics->TextureClear();
	m_pGraphics->LinesBegin();

	// Отладочный путь A* (debug >= 1)
	if(!vDebugPath.empty() && m_DebugLevel >= 1)
	{
		m_pGraphics->SetColor(m_Colors.m_DebugPath);
		for(size_t i = 1; i < vDebugPath.size(); i++)
		{
			IGraphics::CLineItem Line(
				vDebugPath[i - 1].x, vDebugPath[i - 1].y,
				vDebugPath[i].x, vDebugPath[i].y);
			m_pGraphics->LinesDraw(&Line, 1);
		}
	}

	// Предсказанные состояния — цветные сегменты пути
	if(!vPredictedStates.empty())
	{
		// Определяем начальный индекс: при выполнении начинаем с текущего тика
		size_t StartIdx = (m_pTasNet->GetState() == CTasNet::TAS_STATE_EXECUTING)
			                  ? (size_t)std::min(ExecuteTick, (int)vPredictedStates.size())
			                  : 0;

		size_t TotalRemaining = std::max((size_t)1, vPredictedStates.size() - StartIdx);

		for(size_t i = StartIdx + 1; i < vPredictedStates.size(); i++)
		{
			vec2 From = vPredictedStates[i - 1].m_Pos;
			vec2 To = vPredictedStates[i].m_Pos;

			// Затухание к концу пути
			float Progress = (float)(i - StartIdx) / (float)TotalRemaining;
			float Alpha = 1.0f - Progress * 0.5f;

			// Цвет на основе состояния
			float R, G, B;
			bool IsHazard = GetSegmentColor(vPredictedStates[i], R, G, B);

			// Для hazardous секций снижаем яркость
			if(IsHazard)
			{
				R *= 0.8f;
				G *= 0.8f;
				B *= 0.8f;
			}

			m_pGraphics->SetColor(R, G, B, Alpha);
			IGraphics::CLineItem Line(From.x, From.y, To.x, To.y);
			m_pGraphics->LinesDraw(&Line, 1);
		}

		// Отрисовка hook-линий
		for(size_t i = StartIdx; i < vPredictedStates.size(); i++)
		{
			const CState &State = vPredictedStates[i];
			if(State.m_HookState == HOOK_FLYING || State.m_HookState == HOOK_GRABBED)
			{
				float Progress = (float)(i - StartIdx) / (float)TotalRemaining;
				float Alpha = (1.0f - Progress * 0.4f) * 0.6f;
				m_pGraphics->SetColor(1.0f, 0.5f, 0.0f, Alpha);
				IGraphics::CLineItem Line(State.m_Pos.x, State.m_Pos.y, State.m_HookPos.x, State.m_HookPos.y);
				m_pGraphics->LinesDraw(&Line, 1);
			}
		}
	}

	m_pGraphics->LinesEnd();

	// ---- Квадратная отрисовка ----

	m_pGraphics->QuadsBegin();

	// Узлы отладочного пути A*
	if(!vDebugPath.empty() && m_DebugLevel >= 1)
	{
		m_pGraphics->SetColor(ColorRGBA(0.55f, 0.75f, 1.0f, 0.45f));
		for(const vec2 &Node : vDebugPath)
		{
			const float Size = 7.0f;
			IGraphics::CQuadItem Quad(Node.x - Size / 2.0f, Node.y - Size / 2.0f, Size, Size);
			m_pGraphics->QuadsDrawTL(&Quad, 1);
		}
	}

	// Точки предсказанных состояний
	if(!vPredictedStates.empty())
	{
		size_t StartIdx = (m_pTasNet->GetState() == CTasNet::TAS_STATE_EXECUTING)
			                  ? (size_t)std::min(ExecuteTick, (int)vPredictedStates.size())
			                  : 0;

		for(size_t i = StartIdx; i < vPredictedStates.size(); i++)
		{
			const CState &State = vPredictedStates[i];
			float Progress = (float)(i - StartIdx) / (float)std::max(1, (int)vPredictedStates.size() - (int)StartIdx);
			float Alpha = 0.55f - 0.35f * Progress;

			// Цвет зависит от состояния
			if(State.m_HookState == HOOK_FLYING || State.m_HookState == HOOK_GRABBED)
			{
				m_pGraphics->SetColor(m_Colors.m_PathHook.r, m_Colors.m_PathHook.g, m_Colors.m_PathHook.b, Alpha);
			}
			else if(!State.m_Alive)
			{
				m_pGraphics->SetColor(m_Colors.m_PathDeath.r, m_Colors.m_PathDeath.g, m_Colors.m_PathDeath.b, Alpha);
			}
			else if(State.m_IsInFreeze || State.m_DeepFrozen)
			{
				m_pGraphics->SetColor(m_Colors.m_PathFreeze.r, m_Colors.m_PathFreeze.g, m_Colors.m_PathFreeze.b, Alpha);
			}
			else
			{
				m_pGraphics->SetColor(m_Colors.m_PredictedState.r, m_Colors.m_PredictedState.g, m_Colors.m_PredictedState.b, Alpha);
			}

			const float Size = 5.0f;
			const vec2 Pos = State.m_Pos;
			IGraphics::CQuadItem Quad(Pos.x - Size / 2.0f, Pos.y - Size / 2.0f, Size, Size);
			m_pGraphics->QuadsDrawTL(&Quad, 1);
		}
	}

	// Маркер старта (первая точка пути)
	if(!vPredictedStates.empty() && m_pTasNet->GetState() == CTasNet::TAS_STATE_EXECUTING)
	{
		size_t StartIdx = (size_t)std::min(ExecuteTick, (int)vPredictedStates.size());
		if(StartIdx < vPredictedStates.size())
		{
			const vec2 StartPos = vPredictedStates[StartIdx].m_Pos;
			m_pGraphics->SetColor(m_Colors.m_StartMarker);
			const float Size = 14.0f;
			IGraphics::CQuadItem Quad(StartPos.x - Size / 2.0f, StartPos.y - Size / 2.0f, Size, Size);
			m_pGraphics->QuadsDrawTL(&Quad, 1);
		}
	}

	m_pGraphics->QuadsEnd();

	// ---- Маркер цели ----

	if(DrawGoal)
	{
		m_pGraphics->TextureClear();
		m_pGraphics->QuadsBegin();
		m_pGraphics->SetColor(m_Colors.m_GoalMarker);

		const float Size = 16.0f;
		IGraphics::CQuadItem Quad(GoalPos.x - Size / 2.0f, GoalPos.y - Size / 2.0f, Size, Size);
		m_pGraphics->QuadsDrawTL(&Quad, 1);
		m_pGraphics->QuadsEnd();

		// Перекрестие на цели
		m_pGraphics->LinesBegin();
		m_pGraphics->SetColor(m_Colors.m_GoalCross);
		IGraphics::CLineItem Lines[2] = {
			IGraphics::CLineItem(GoalPos.x - Size, GoalPos.y, GoalPos.x + Size, GoalPos.y),
			IGraphics::CLineItem(GoalPos.x, GoalPos.y - Size, GoalPos.x, GoalPos.y + Size)};
		m_pGraphics->LinesDraw(Lines, 2);
		m_pGraphics->LinesEnd();
	}
}

// ============================================================================
// RenderHud — полный HUD с отладочной статистикой
// ============================================================================

void CDebugRender::RenderHud()
{
	if(!m_pTasNet || !m_pGraphics || !m_pTextRender)
		return;

	CTasNet::ETasState State = m_pTasNet->GetState();
	bool HasTarget = m_pTasNet->HasTarget();

	// Если ничего не происходит — не рисуем HUD
	if(State == CTasNet::TAS_STATE_IDLE && !HasTarget)
		return;

	// Если debug level 0 — пропускаем HUD
	if(m_DebugLevel <= 0)
		return;

	// Экранная проекция
	m_pGraphics->MapScreen(0.0f, 0.0f, m_pGraphics->ScreenWidth(), m_pGraphics->ScreenHeight());

	char aBuf[512];
	const float FontSize = 12.0f;
	const float LineSpacing = FontSize + 3.0f;
	float X = 10.0f;
	float Y = 50.0f;

	// Собираем строки для определения высоты фона
	struct SHudLine
	{
		char m_Text[512];
		ColorRGBA m_Color;
	};

	std::vector<SHudLine> vLines;
	auto AddLine = [&vLines](const char *pText, ColorRGBA Color) {
		SHudLine Line;
		str_copy(Line.m_Text, pText, sizeof(Line.m_Text));
		Line.m_Color = Color;
		vLines.push_back(Line);
	};

	// --- Строка 1: Имя состояния ---
	str_format(aBuf, sizeof(aBuf), "[TAS] %s", m_pTasNet->StateName());
	AddLine(aBuf, m_Colors.m_HudText);

	// --- Строка 2: Тик выполнения / всего тиков + прогресс-бар ---
	if(State == CTasNet::TAS_STATE_EXECUTING)
	{
		int ExecuteTick = m_pTasNet->GetExecuteTick();
		int TotalTicks = m_pTasNet->GetTotalTicks();
		float Progress = TotalTicks > 0 ? (float)ExecuteTick / (float)TotalTicks : 0.0f;
		str_format(aBuf, sizeof(aBuf), "Tick: %d / %d (%.1f%%)", ExecuteTick, TotalTicks, Progress * 100.0f);
		AddLine(aBuf, m_Colors.m_HudText);
	}

	// --- Строка 3: Цель ---
	if(HasTarget)
	{
		vec2 TargetPos = m_pTasNet->GetTargetPos();
		str_format(aBuf, sizeof(aBuf), "Target: (%.0f, %.0f)", TargetPos.x, TargetPos.y);
		AddLine(aBuf, m_Colors.m_HudText);

		// Расстояние до цели
		vec2 CurrentPos = m_pGameClient ? m_pGameClient->m_LocalCharacterPos : vec2(0.0f, 0.0f);
		float Dist = distance(CurrentPos, TargetPos);
		str_format(aBuf, sizeof(aBuf), "Distance: %.0f", Dist);
		AddLine(aBuf, m_Colors.m_HudText);
	}

	// --- Debug >= 1: Отладочная информация ---
	if(m_DebugLevel >= 1)
	{
		const std::vector<vec2> &vDebugPath = m_pTasNet->GetDebugPath();
		if(!vDebugPath.empty())
		{
			str_format(aBuf, sizeof(aBuf), "Debug path: %d nodes", (int)vDebugPath.size());
			AddLine(aBuf, m_Colors.m_HudText);
		}

		const std::vector<CState> &vStates = m_pTasNet->GetPredictedStates();
		if(!vStates.empty())
		{
			str_format(aBuf, sizeof(aBuf), "Predicted states: %d", (int)vStates.size());
			AddLine(aBuf, m_Colors.m_HudText);
		}
	}

	// --- Строка: Информация о планировщике ---
	if(State == CTasNet::TAS_STATE_EXECUTING)
	{
		// Буфер макросов (используем значение из конфига)
		int BufferMax = 12; // Значение по умолчанию из CPlannerConfig::m_BufferMaxSize
		// В реальном коде здесь нужно получить актуальное значение из CTasNet
		str_copy(aBuf, "Planner buffer: pending", sizeof(aBuf));
		AddLine(aBuf, m_Colors.m_HudText);

		// Время планирования
		// m_LastPlanningMs недоступен напрямую, показываем заглушку
		str_copy(aBuf, "Planner time: N/A ms", sizeof(aBuf));
		AddLine(aBuf, m_Colors.m_HudText);

		// --- Debug >= 2: Полная информация ---
		if(m_DebugLevel >= 2)
		{
			// Тики голодания
			str_copy(aBuf, "Planner wait: N/A ticks", sizeof(aBuf));
			AddLine(aBuf, m_Colors.m_HudWarning);
		}
	}

	// --- Последняя проблема планировщика ---
	// В реальном коде нужно получить из CTasNet
	if(m_DebugLevel >= 2)
	{
		str_copy(aBuf, "Issue: N/A", sizeof(aBuf));
		AddLine(aBuf, m_Colors.m_HudWarning);
	}

	// --- Рисуем фон ---
	float BgWidth = 260.0f;
	float BgHeight = (float)vLines.size() * LineSpacing + 8.0f;

	m_pGraphics->QuadsBegin();
	DrawRect(X - 4.0f, Y - 4.0f, BgWidth, BgHeight, m_Colors.m_HudBackground);
	m_pGraphics->QuadsEnd();

	// --- Рисуем текст ---
	m_pGraphics->TextureSet(IGraphics::CTextureHandle());
	float CurrentY = Y;
	for(const auto &Line : vLines)
	{
		m_pTextRender->TextColor(Line.m_Color);
		m_pTextRender->Text(X, CurrentY, FontSize, Line.m_Text);
		CurrentY += LineSpacing;
	}

	// --- Прогресс-бар выполнения (если выполняется) ---
	if(State == CTasNet::TAS_STATE_EXECUTING)
	{
		int ExecuteTick = m_pTasNet->GetExecuteTick();
		int TotalTicks = m_pTasNet->GetTotalTicks();
		float Progress = TotalTicks > 0 ? (float)ExecuteTick / (float)TotalTicks : 0.0f;

		float BarY = CurrentY + 4.0f;
		float BarW = 200.0f;
		float BarH = 8.0f;

		// Цвет прогресс-бара зависит от прогресса
		ColorRGBA BarColor;
		if(Progress < 0.3f)
			BarColor = ColorRGBA(0.2f, 0.8f, 0.3f, 1.0f); // Зелёный
		else if(Progress < 0.7f)
			BarColor = ColorRGBA(1.0f, 0.85f, 0.0f, 1.0f); // Жёлтый
		else
			BarColor = ColorRGBA(0.2f, 0.5f, 1.0f, 1.0f); // Синий

		DrawProgressBar(X, BarY, BarW, BarH, Progress, BarColor);

		// Подпись над прогресс-баром
		str_format(aBuf, sizeof(aBuf), "Execution progress: %.1f%%", Progress * 100.0f);
		m_pTextRender->TextColor(m_Colors.m_HudText);
		m_pTextRender->Text(X, BarY - FontSize - 2.0f, FontSize, aBuf);
	}

	// Сбрасываем цвет текста
	m_pTextRender->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
}

// ============================================================================
// RenderPredictedStates — отрисовка точек предсказанных состояний
// ============================================================================

void CDebugRender::RenderPredictedStates(const std::vector<CState> &vStates)
{
	if(vStates.empty() || !m_pGraphics)
		return;

	if(!m_pTasNet)
		return;

	// Настраиваем камеру для рендеринга в мировых координатах
	if(m_pGameClient)
	{
		vec2 ScreenCenter = m_pGameClient->m_Camera.m_Center;
		float Zoom = m_pGameClient->m_Camera.m_Zoom;
		float ScreenWidth = m_pGraphics->ScreenWidth() / Zoom;
		float ScreenHeight = m_pGraphics->ScreenHeight() / Zoom;

		m_pGraphics->MapScreen(
			ScreenCenter.x - ScreenWidth / 2.0f,
			ScreenCenter.y - ScreenHeight / 2.0f,
			ScreenCenter.x + ScreenWidth / 2.0f,
			ScreenCenter.y + ScreenHeight / 2.0f);
	}

	int ExecuteTick = m_pTasNet->GetExecuteTick();
	CTasNet::ETasState State = m_pTasNet->GetState();

	// Определяем начальный индекс
	size_t StartIdx = (State == CTasNet::TAS_STATE_EXECUTING)
		                  ? (size_t)std::min(ExecuteTick, (int)vStates.size())
		                  : 0;

	size_t TotalRemaining = std::max((size_t)1, vStates.size() - StartIdx);

	m_pGraphics->TextureClear();
	m_pGraphics->QuadsBegin();

	for(size_t i = StartIdx; i < vStates.size(); i++)
	{
		const CState &State = vStates[i];

		// Затухание с расстоянием
		float Progress = (float)(i - StartIdx) / (float)TotalRemaining;
		float Alpha = 0.65f - 0.4f * Progress;
		if(Alpha < 0.05f)
			continue;

		// Размер точки уменьшается с расстоянием
		float Size = 6.0f - 3.0f * Progress;
		if(Size < 2.0f)
			Size = 2.0f;

		// Цвет в зависимости от состояния
		ColorRGBA PointColor;

		if(!State.m_Alive)
		{
			// Мёртвое состояние — красный
			PointColor = ColorRGBA(1.0f, 0.15f, 0.15f, Alpha);
		}
		else if(State.m_IsInFreeze || State.m_DeepFrozen || State.m_LiveFrozen)
		{
			// Заморозка — синий
			PointColor = ColorRGBA(0.15f, 0.45f, 1.0f, Alpha);
		}
		else if(State.m_HookState == HOOK_FLYING || State.m_HookState == HOOK_GRABBED)
		{
			// Hook — оранжевый
			PointColor = ColorRGBA(1.0f, 0.65f, 0.0f, Alpha);
		}
		else if(!State.m_Grounded)
		{
			// В воздухе — голубой
			PointColor = ColorRGBA(0.0f, 0.5f, 1.0f, Alpha);
		}
		else
		{
			// На земле — зелёный
			PointColor = ColorRGBA(0.2f, 1.0f, 0.35f, Alpha);
		}

		m_pGraphics->SetColor(PointColor);
		IGraphics::CQuadItem Quad(
			State.m_Pos.x - Size / 2.0f,
			State.m_Pos.y - Size / 2.0f,
			Size, Size);
		m_pGraphics->QuadsDrawTL(&Quad, 1);
	}

	m_pGraphics->QuadsEnd();

	// ---- Отрисовка hook-линий для predicted states ----
	m_pGraphics->TextureClear();
	m_pGraphics->LinesBegin();

	for(size_t i = StartIdx; i < vStates.size(); i++)
	{
		const CState &State = vStates[i];
		if(State.m_HookState == HOOK_FLYING || State.m_HookState == HOOK_GRABBED)
		{
			float Progress = (float)(i - StartIdx) / (float)TotalRemaining;
			float Alpha = (1.0f - Progress * 0.5f) * 0.4f;
			if(Alpha < 0.03f)
				continue;

			m_pGraphics->SetColor(1.0f, 0.55f, 0.0f, Alpha);
			IGraphics::CLineItem Line(
				State.m_Pos.x, State.m_Pos.y,
				State.m_HookPos.x, State.m_HookPos.y);
			m_pGraphics->LinesDraw(&Line, 1);
		}
	}

	m_pGraphics->LinesEnd();
}

} // namespace tas

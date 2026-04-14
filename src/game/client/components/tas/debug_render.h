#ifndef GAME_CLIENT_COMPONENTS_TAS_DEBUG_RENDER_H
#define GAME_CLIENT_COMPONENTS_TAS_DEBUG_RENDER_H

/**
 * @file debug_render.h
 * @brief Визуальная отладочная отрисовка TAS системы
 *
 * Отвечает за:
 * - Отрисовку предсказанного пути (цветные сегменты, маркеры старта/конца)
 * - HUD с отладочной статистикой (состояние, время планирования, буфер, и т.д.)
 * - Отрисовку предсказанных состояний (точки на позициях)
 * - Диагностика планировщика (последняя проблема, safe/hazardous секции)
 */

#include "types.h"

#include <base/color.h>
#include <base/vmath.h>

#include <vector>

class CGameClient;
class CTasNet;
class IGraphics;
class ITextRender;

namespace tas
{

class CDebugRender
{
public:
	CDebugRender();
	~CDebugRender();

	/**
	 * @brief Инициализация с указателями на зависимые компоненты
	 * @param pTasNet Указатель на главный TAS компонент
	 * @param pGameClient Указатель на GameClient
	 * @param pGraphics Указатель на графический интерфейс
	 * @param pTextRender Указатель на интерфейс рендеринга текста
	 */
	void Init(CTasNet *pTasNet, CGameClient *pGameClient, IGraphics *pGraphics, ITextRender *pTextRender);

	/**
	 * @brief Отрисовать путь (вызывается из OnRender)
	 *
	 * Рисует:
	 * - Предсказанный путь как цветные линейные сегменты
	 * - Маркеры старта и конца
   * - Разные цвета для safe/hazardous секций
	 * - Отладочный путь (A* nodes)
	 * - Буферизованные макросы
	 */
	void RenderPath();

	/**
	 * @brief Отрисовать HUD с отладочной информацией
	 *
	 * Рисует:
	 * - Имя текущего состояния TAS
	 * - Время планирования
	 * - Размер буфера
	 * - Количество тиков голодания
	 * - Последнюю проблему планировщика
	 * - Прогресс выполнения (execute tick / total ticks)
	 */
	void RenderHud();

	/**
	 * @brief Отрисовать предсказанные состояния как точки
	 * @param vStates Вектор предсказанных состояний
	 */
	void RenderPredictedStates(const std::vector<CState> &vStates);

	/**
	 * @brief Установить уровень отладки
	 * @param DebugLevel 0 = нет HUD, 1 = минимальный, 2 = полный
	 */
	void SetDebugLevel(int DebugLevel) { m_DebugLevel = DebugLevel; }

	/**
	 * @brief Получить текущий уровень отладки
	 */
	int GetDebugLevel() const { return m_DebugLevel; }

private:
	// --- Зависимости ---

	CTasNet *m_pTasNet;
	CGameClient *m_pGameClient;
	IGraphics *m_pGraphics;
	ITextRender *m_pTextRender;

	// --- Настройки ---

	int m_DebugLevel; ///< 0 = выкл, 1 = минимальный, 2 = полный

	// --- Цвета ---

	struct
	{
		ColorRGBA m_PathSafe;          ///< Зелёный для безопасного пути
		ColorRGBA m_PathHazard;        ///< Жёлтый для предупреждений
		ColorRGBA m_PathDeath;         ///< Красный для зон смерти
		ColorRGBA m_PathFreeze;        ///< Синий для зон заморозки
		ColorRGBA m_PathHook;          ///< Оранжевый для hook-состояний
		ColorRGBA m_PathAirborne;      ///< Голубой для состояния в воздухе
		ColorRGBA m_PathExecution;     ///< Ярко-зелёный для выполняемого пути
		ColorRGBA m_DebugPath;         ///< Синий для отладочного пути A*
		ColorRGBA m_BufferedMacro;     ///< Бледно-зелёный для буферизованных макросов
		ColorRGBA m_BufferedMacroHook; ///< Бледно-оранжевый для hook в буфере
		ColorRGBA m_GoalMarker;        ///< Красный маркер цели
		ColorRGBA m_GoalCross;         ///< Белый крест цели
		ColorRGBA m_StartMarker;       ///< Зелёный маркер старта
		ColorRGBA m_ExecutionMarker;   ///< Ярко-зелёный маркер текущей позиции
		ColorRGBA m_HudBackground;     ///< Полупрозрачный фон HUD
		ColorRGBA m_HudText;           ///< Белый текст HUD
		ColorRGBA m_HudWarning;        ///< Жёлтый текст предупреждений
		ColorRGBA m_HudError;          ///< Красный текст ошибок
		ColorRGBA m_PredictedState;    ///< Зелёные точки состояний
		ColorRGBA m_PredictedStateHook;///< Оранжевые точки hook-состояний
	} m_Colors;

	// --- Внутренние функции ---

	/**
	 * @brief Определить цвет сегмента пути на основе состояния
	 * @param State Состояние в данной точке пути
	 * @param OutR Красный компонент
	 * @param OutG Зелёный компонент
	 * @param OutB Синий компонент
	 * @return true если состояние hazardous
	 */
	bool GetSegmentColor(const CState &State, float &OutR, float &OutG, float &OutB) const;

	/**
	 * @brief Нарисовать полупрозрачный прямоугольник
	 * @param X Позиция X
	 * @param Y Позиция Y
	 * @param W Ширина
	 * @param H Высота
	 * @param Color Цвет
	 */
	void DrawRect(float X, float Y, float W, float H, const ColorRGBA &Color) const;

	/**
	 * @brief Нарисовать маркер (квадрат с перекрестием)
	 * @param Pos Позиция
	 * @param Size Размер
	 * @param Color Цвет
	 */
	void DrawMarker(vec2 Pos, float Size, const ColorRGBA &Color) const;

	/**
	 * @brief Нарисовать прогресс-бар
	 * @param X Позиция X
	 * @param Y Позиция Y
	 * @param W Ширина
	 * @param H Высота
	 * @param Progress Прогресс от 0.0 до 1.0
	 * @param Color Цвет заполненной части
	 */
	void DrawProgressBar(float X, float Y, float W, float H, float Progress, const ColorRGBA &Color) const;
};

} // namespace tas

#endif // GAME_CLIENT_COMPONENTS_TAS_DEBUG_RENDER_H

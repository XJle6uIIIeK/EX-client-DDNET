// 请抬头享受阳光｜日子很好 我很我---------致咩子
#ifndef GAME_CLIENT_COMPONENTS_EX_CONSOLE_LOG_FILTER_H
#define GAME_CLIENT_COMPONENTS_EX_CONSOLE_LOG_FILTER_H

#include <base/math.h>
#include <base/str.h>

/**
 * 控制台日志分类与筛选（纯函数，便于单测）。
 *
 * 控制台顶栏的分类按钮为多选：点亮的类别保留，熄灭的类别排除；「全部」恢复所有类别。
 * 分类结果由每行日志里的 system 名决定（`<时间戳> <级别> <system>: <内容>`），而不是靠内容关键字猜。
 */

// 单行日志的归属类别（位标志，便于直接与筛选掩码做与运算）
enum
{
	EX_CONSOLE_LOG_CATEGORY_SYSTEM = 1 << 0, // 服务器与投票播报、网络、图形、存储、警告与报错
	EX_CONSOLE_LOG_CATEGORY_PLAYER = 1 << 1, // 玩家聊天、队伍聊天、私聊
	EX_CONSOLE_LOG_CATEGORY_COMMAND = 1 << 2, // 命令回复、exec/echo 回显、脚本与菜单输出
	EX_CONSOLE_LOG_CATEGORY_BINDS = 1 << 3, // bind / unbind 回显
};

// 全部分类
#define EX_CONSOLE_LOG_CATEGORY_ALL (EX_CONSOLE_LOG_CATEGORY_SYSTEM | EX_CONSOLE_LOG_CATEGORY_PLAYER | EX_CONSOLE_LOG_CATEGORY_COMMAND | EX_CONSOLE_LOG_CATEGORY_BINDS)

/**
 * 判断日志的 system 名是否等于给定名字或是其子分类。
 *
 * 例如 "binds" 与 "binds/foo" 匹配 "binds"，而 "bindsomething" 不匹配，
 * 避免前缀匹配把无关 system 吞进同一个分类。
 */
inline bool ExConsoleLogSystemIs(const char *pSystem, const char *pName)
{
	if(!pSystem || !pName || pName[0] == '\0')
		return false;
	const char *pRest = str_startswith_nocase(pSystem, pName);
	return pRest != nullptr && (*pRest == '\0' || *pRest == '/');
}

/**
 * 按日志的 system 名分类。
 *
 * 命令行 / 控制台直接打印的行没有独立的 system 参数，会带着 `"<system>: "` 前缀，
 * 这类行请先取出 system 名（见 ExClassifyConsoleLogLine）或退化为本函数。
 */
inline int ExClassifyConsoleLogSystem(const char *pSystem)
{
	if(!pSystem || pSystem[0] == '\0')
		return EX_CONSOLE_LOG_CATEGORY_SYSTEM;

	if(ExConsoleLogSystemIs(pSystem, "binds"))
		return EX_CONSOLE_LOG_CATEGORY_BINDS;

	// 玩家说话：公共、队伍、私聊
	if(ExConsoleLogSystemIs(pSystem, "chat/all") ||
		ExConsoleLogSystemIs(pSystem, "chat/team") ||
		ExConsoleLogSystemIs(pSystem, "chat/whisper"))
		return EX_CONSOLE_LOG_CATEGORY_PLAYER;

	// 服务器播报与投票、命令回复、exec/echo 回显、脚本与菜单输出
	if(ExConsoleLogSystemIs(pSystem, "chat/server") ||
		ExConsoleLogSystemIs(pSystem, "chatresp") ||
		ExConsoleLogSystemIs(pSystem, "console") ||
		ExConsoleLogSystemIs(pSystem, "chat/client"))
		return EX_CONSOLE_LOG_CATEGORY_COMMAND;

	return EX_CONSOLE_LOG_CATEGORY_SYSTEM;
}

/**
 * 从整行文本里取出 system 名写入 pBuf。
 *
 * 行格式为 `2026-09-11 20:45:42 I binds: bound w = +weapon1`；
 * 取 `": "` 之前、最后一个空格之后的片段即 system 名。取不到时返回 false。
 */
inline bool ExExtractConsoleLogSystem(const char *pLine, size_t Length, char *pBuf, size_t BufSize)
{
	if(!pLine || Length == 0 || !pBuf || BufSize == 0)
		return false;
	pBuf[0] = '\0';

	const char *pEnd = pLine + Length;
	const char *pIt = pLine;
	const char *pColon = nullptr;
	while(pIt + 1 < pEnd)
	{
		if(pIt[0] == ':' && pIt[1] == ' ')
		{
			pColon = pIt;
			break;
		}
		++pIt;
	}
	// 截断到冒号前时取不到 ": "，但行里仍有时间戳冒号：取最后一个空白分隔片段
	// 作为不完整的 system 名，保证限长解析不会整行丢弃。
	if(pColon == nullptr)
	{
		bool HasColon = false;
		for(const char *pScan = pLine; pScan + 1 < pEnd; ++pScan)
		{
			if(pScan[0] == ':')
			{
				HasColon = true;
				break;
			}
		}
		if(!HasColon)
			return false;
		const char *pTokenStart = pLine;
		const char *pTokenIt = pEnd;
		while(pTokenIt > pLine && pTokenIt[-1] == ' ')
			--pTokenIt;
		pColon = pTokenIt;
		while(pTokenStart < pTokenIt && pTokenStart[0] == ' ')
			++pTokenStart;
		const char *pLastSpace = pTokenStart;
		for(const char *pScan = pTokenStart; pScan < pTokenIt; ++pScan)
		{
			if(pScan[0] == ' ')
				pLastSpace = pScan + 1;
		}
		if(pLastSpace >= pTokenIt)
			return false;
		const size_t NameLength = (size_t)(pTokenIt - pLastSpace);
		const size_t CopyLength = NameLength + 1 < BufSize ? NameLength + 1 : BufSize;
		str_copy(pBuf, pLastSpace, CopyLength);
		return pBuf[0] != '\0';
	}

	const char *pNameStart = pColon;
	while(pNameStart > pLine && pNameStart[-1] != ' ')
		--pNameStart;
	if(pNameStart == pColon)
		return false;

	const size_t NameLength = (size_t)(pColon - pNameStart);
	const size_t CopyLength = NameLength + 1 < BufSize ? NameLength + 1 : BufSize;
	str_copy(pBuf, pNameStart, CopyLength);
	return pBuf[0] != '\0';
}

/** 按整行文本分类；取不到 system 名时归入系统类。 */
inline int ExClassifyConsoleLogLine(const char *pLine, size_t Length)
{
	char aSystem[64];
	if(!ExExtractConsoleLogSystem(pLine, Length, aSystem, sizeof(aSystem)))
		return EX_CONSOLE_LOG_CATEGORY_SYSTEM;
	return ExClassifyConsoleLogSystem(aSystem);
}

/**
 * 把筛选掩码归一化到合法分类集合。
 *
 * 空掩码是合法状态：四类全部排除，日志区为空；顶栏按钮仍然保留，可随时恢复任一分类。
 */
inline int ExNormalizeConsoleLogFilterMask(int Mask)
{
	return Mask & EX_CONSOLE_LOG_CATEGORY_ALL;
}

/** 「全部」只在所有分类保留时选中；分类按钮在对应类别保留时选中。 */
inline bool ExConsoleLogFilterButtonActive(int Mask, int Category)
{
	return (ExNormalizeConsoleLogFilterMask(Mask) & Category) == Category;
}

/** 独立切换一个类别的保留/排除状态；「全部」始终恢复所有类别。 */
inline int ExToggleConsoleLogFilterCategory(int Mask, int Category)
{
	if(Category == EX_CONSOLE_LOG_CATEGORY_ALL)
		return EX_CONSOLE_LOG_CATEGORY_ALL;
	return ExNormalizeConsoleLogFilterMask(ExNormalizeConsoleLogFilterMask(Mask) ^ (Category & EX_CONSOLE_LOG_CATEGORY_ALL));
}

/** 该行是否应该显示在给定筛选掩码下。 */
inline bool ExConsoleLogCategoryPassesFilter(int Category, int FilterMask)
{
	return (Category & ExNormalizeConsoleLogFilterMask(FilterMask)) != 0;
}

#endif

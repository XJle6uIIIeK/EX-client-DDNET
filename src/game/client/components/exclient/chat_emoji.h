#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_CHAT_EMOJI_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_CHAT_EMOJI_H

#include <base/system.h>

#include <engine/graphics.h>
#include <engine/shared/jobs.h>
#include <engine/textrender.h>

#include <game/client/component.h>
#include <game/client/ui_rect.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <new>
#include <stdexcept>
#include <string_view>
#include <utility>

enum class EExChatEmoji
{
	NONE = 0,
	LOVE,
	NO,
	OPPOSE,
	AWKWARD,
	KNEEL,
	HEHE,
	INSULT,
	CUTE,
	ANGRY,
	DEAD,
	AGREE,
	SURRENDER,
	SMELL,
	QUESTION,
	SHOCKED,
	SUPPORT,
	COUNT,
};

constexpr std::size_t EX_CHAT_EMOJI_COUNT = static_cast<std::size_t>(EExChatEmoji::COUNT) - 1;

struct SExChatEmojiDefinition
{
	const char *m_pText;
	EExChatEmoji m_Emoji;
	const char *m_pTexturePath;
};

inline constexpr std::array<SExChatEmojiDefinition, EX_CHAT_EMOJI_COUNT> EX_CHAT_EMOJI_DEFINITIONS = {{
	{":ax", EExChatEmoji::LOVE, "exclient/chat_emojis/love.webp"},
	{":bx", EExChatEmoji::NO, "exclient/chat_emojis/no.webp"},
	{":fd", EExChatEmoji::OPPOSE, "exclient/chat_emojis/oppose.webp"},
	{":gg", EExChatEmoji::AWKWARD, "exclient/chat_emojis/awkward.webp"},
	{":gx", EExChatEmoji::KNEEL, "exclient/chat_emojis/kneel.webp"},
	{":hh", EExChatEmoji::HEHE, "exclient/chat_emojis/hehe.webp"},
	{":mr", EExChatEmoji::INSULT, "exclient/chat_emojis/insult.webp"},
	{":mm", EExChatEmoji::CUTE, "exclient/chat_emojis/cute.webp"},
	{":sq", EExChatEmoji::ANGRY, "exclient/chat_emojis/angry.webp"},
	{":sd", EExChatEmoji::DEAD, "exclient/chat_emojis/dead.webp"},
	{":ty", EExChatEmoji::AGREE, "exclient/chat_emojis/agree.webp"},
	{":tx", EExChatEmoji::SURRENDER, "exclient/chat_emojis/surrender.webp"},
	{":wd", EExChatEmoji::SMELL, "exclient/chat_emojis/smell.webp"},
	{":wh", EExChatEmoji::QUESTION, "exclient/chat_emojis/question.webp"},
	{":zj", EExChatEmoji::SHOCKED, "exclient/chat_emojis/shocked.webp"},
	{":zc", EExChatEmoji::SUPPORT, "exclient/chat_emojis/support.webp"},
}};

// 识别半角、全角和小冒号，返回其 UTF-8 字节数。
inline int ExChatEmojiColonUtf8Length(const char *pText)
{
	if(pText == nullptr || pText[0] == '\0')
		return 0;
	if(pText[0] == ':')
		return 1;
	// U+FF1A FULLWIDTH COLON: EF BC 9A
	if((unsigned char)pText[0] == 0xEF && (unsigned char)pText[1] == 0xBC && (unsigned char)pText[2] == 0x9A)
		return 3;
	// U+FE55 SMALL COLON: EF B9 95
	if((unsigned char)pText[0] == 0xEF && (unsigned char)pText[1] == 0xB9 && (unsigned char)pText[2] == 0x95)
		return 3;
	return 0;
}

inline bool ExChatEmojiIsColonPrefixed(const char *pText)
{
	return ExChatEmojiColonUtf8Length(pText) > 0;
}

// pPrefix 为冒号之后的搜索串（可为空）。按官方码序收集所有前缀匹配项。
inline int ExChatEmojiCollectByPrefix(const char *pPrefix, const SExChatEmojiDefinition **apMatches, int MaxMatches)
{
	if(apMatches == nullptr || MaxMatches <= 0)
		return 0;
	if(pPrefix == nullptr)
		pPrefix = "";
	int Count = 0;
	for(const SExChatEmojiDefinition &Definition : EX_CHAT_EMOJI_DEFINITIONS)
	{
		if(str_startswith_nocase(Definition.m_pText + 1, pPrefix))
		{
			apMatches[Count++] = &Definition;
			if(Count >= MaxMatches)
				break;
		}
	}
	return Count;
}

// 将候选码（不含冒号）以逗号连接，便于输入框旁展示“可能出现的所有”。
inline bool ExChatEmojiFormatCandidates(const SExChatEmojiDefinition *const *apMatches, int NumMatches, char *pOut, size_t OutSize)
{
	if(pOut == nullptr || OutSize == 0)
		return false;
	pOut[0] = '\0';
	if(apMatches == nullptr || NumMatches <= 0)
		return false;
	for(int i = 0; i < NumMatches; ++i)
	{
		if(apMatches[i] == nullptr || apMatches[i]->m_pText == nullptr)
			continue;
		const char *pCode = apMatches[i]->m_pText + 1;
		if(pOut[0] != '\0')
			str_append(pOut, ",", OutSize);
		str_append(pOut, pCode, OutSize);
	}
	return pOut[0] != '\0';
}

constexpr bool ExChatEmojiIsKnown(EExChatEmoji Emoji)
{
	const std::size_t Value = static_cast<std::size_t>(Emoji);
	return Value > static_cast<std::size_t>(EExChatEmoji::NONE) && Value < static_cast<std::size_t>(EExChatEmoji::COUNT);
}

constexpr uint32_t ExChatEmojiBit(EExChatEmoji Emoji)
{
	static_assert(static_cast<unsigned>(EExChatEmoji::COUNT) <= 32);
	return ExChatEmojiIsKnown(Emoji) ? 1u << static_cast<unsigned>(Emoji) : 0;
}

struct SExChatEmojiSegment
{
	std::string_view m_Text;
	EExChatEmoji m_Emoji = EExChatEmoji::NONE;
};

namespace ex_chat_emoji_detail
{
	inline bool IsBoundary(int Code)
	{
		return Code >= 0 && (str_utf8_isspace(Code) ||
					    std::u32string_view(U"()[]{}\"'“”‘’（）【】《》「」『』，。！？、；,.!?;").find(static_cast<char32_t>(Code)) != std::u32string_view::npos);
	}

	inline SExChatEmojiSegment ReadToken(const char *pText, int ColonLength)
	{
		for(const SExChatEmojiDefinition &Definition : EX_CHAT_EMOJI_DEFINITIONS)
		{
			const char *pEnd = str_startswith_nocase(pText + ColonLength, Definition.m_pText + 1);
			if(pEnd == nullptr)
				continue;
			pEnd += ExChatEmojiColonUtf8Length(pEnd);
			const char *pNext = pEnd;
			if(IsBoundary(str_utf8_decode(&pNext)))
				return {std::string_view(pText, pEnd - pText), Definition.m_Emoji};
		}
		return {};
	}
}

// 分段借用原串。图片未就绪时可按原样绘制码字和空白。
template<typename TVisit>
void ExVisitChatEmojiSegments(const char *pText, TVisit Visit)
{
	if(pText == nullptr || pText[0] == '\0')
		return;
	const std::string_view Text(pText);
	if((Text.find(':') == std::string_view::npos && Text.find("：") == std::string_view::npos && Text.find("﹕") == std::string_view::npos) || !str_utf8_check(pText))
	{
		Visit(SExChatEmojiSegment{Text});
		return;
	}

	const char *pPlainStart = pText;
	const char *pCursor = pText;
	int Previous = 0;
	while(*pCursor)
	{
		const int ColonLength = ExChatEmojiColonUtf8Length(pCursor);
		if(ColonLength != 0 && ex_chat_emoji_detail::IsBoundary(Previous))
		{
			const auto Token = ex_chat_emoji_detail::ReadToken(pCursor, ColonLength);
			if(Token.m_Emoji != EExChatEmoji::NONE)
			{
				if(pPlainStart != pCursor)
					Visit(SExChatEmojiSegment{std::string_view(pPlainStart, pCursor - pPlainStart)});
				Visit(Token);
				pCursor += Token.m_Text.size();
				pPlainStart = pCursor;
				Previous = ':';
				continue;
			}
		}
		Previous = str_utf8_decode(&pCursor);
	}
	if(pCursor != pPlainStart)
		Visit(SExChatEmojiSegment{std::string_view(pPlainStart, pCursor - pPlainStart)});
}

struct SExChatEmojiMessage
{
	EExChatEmoji m_Single = EExChatEmoji::NONE;
	uint32_t m_Mask = 0;
	bool m_OnlyEmoji = false;
};

inline SExChatEmojiMessage ExDescribeChatEmojis(const char *pText)
{
	SExChatEmojiMessage Result;
	int Count = 0;
	bool HasText = false;
	ExVisitChatEmojiSegments(pText, [&](const SExChatEmojiSegment &Segment) {
		if(Segment.m_Emoji != EExChatEmoji::NONE)
		{
			++Count;
			Result.m_Single = Segment.m_Emoji;
			Result.m_Mask |= ExChatEmojiBit(Segment.m_Emoji);
		}
		else if(!HasText)
		{
			const char *pCursor = Segment.m_Text.data();
			const char *pEnd = pCursor + Segment.m_Text.size();
			while(pCursor < pEnd)
			{
				const int Code = str_utf8_decode(&pCursor);
				if(Code < 0 || !str_utf8_isspace(Code))
				{
					HasText = true;
					break;
				}
			}
		}
	});
	Result.m_OnlyEmoji = Count != 0 && !HasText;
	if(Count != 1 || HasText)
		Result.m_Single = EExChatEmoji::NONE;
	return Result;
}

inline EExChatEmoji ExChatEmojiFromText(const char *pText)
{
	return ExDescribeChatEmojis(pText).m_Single;
}

inline const char *ExChatEmojiTexturePath(EExChatEmoji Emoji)
{
	for(const SExChatEmojiDefinition &Definition : EX_CHAT_EMOJI_DEFINITIONS)
	{
		if(Definition.m_Emoji == Emoji)
			return Definition.m_pTexturePath;
	}
	return nullptr;
}

constexpr bool ExChatEmojiShouldRenderImage(EExChatEmoji Emoji, bool TextureAvailable)
{
	return ExChatEmojiIsKnown(Emoji) && TextureAvailable;
}

constexpr bool ExChatEmojiShouldTranslate(EExChatEmoji Emoji)
{
	return !ExChatEmojiIsKnown(Emoji);
}

inline bool ExChatEmojiShouldTranslate(const char *pText)
{
	return !ExDescribeChatEmojis(pText).m_OnlyEmoji;
}

// 行内表情使用文字行高，在整张图放不下时换到下一行。
inline CUIRect ExLayoutInlineChatEmoji(CTextCursor &Cursor)
{
	if(Cursor.m_AlignedFontSize <= 0.0f)
	{
		Cursor.m_AlignedFontSize = Cursor.m_FontSize;
		Cursor.m_AlignedLineSpacing = Cursor.m_LineSpacing;
	}
	const float FontSize = Cursor.m_AlignedFontSize;
	const float Size = Cursor.m_LineWidth > 0.0f ? std::min(FontSize, Cursor.m_LineWidth) : FontSize;
	if(Cursor.m_LineWidth > 0.0f && Cursor.m_X > Cursor.m_StartX && Cursor.m_X - Cursor.m_StartX + Size > Cursor.m_LineWidth)
	{
		Cursor.m_X = Cursor.m_StartX;
		Cursor.m_Y += FontSize + Cursor.m_AlignedLineSpacing;
		++Cursor.m_LineCount;
	}
	const CUIRect Rect{Cursor.m_X, Cursor.m_Y + FontSize - Size, Size, Size};
	Cursor.m_X += Size;
	Cursor.m_LongestLineWidth = std::max(Cursor.m_LongestLineWidth, Cursor.m_X - Cursor.m_StartX);
	Cursor.m_MaxCharacterHeight = std::max(Cursor.m_MaxCharacterHeight, Size);
	return Rect;
}

template<typename TText, typename TEmoji>
void ExLayoutInlineChatEmojis(CTextCursor &Cursor, const char *pText, uint32_t ReadyMask, TText EmitText, TEmoji EmitEmoji)
{
	const char *pPending = pText;
	if(ReadyMask != 0)
	{
		ExVisitChatEmojiSegments(pText, [&](const SExChatEmojiSegment &Segment) {
			if((ReadyMask & ExChatEmojiBit(Segment.m_Emoji)) == 0)
				return;
			const char *pToken = Segment.m_Text.data();
			if(pToken > pPending)
				EmitText(pPending, static_cast<int>(pToken - pPending));
			EmitEmoji(Segment.m_Emoji, ExLayoutInlineChatEmoji(Cursor));
			// 文本颜色分段按原串字节定位，图片替换后仍沿用原来的偏移。
			Cursor.m_CharCount += static_cast<int>(Segment.m_Text.size());
			pPending = pToken + Segment.m_Text.size();
		});
	}
	EmitText(pPending, -1);
}

constexpr bool ExChatEmojiShouldLoadTexture(EExChatEmoji Emoji, bool LoadAttempted)
{
	return ExChatEmojiIsKnown(Emoji) && !LoadAttempted;
}

inline float ExChatEmojiChatDisplaySize(float FontSize)
{
	return std::clamp(FontSize * 3.0f, 18.0f, 30.0f);
}

inline float ExChatEmojiBubbleDisplaySize(float FontSize)
{
	return std::clamp(FontSize * 3.0f, 48.0f, 96.0f);
}

// 图片表情的最小可读尺寸：小于这个宽度就不再压缩，交给调用方（换行）处理。
constexpr float EX_CHAT_EMOJI_MIN_SIZE = 10.0f;

// 表情在给定宽度内的可用尺寸：放得下就保持原尺寸，放不下才等比缩小。
// 返回 0 表示这行已经放不下可读的表情，应换到下一行。
// 聊天宽度可调（cl_chat_width 最小 140）且玩家名可能很长，表情框直接整块摆在
// 文字后面时会被聊天区右边缘裁掉，所以这里按剩余宽度收一下。
inline float ExChatEmojiFitSize(float EmojiSize, float MaximumWidth)
{
	if(EmojiSize <= 0.0f)
		return 0.0f;
	if(EmojiSize <= MaximumWidth)
		return EmojiSize;
	if(MaximumWidth <= 0.0f)
		return 0.0f;
	const float MinimumSize = std::max(EX_CHAT_EMOJI_MIN_SIZE, EmojiSize * 0.5f);
	return MaximumWidth >= MinimumSize ? MaximumWidth : 0.0f;
}

// 图片表情按文字基线对齐时的纵向下移量（恒为非正值：表情只向上收）。
// 文字的基线在光标 Y 起算的第 AlignedFontSize 个像素，而表情框此前直接落在光标 Y 上，
// 于是整块表情都挂在基线之下（默认字体尤为明显：字形视觉高度远小于 em 框，本身下沉就多，
// 再加一个表情的高度就会压到下一行文字上）。这里把表情框底边压回基线，让表情坐在基线上、
// 保持与文字同一行，且不再侵入相邻行。
inline float ExChatEmojiBaselineOffset(float AlignedFontSize, float EmojiSize)
{
	if(EmojiSize <= 0.0f)
		return 0.0f;
	return std::min(0.0f, AlignedFontSize - EmojiSize);
}

inline bool ExChatEmojiInvalidateChangedLayout(bool RenderImage, bool &ImageLayout, float &CachedHeight)
{
	if(RenderImage == ImageLayout)
		return false;

	// 异步图片就绪或回退为文字时，当前消息的行高必须重新测量。
	ImageLayout = RenderImage;
	CachedHeight = -1.0f;
	return true;
}

// 解码任务独立持有图像，渲染线程只在完成后接管像素所有权。
class CExChatEmojiLoadJob : public IJob
{
	std::function<void(CImageInfo &)> m_Load;
	CImageInfo m_Image;
	bool m_Retry = false;
	void Run() override
	{
		try
		{
			m_Load(m_Image);
		}
		catch(const std::bad_alloc &)
		{
			m_Image.Free();
			m_Retry = true;
		}
		catch(const std::length_error &)
		{
			m_Image.Free();
			m_Retry = true;
		}
		catch(...)
		{
			// 未知解码失败沿原文字回退，不把部分图像发布给主线程。
			m_Image.Free();
		}
	}

public:
	explicit CExChatEmojiLoadJob(std::function<void(CImageInfo &)> Load) :
		m_Load(std::move(Load)) {}
	~CExChatEmojiLoadJob() override { m_Image.Free(); }
	CImageInfo *Image() { return State() == STATE_DONE ? &m_Image : nullptr; }
	bool RetryableFailure() const { return State() == STATE_DONE && m_Retry; }
};

class IStorage;
void ExLoadChatEmojiImage(IStorage *pStorage, const char *pPath, CImageInfo &Image);
std::shared_ptr<CExChatEmojiLoadJob> ExCreateChatEmojiLoadJob(IStorage *pStorage, EExChatEmoji Emoji);

// 每个已知表情最多一个请求，固定队列容量由枚举域推导，保留原串行加载顺序。
// 主线程串行使用，factory/submit/upload回调不重入本状态；submit的false/异常表示未准入。
class CExChatEmojiLoadState
{
	std::array<bool, EX_CHAT_EMOJI_COUNT> m_aRequested{};
	std::array<EExChatEmoji, EX_CHAT_EMOJI_COUNT> m_aQueue{};
	size_t m_Begin = 0, m_Count = 0;
	std::shared_ptr<CExChatEmojiLoadJob> m_pJob;
	EExChatEmoji m_Loading = EExChatEmoji::NONE;

	void Finish(bool Retry)
	{
		if(Retry)
		{
			m_aQueue[(m_Begin + m_Count) % EX_CHAT_EMOJI_COUNT] = m_Loading;
			++m_Count;
		}
		m_pJob.reset();
		m_Loading = EExChatEmoji::NONE;
	}

public:
	CExChatEmojiLoadState() = default;
	CExChatEmojiLoadState(const CExChatEmojiLoadState &) = delete;
	CExChatEmojiLoadState &operator=(const CExChatEmojiLoadState &) = delete;
	size_t PendingCount() const { return m_Count; }
	EExChatEmoji Loading() const { return m_Loading; }
	const std::shared_ptr<CExChatEmojiLoadJob> &Job() const { return m_pJob; }
	bool Request(EExChatEmoji Emoji)
	{
		if(!ExChatEmojiIsKnown(Emoji))
			return false;
		const size_t Index = static_cast<size_t>(Emoji) - 1;
		if(m_aRequested[Index])
			return false;
		m_aQueue[(m_Begin + m_Count) % EX_CHAT_EMOJI_COUNT] = Emoji;
		++m_Count;
		m_aRequested[Index] = true;
		return true;
	}
	template<typename TCreate, typename TSubmit>
	bool TryStart(TCreate &&Create, TSubmit &&Submit)
	{
		if(m_pJob || m_Count == 0)
			return false;
		const EExChatEmoji Emoji = m_aQueue[m_Begin];
		try
		{
			std::shared_ptr<CExChatEmojiLoadJob> pCandidate = std::forward<TCreate>(Create)(Emoji);
			if(!pCandidate || !std::forward<TSubmit>(Submit)(pCandidate))
				return false;
			// shared_ptr移动和队列推进不分配，准入后不再经过可失败的准备。
			m_pJob = std::move(pCandidate);
			m_Loading = Emoji;
			m_Begin = (m_Begin + 1) % EX_CHAT_EMOJI_COUNT;
			--m_Count;
			return true;
		}
		catch(...)
		{
			return false;
		}
	}
	template<typename TCanUpload, typename TUpload>
	void Poll(TCanUpload &&CanUpload, TUpload &&Upload)
	{
		if(!m_pJob || !m_pJob->Finished())
			return;
		if(m_pJob->State() != IJob::STATE_DONE || m_pJob->RetryableFailure())
		{
			Finish(true);
			return;
		}
		CImageInfo &Image = *m_pJob->Image();
		if(!Image.m_pData)
		{
			Finish(false);
			return;
		}
		try
		{
			if(!std::forward<TCanUpload>(CanUpload)())
				return;
			if(std::forward<TUpload>(Upload)(Image, m_Loading))
			{
				Finish(false);
				return;
			}
		}
		catch(const std::bad_alloc &)
		{
		}
		catch(const std::length_error &)
		{
		}
		// 未移动的图像留在已完成任务里重试上传；已消费则排回队尾重新加载。
		if(!Image.m_pData)
			Finish(true);
	}
	void Clear()
	{
		m_pJob.reset();
		m_Loading = EExChatEmoji::NONE;
		m_Begin = m_Count = 0;
		m_aRequested.fill(false);
	}
};

class CExChatEmoji : public CComponent
{
	mutable std::array<IGraphics::CTextureHandle, EX_CHAT_EMOJI_COUNT> m_aTextures;
	mutable CExChatEmojiLoadState m_LoadState;

	void EnsureTextureLoaded(EExChatEmoji Emoji) const;
	void StartNextLoad() const;

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnUpdate() override;
	void OnShutdown() override;

	bool CanRender(EExChatEmoji Emoji) const;
	uint32_t ReadyMask(uint32_t Requested) const;
	void Render(EExChatEmoji Emoji, float X, float Y, float Width, float Height, float Alpha) const;
};

#endif

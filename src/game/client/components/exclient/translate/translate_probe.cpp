#include "translate_probe.h"

#include <base/system.h>

#include <engine/shared/config.h>

#include <algorithm>
#include <new>

uint64_t TranslateConfigurationRevision()
{
	// 不保存凭据副本；指纹仅用于本机配置变更的 owner 失效，不参与认证。
	uint64_t Revision = 14695981039346656037ull;
	const auto Mix = [&Revision](const char *pText) {
		for(const unsigned char *p = reinterpret_cast<const unsigned char *>(pText); *p; ++p)
			Revision = (Revision ^ *p) * 1099511628211ull;
		Revision = (Revision ^ 0xffu) * 1099511628211ull;
	};
	Mix(g_Config.m_ExTranslateBackend);
	Mix(g_Config.m_ExTranslateTarget);
	Mix(g_Config.m_ExTranslateSource);
	if(str_comp_nocase(g_Config.m_ExTranslateBackend, "llm") == 0)
	{
		const int Selected = std::clamp(g_Config.m_ExTranslateLlmProvider, 0, 4);
		if(Selected == 4)
		{
			Mix("shengyan");
			return Revision ^ static_cast<uint64_t>(Selected);
		}
		Mix(GetSelectedTranslateLlmKey());
		const char *apEndpoints[] = {g_Config.m_ExTranslateLlmEndpointZhipu, g_Config.m_ExTranslateLlmEndpointDeepseek, g_Config.m_ExTranslateLlmEndpointOpenai, g_Config.m_ExTranslateLlmEndpointCustom};
		const char *apModels[] = {g_Config.m_ExTranslateLlmModelZhipu, g_Config.m_ExTranslateLlmModelDeepseek, g_Config.m_ExTranslateLlmModelOpenai, g_Config.m_ExTranslateLlmModelCustom};
		Mix(apEndpoints[Selected]);
		Mix(apModels[Selected]);
		Mix(g_Config.m_ExTranslateSystemPrompt);
		Revision ^= static_cast<uint64_t>(Selected | (g_Config.m_ExTranslateLlmCustomAuth << 3) | (g_Config.m_ExTranslateLlmCustomThinking << 4) | (g_Config.m_ExTranslateLlmCustomParameters << 7) | (g_Config.m_ExTranslateLlmEnableThinking << 8));
	}
	else if(str_comp_nocase(g_Config.m_ExTranslateBackend, "baidu") == 0)
	{
		Mix(g_Config.m_ExTranslateBaiduAppId);
		Mix(g_Config.m_ExTranslateBaiduKey);
	}
	else if(str_comp_nocase(g_Config.m_ExTranslateBackend, "deepl") == 0)
		Mix(g_Config.m_ExTranslateDeeplKey);
	else if(str_comp_nocase(g_Config.m_ExTranslateBackend, "tencentcloud") == 0)
	{
		Mix(g_Config.m_ExTranslateTcEndpoint);
		Mix(g_Config.m_ExTranslateTcRegion);
		Mix(g_Config.m_ExTranslateTcSecretId);
		Mix(g_Config.m_ExTranslateTcSecretKey);
	}
	else if(str_comp_nocase(g_Config.m_ExTranslateBackend, "libretranslate") == 0)
	{
		Mix(g_Config.m_ExTranslateLibreEndpoint);
		Mix(g_Config.m_ExTranslateLibreKey);
	}
	return Revision;
}

bool CTranslateProbe::Start(IHttp &Http, const char *pText, const char *pTarget, const char *pSource, FTranslateRequestFactory pCreateRequest)
{
	if(Pending())
		return false;
	Cancel();
	m_Configuration = TranslateConfigurationRevision();
	m_Touched = true;
	try
	{
		m_pBackend = CreateTranslateBackend(Http, pText, pTarget, pSource, pCreateRequest);
	}
	catch(const std::bad_alloc &)
	{
		// 创建失败没有待轮询的任务，清理旧结果后允许再次测试。
		Cancel();
		return false;
	}
	if(!m_pBackend)
	{
		m_Response.m_Error = true;
		m_Response.m_Notice = ETranslateNotice::INVALID_CONFIGURATION;
		m_HasResult = true;
		return false;
	}
	str_copy(m_aService, m_pBackend->Name());
	return true;
}

void CTranslateProbe::Touch()
{
	if((Pending() || HasResult()) && m_Configuration != TranslateConfigurationRevision())
		Cancel();
	m_Touched = true;
}

void CTranslateProbe::AdvanceFrame()
{
	if(!m_Touched || ((Pending() || HasResult()) && m_Configuration != TranslateConfigurationRevision()))
		Cancel();
	m_Touched = false;
	if(!m_pBackend)
		return;
	std::optional<bool> Done;
	try
	{
		Done = m_pBackend->Update(m_Response);
	}
	catch(const std::bad_alloc &)
	{
		// 与聊天队列一致，保留当前后端供后续可见帧重试；离页仍可取消。
		return;
	}
	if(!Done)
		return;
	m_Response.m_Error = !*Done;
	// 诊断只保留稳定分类和状态；服务原文不留在设置任务中。
	if(m_Response.m_Error)
		m_Response.m_Text[0] = '\0';
	m_HasResult = true;
	m_pBackend.reset();
}

void CTranslateProbe::Cancel()
{
	m_pBackend.reset();
	m_Response = {};
	m_aService[0] = '\0';
	m_HasResult = false;
	m_Touched = false;
}

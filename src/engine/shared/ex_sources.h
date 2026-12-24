#pragma once

#include <engine/shared/http_url.h>

namespace ExSources
{
inline bool Blocked(std::string_view Url)
{
	while(!Url.empty() && (Url.front() == ' ' || Url.front() == '\t'))
		Url.remove_prefix(1);
	if(Url.starts_with("//"))
		Url.remove_prefix(2);
	if(Url == "https://www.ddrace.cn/api/community/v1/textures" || Url == "https://www.ddrace.cn/data/assets-all.json")
		return false;
	constexpr std::string_view AssetBase = "https://up.muui.cn/DDNet/assets/hash/";
	if(Url.starts_with(AssetBase))
	{
		const auto File = Url.substr(AssetBase.size());
		const auto End = File.find_first_not_of("0123456789abcdefABCDEF");
		if(End >= 8 && End <= 64)
		{
			const auto Suffix = File.substr(End);
			if(Suffix == ".png" || Suffix == ".map" || Suffix == ".png!/format/webp" || Suffix == ".webp")
				return false;
		}
	}
	auto Host = HttpUrlHost(Url);
	while(!Host.empty() && Host.back() == '.')
		Host.pop_back();
	if(Host.empty())
		return true;
	for(const std::string_view Domain : {"cn", "qmclient.icu", "arghena.site", "qq.com", "kugou.com", "163.com", "baidu.com",
		    "tencentcloudapi.com", "deepseek.com", "alidns.com", "gh-proxy.org", "gh-proxy.com", "ghfast.top",
		    "ghproxy.net", "shengyan.art", "42.194.185.210", "150.241.70.188", "223.5.5.5", "223.6.6.6"})
		if(Host == Domain || (Host.size() > Domain.size() && Host.ends_with(Domain) && Host[Host.size() - Domain.size() - 1] == '.'))
			return true;
	return Url.find("wxj881027/") != std::string_view::npos;
}
}

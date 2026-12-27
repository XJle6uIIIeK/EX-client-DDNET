#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_UPDATE_MANIFEST_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_UPDATE_MANIFEST_H

#include <base/hash.h>

#include <cstddef>
#include <cstdint>
#include <string>

struct SExClientUpdateManifest
{
	char m_aVersion[32] = "";
	uint64_t m_PackageSize = 0;
	SHA256_DIGEST m_PackageSha256{};
};

struct SExClientUpdateRelease
{
	char m_aVersion[32] = "";
	char m_aPackageUrl[2048] = "";
	char m_aPackageSignatureUrl[2048] = "";
	char m_aManifestUrl[2048] = "";
	char m_aManifestSignatureUrl[2048] = "";
	char m_aSetupUrl[2048] = "";
	char m_aSetupSignatureUrl[2048] = "";
	char m_aSetupManifestUrl[2048] = "";
	char m_aSetupManifestSignatureUrl[2048] = "";
	std::string m_Notes;
	bool m_NewVersion = false;
	bool m_PackageAvailable = false;
	bool m_SevenZip = false;
	bool m_Candidate = false;
	bool HasSetup() const { return m_aSetupUrl[0] && m_aSetupSignatureUrl[0] && m_aSetupManifestUrl[0] && m_aSetupManifestSignatureUrl[0]; }
};

// 安装标记与完整 Setup 附件共同决定更新路径，旧发布保持 ZIP 回退。
// ARM64 只发布 Setup 附件，没有安装标记时也走 Setup 通道。
inline bool UseExClientSetupUpdate(bool SetupInstalled, const SExClientUpdateRelease &Release, bool PortableBuild = false, bool Arm64Build = false) { return !PortableBuild && Release.HasSetup() && (SetupInstalled || Arm64Build); }

// 发布信息与安装包能力分别解析；有效发布没有匹配附件时仍返回版本和说明。
bool ParseExClientReleaseInfo(const char *pJson, size_t JsonSize, const char *pCurrentVersion, SExClientUpdateRelease &Release, char *pError, size_t ErrorSize, bool LocalIsDevelopmentBuild = false, bool PortableBuild = false, bool Arm64Build = false, bool LocalIsCandidateBuild = false);

inline bool CanDownloadExClientRelease(const SExClientUpdateRelease &Release, bool SetupInstalled, bool PortableBuild, bool Arm64Build = false)
{
	return Release.m_NewVersion && (Release.m_PackageAvailable || UseExClientSetupUpdate(SetupInstalled, Release, PortableBuild, Arm64Build));
}

enum class EExClientUpdateAction
{
	CANCEL,
	INSTALL,
	DOWNLOAD,
	CHECK,
	RETRY,
};

enum class EExClientUpdateStatus
{
	IDLE,
	CHECKING,
	SELECTING_SOURCE,
	DOWNLOADING,
	VERIFYING,
	READY,
	INSTALLING,
	FAILED,
	AVAILABLE,
	CURRENT,
};

inline bool ShouldStartExClientUpdateCheckOnOpen(bool Attempted, bool Busy, bool Ready, bool Installing)
{
	return !Attempted && !Busy && !Ready && !Installing;
}

// 主菜单和详情共用状态优先级；传输完成不代表签名校验及安装准备完成。
inline EExClientUpdateStatus ResolveExClientUpdateStatus(bool Checking, bool Downloading, bool HasPackage, bool PackageTransferred, bool Ready, bool Installing, bool Failed, bool Fetched, bool NewVersion)
{
	if(Installing)
		return EExClientUpdateStatus::INSTALLING;
	if(Ready)
		return EExClientUpdateStatus::READY;
	if(Checking)
		return EExClientUpdateStatus::CHECKING;
	if(Downloading)
		return !HasPackage ? EExClientUpdateStatus::SELECTING_SOURCE : PackageTransferred ? EExClientUpdateStatus::VERIFYING :
												    EExClientUpdateStatus::DOWNLOADING;
	if(Failed)
		return EExClientUpdateStatus::FAILED;
	if(Fetched)
		return NewVersion ? EExClientUpdateStatus::AVAILABLE : EExClientUpdateStatus::CURRENT;
	return EExClientUpdateStatus::IDLE;
}

// 更新标题栏右侧的自动行为提示：自动检查与退出安装是两个独立开关，
// 不能笼统写成「自动更新已开启」——自动检查只查元数据，不会自动下载；
// 退出安装只处理已经下载好的更新。下载中状态优先于静态开关说明。
enum class EExClientUpdateAutoHint
{
	NONE,
	AUTO_CHECK, // 只开自动检查：后台只查版本，不下载、不安装
	INSTALL_ON_EXIT, // 只开退出安装：已下载的更新退出时自动装（当前未必有已下载更新）
	AUTO_CHECK_AND_INSTALL_ON_EXIT, // 两个开关都开
	DOWNLOADING, // 正在后台下载（手动触发也会显示，与开关无关）
};

inline EExClientUpdateAutoHint ResolveExClientUpdateAutoHint(bool AutoCheck, bool InstallOnExit, bool Downloading)
{
	if(Downloading)
		return EExClientUpdateAutoHint::DOWNLOADING;
	if(AutoCheck && InstallOnExit)
		return EExClientUpdateAutoHint::AUTO_CHECK_AND_INSTALL_ON_EXIT;
	if(AutoCheck)
		return EExClientUpdateAutoHint::AUTO_CHECK;
	if(InstallOnExit)
		return EExClientUpdateAutoHint::INSTALL_ON_EXIT;
	return EExClientUpdateAutoHint::NONE;
}

// 操作文案和点击路径共用状态，检查完成不会隐式开始下载。
inline EExClientUpdateAction ResolveExClientUpdateAction(bool Busy, bool Ready, bool Fetched, bool Failed, bool Downloadable)
{
	if(Busy)
		return EExClientUpdateAction::CANCEL;
	if(Ready)
		return EExClientUpdateAction::INSTALL;
	if(Failed)
		return EExClientUpdateAction::RETRY;
	if(Fetched && Downloadable)
		return EExClientUpdateAction::DOWNLOAD;
	return EExClientUpdateAction::CHECK;
}

bool ParseExClientUpdateManifest(const char *pJson, size_t JsonSize, const char *pCurrentVersion, SExClientUpdateManifest &Manifest, char *pError, size_t ErrorSize, bool LocalIsDevelopmentBuild = false, bool SetupPackage = false, bool PortableBuild = false, bool SevenZipPackage = false, bool Arm64Build = false, bool LocalIsCandidateBuild = false);
bool ParseExClientUpdateRelease(const char *pJson, size_t JsonSize, const char *pCurrentVersion, SExClientUpdateRelease &Release, char *pError, size_t ErrorSize, bool LocalIsDevelopmentBuild = false, bool PortableBuild = false, bool Arm64Build = false, bool LocalIsCandidateBuild = false);

#endif

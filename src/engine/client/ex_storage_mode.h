#ifndef ENGINE_CLIENT_EX_STORAGE_MODE_H
#define ENGINE_CLIENT_EX_STORAGE_MODE_H

#include <engine/storage.h>

// 构建类型决定默认存储目录和更新通道，storage.cfg 可以覆盖存储路径。
constexpr IStorage::EInitializationType ExClientStorageModeForBuild(bool Portable, bool IsolatedTest = false)
{
	return Portable ? IStorage::EInitializationType::CLIENT_PORTABLE :
			  (IsolatedTest ? IStorage::EInitializationType::CLIENT_TEST : IStorage::EInitializationType::CLIENT);
}

constexpr bool IsExClientPortableBuild()
{
#if defined(CONF_EXCLIENT_PORTABLE)
	return true;
#else
	return false;
#endif
}

constexpr IStorage::EInitializationType ExClientStorageMode()
{
#if defined(CONF_EXCLIENT_TEST_STORAGE)
	return ExClientStorageModeForBuild(false, true);
#else
	return ExClientStorageModeForBuild(IsExClientPortableBuild());
#endif
}

#endif

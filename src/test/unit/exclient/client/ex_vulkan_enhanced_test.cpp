#include <engine/client/backend/vulkan/backend_vulkan_ex_ext.h>

#include <gtest/gtest.h>

#include <string>

TEST(ExVulkanEnhanced, ModeFromConfigMapsOffAutoOn)
{
	using ex_vulkan_ext::EEnhancedMode;
	EXPECT_EQ(ex_vulkan_ext::ModeFromConfig(0), EEnhancedMode::OFF);
	EXPECT_EQ(ex_vulkan_ext::ModeFromConfig(1), EEnhancedMode::AUTO);
	EXPECT_EQ(ex_vulkan_ext::ModeFromConfig(2), EEnhancedMode::ON);
	EXPECT_EQ(ex_vulkan_ext::ModeFromConfig(-1), EEnhancedMode::OFF);
	EXPECT_EQ(ex_vulkan_ext::ModeFromConfig(99), EEnhancedMode::ON);
}

TEST(ExVulkanEnhanced, ShouldLoadSkipsWhenOffOrSessionDisabled)
{
	using ex_vulkan_ext::EEnhancedMode;
	EXPECT_FALSE(ex_vulkan_ext::ShouldLoadEnhancedPipelines(EEnhancedMode::OFF, false));
	EXPECT_TRUE(ex_vulkan_ext::ShouldLoadEnhancedPipelines(EEnhancedMode::AUTO, false));
	EXPECT_TRUE(ex_vulkan_ext::ShouldLoadEnhancedPipelines(EEnhancedMode::ON, false));
	EXPECT_FALSE(ex_vulkan_ext::ShouldLoadEnhancedPipelines(EEnhancedMode::AUTO, true));
	EXPECT_FALSE(ex_vulkan_ext::ShouldLoadEnhancedPipelines(EEnhancedMode::ON, true));
}

TEST(ExVulkanEnhanced, DeviceLostReasonOnlyWhenEnhancedActive)
{
	using ex_vulkan_ext::EDisableReason;
	using ex_vulkan_ext::EEnhancedMode;
	EXPECT_EQ(ex_vulkan_ext::ResolveDeviceLost(EEnhancedMode::AUTO, true), EDisableReason::DEVICE_LOST);
	EXPECT_EQ(ex_vulkan_ext::ResolveDeviceLost(EEnhancedMode::ON, true), EDisableReason::DEVICE_LOST);
	EXPECT_EQ(ex_vulkan_ext::ResolveDeviceLost(EEnhancedMode::AUTO, false), EDisableReason::NONE);
	EXPECT_EQ(ex_vulkan_ext::ResolveDeviceLost(EEnhancedMode::OFF, false), EDisableReason::NONE);
}

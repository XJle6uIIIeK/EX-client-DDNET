#include <game/client/components/exclient/ex_sidebar_holiday.h>

#include <gtest/gtest.h>

#include <limits>

TEST(ExSidebarHoliday, SpringFestivalIncludesEveAndEndsAfterTheSeventhDay)
{
	EXPECT_EQ(ExSidebarHoliday(2026, 2, 15), EExSidebarHoliday::NONE);
	EXPECT_EQ(ExSidebarHoliday(2026, 2, 16), EExSidebarHoliday::SPRING_FESTIVAL);
	EXPECT_EQ(ExSidebarHoliday(2026, 2, 17), EExSidebarHoliday::SPRING_FESTIVAL);
	EXPECT_EQ(ExSidebarHoliday(2026, 2, 23), EExSidebarHoliday::SPRING_FESTIVAL);
	EXPECT_EQ(ExSidebarHoliday(2026, 2, 24), EExSidebarHoliday::NONE);
}

TEST(ExSidebarHoliday, LunarDatesChangeWithTheYear)
{
	EXPECT_EQ(ExSidebarHoliday(2027, 2, 6), EExSidebarHoliday::SPRING_FESTIVAL);
	EXPECT_EQ(ExSidebarHoliday(2027, 2, 17), EExSidebarHoliday::NONE);
	EXPECT_EQ(ExSidebarHoliday(2026, 6, 19), EExSidebarHoliday::DRAGON_BOAT);
	EXPECT_EQ(ExSidebarHoliday(2027, 6, 9), EExSidebarHoliday::DRAGON_BOAT);
	EXPECT_EQ(ExSidebarHoliday(2026, 9, 25), EExSidebarHoliday::MID_AUTUMN);
	EXPECT_EQ(ExSidebarHoliday(2027, 9, 15), EExSidebarHoliday::MID_AUTUMN);
}

TEST(ExSidebarHoliday, LeapMonthDoesNotRepeatDragonBoatFestival)
{
	// 2028 年闰五月；只在正常五月初五触发。
	EXPECT_EQ(ExSidebarHoliday(2028, 5, 28), EExSidebarHoliday::DRAGON_BOAT);
	EXPECT_EQ(ExSidebarHoliday(2028, 6, 27), EExSidebarHoliday::NONE);
}

TEST(ExSidebarHoliday, QingmingFollowsSolarTermIncludingLeapYears)
{
	EXPECT_EQ(ExSidebarHoliday(2026, 4, 4), EExSidebarHoliday::QINGMING);
	EXPECT_EQ(ExSidebarHoliday(2026, 4, 6), EExSidebarHoliday::QINGMING);
	EXPECT_EQ(ExSidebarHoliday(2026, 4, 7), EExSidebarHoliday::NONE);
	EXPECT_EQ(ExSidebarHoliday(2028, 4, 4), EExSidebarHoliday::QINGMING);
	EXPECT_EQ(ExSidebarHoliday(2028, 4, 6), EExSidebarHoliday::NONE);
}

TEST(ExSidebarHoliday, MidAutumnTakesPriorityDuringNationalDayAndThenReturns)
{
	EXPECT_EQ(ExSidebarHoliday(2025, 10, 4), EExSidebarHoliday::NATIONAL_DAY);
	EXPECT_EQ(ExSidebarHoliday(2025, 10, 5), EExSidebarHoliday::MID_AUTUMN);
	EXPECT_EQ(ExSidebarHoliday(2025, 10, 7), EExSidebarHoliday::MID_AUTUMN);
	EXPECT_EQ(ExSidebarHoliday(2025, 10, 8), EExSidebarHoliday::NONE);
	EXPECT_EQ(ExSidebarHoliday(2031, 10, 2), EExSidebarHoliday::MID_AUTUMN);
	EXPECT_EQ(ExSidebarHoliday(2031, 10, 3), EExSidebarHoliday::NATIONAL_DAY);
}

TEST(ExSidebarHoliday, LabourAndNationalDayUseTheirOwnDateWindows)
{
	EXPECT_EQ(ExSidebarHoliday(2026, 5, 1), EExSidebarHoliday::LABOUR_DAY);
	EXPECT_EQ(ExSidebarHoliday(2026, 5, 5), EExSidebarHoliday::LABOUR_DAY);
	EXPECT_EQ(ExSidebarHoliday(2026, 5, 6), EExSidebarHoliday::NONE);
	EXPECT_EQ(ExSidebarHoliday(2026, 10, 1), EExSidebarHoliday::NATIONAL_DAY);
	EXPECT_EQ(ExSidebarHoliday(2026, 10, 7), EExSidebarHoliday::NATIONAL_DAY);
	EXPECT_EQ(ExSidebarHoliday(2026, 10, 8), EExSidebarHoliday::NONE);
}

TEST(ExSidebarHoliday, HalloweenAndChristmasEndWithoutSpillingIntoTheNextMonth)
{
	EXPECT_EQ(ExSidebarHoliday(2026, 10, 23), EExSidebarHoliday::NONE);
	EXPECT_EQ(ExSidebarHoliday(2026, 10, 24), EExSidebarHoliday::HALLOWEEN);
	EXPECT_EQ(ExSidebarHoliday(2026, 10, 31), EExSidebarHoliday::HALLOWEEN);
	EXPECT_EQ(ExSidebarHoliday(2026, 11, 1), EExSidebarHoliday::NONE);
	EXPECT_EQ(ExSidebarHoliday(2026, 12, 19), EExSidebarHoliday::NONE);
	EXPECT_EQ(ExSidebarHoliday(2026, 12, 20), EExSidebarHoliday::CHRISTMAS);
	EXPECT_EQ(ExSidebarHoliday(2026, 12, 26), EExSidebarHoliday::CHRISTMAS);
	EXPECT_EQ(ExSidebarHoliday(2026, 12, 27), EExSidebarHoliday::NONE);
	EXPECT_EQ(ExSidebarHoliday(2027, 1, 1), EExSidebarHoliday::NONE);
}

TEST(ExSidebarHoliday, InvalidDatesDoNotActivateDecorations)
{
	for(const auto Date : {vec3(2026, 2, 29), vec3(2026, 4, 31), vec3(2026, 10, 32), vec3(2026, 0, 1), vec3(2026, 13, 1), vec3(2026, 5, 0), vec3(0, 5, 1)})
		EXPECT_EQ(ExSidebarHoliday(static_cast<int>(Date.x), static_cast<int>(Date.y), static_cast<int>(Date.z)), EExSidebarHoliday::NONE);
}

TEST(ExSidebarHoliday, UnsupportedCalendarYearsKeepFixedHolidaysWithoutInventingLunarDates)
{
	EXPECT_EQ(ExSidebarHoliday(2101, 2, 17), EExSidebarHoliday::NONE);
	EXPECT_EQ(ExSidebarHoliday(2101, 5, 1), EExSidebarHoliday::LABOUR_DAY);
	EXPECT_EQ(ExSidebarHoliday(2101, 10, 31), EExSidebarHoliday::HALLOWEEN);
	EXPECT_EQ(ExSidebarHoliday(2101, 12, 25), EExSidebarHoliday::CHRISTMAS);
}

TEST(ExSidebarHoliday, ParticlesStayWithinTheSideTracks)
{
	for(const auto Holiday : {EExSidebarHoliday::SPRING_FESTIVAL, EExSidebarHoliday::QINGMING, EExSidebarHoliday::LABOUR_DAY, EExSidebarHoliday::DRAGON_BOAT, EExSidebarHoliday::MID_AUTUMN, EExSidebarHoliday::NATIONAL_DAY, EExSidebarHoliday::HALLOWEEN, EExSidebarHoliday::CHRISTMAS})
		for(const double Time : {0.0, 1.0, 11.999, 1000000000.0})
			for(int Index = 0; Index < EX_SIDEBAR_HOLIDAY_PARTICLES; ++Index)
			{
				SCOPED_TRACE(::testing::Message() << static_cast<int>(Holiday) << ":" << Time << ":" << Index);
				const auto Particle = ExSidebarHolidayParticle(Holiday, Index, Time);
				EXPECT_TRUE(Particle.m_Position.x < 0.1f || Particle.m_Position.x > 0.9f);
				EXPECT_GE(Particle.m_Position.y, 0.06f);
				EXPECT_LE(Particle.m_Position.y, 0.94f);
				EXPECT_GT(Particle.m_Alpha, 0.0f);
				EXPECT_LE(Particle.m_Alpha, 1.0f);
			}
}

TEST(ExSidebarHoliday, ParticleAnimationRepeatsContinuouslyWithoutAccumulatedState)
{
	for(int Index = 0; Index < EX_SIDEBAR_HOLIDAY_PARTICLES; ++Index)
	{
		const auto First = ExSidebarHolidayParticle(EExSidebarHoliday::HALLOWEEN, Index, 0.25);
		const auto Later = ExSidebarHolidayParticle(EExSidebarHoliday::HALLOWEEN, Index, 12000000.25);
		EXPECT_EQ(First.m_Position, Later.m_Position);
		EXPECT_FLOAT_EQ(First.m_Alpha, Later.m_Alpha);
	}
}

TEST(ExSidebarHoliday, InvalidAnimationTimeKeepsAVisibleFiniteDecoration)
{
	const auto Result = ExSidebarHolidayParticle(EExSidebarHoliday::CHRISTMAS, 0, std::numeric_limits<double>::quiet_NaN());
	EXPECT_GE(Result.m_Position.y, 0.0f);
	EXPECT_LE(Result.m_Position.y, 1.0f);
	EXPECT_GT(Result.m_Alpha, 0.0f);
}

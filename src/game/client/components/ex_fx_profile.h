#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace ExFx
{
	enum EEvent
	{
		Freeze,
		Thaw,
		Death,
		Spawn,
		Teleport,
		Pause,
		Spectate,
		Jump,
		Land,
		Hammer,
		Finish,
		Hook,
		Attach,
		Retract,
		HookTrail,
		Tension,
		Gun,
		Shotgun,
		Grenade,
		Rifle,
		Ninja,
		Projectile,
		Beam,
		Explosion,
		Wall,
		Swing,
		Shell,
		Switch,
		Shadow,
		Orbit,
		Steps,
		Ambient,
		DummyKill,
		Gesture,
		Count
	};
	enum EStyle
	{
		Bolt,
		Pulse,
		Plasma,
		Tracer,
		Fire,
		Wave,
		Portal,
		Void,
		Scan,
		Ice,
		Crown,
		Smoke,
		Shard,
		Pixel,
		Wings,
		Confetti,
		Star,
		Heart,
		Petal,
		Gem,
		Spark,
		Styles
	};
	struct SSetting
	{
		int m_Style;
		unsigned m_From, m_To;
		int m_Size, m_Rate, m_Time, m_Alpha, m_Glow, m_Share;
	};
	using TProfile = std::array<SSetting, Count>;
	inline bool Linear(int Id)
	{
		return Id == Hook || Id == Retract || Id == HookTrail || Id == Tension || Id == Projectile || Id == Beam;
	}
	inline TProfile Defaults()
	{
		constexpr int aStyles[Count] = {Ice, Shard, Pixel, Wave, Portal, Scan, Smoke, Wings, Wave, Shard, Confetti,
			Bolt, Wave, Pulse, Tracer, Pulse, Shard, Shard, Pixel, Star, Shard, Tracer, Plasma, Void, Shard, Wave, Confetti, Spark,
			Scan, Gem, Smoke, Petal, Crown, Heart};
		TProfile Result{};
		for(int i = 0; i < Count; ++i)
		{
			Result[i] = {aStyles[i], 0x92ffcf, 0xb6ff86, 100, 80, 55, 85, 35, 1};
			if(i == Orbit || i == Ambient || i == Tension || i == HookTrail || i == Shadow || i == Steps)
				Result[i].m_Rate = 0;
			if(i >= Gun && i <= Ninja)
				Result[i].m_Time = 16;
		}
		return Result;
	}
	inline TProfile Local = Defaults();
	inline int Enabled = 0, Share = 0, Filter = 0;

	// Fixed-width, versioned wire format. No shader source or console text is accepted.
	inline std::string Encode(const TProfile &Profile, bool Public = false)
	{
		std::string Data = "FX1";
		for(const auto &S : Profile)
		{
			auto Byte = [&](unsigned Value) { Data.push_back(static_cast<char>(Value & 255)); };
			Byte(S.m_Style);
			for(unsigned Color : {S.m_From, S.m_To})
				for(int Shift : {16, 8, 0})
					Byte(Color >> Shift);
			Byte(S.m_Size);
			Byte(Public && !S.m_Share ? 0 : S.m_Rate);
			Byte(S.m_Time);
			Byte(S.m_Alpha);
			Byte(S.m_Glow);
			Byte(S.m_Share);
		}
		return Data;
	}
	inline bool Decode(std::string_view Data, TProfile &Out)
	{
		if(Data.size() != 3 + Count * 13 || Data.substr(0, 3) != "FX1")
			return false;
		TProfile Result{};
		size_t Index = 3;
		auto Byte = [&]() -> int { return static_cast<unsigned char>(Data[Index++]); };
		for(int i = 0; i < Count; ++i)
		{
			auto &S = Result[i];
			S.m_Style = Byte();
			for(auto *pColor : {&S.m_From, &S.m_To})
				for(int k = 0; k < 3; ++k)
					*pColor = (*pColor << 8) | Byte();
			S.m_Size = Byte();
			S.m_Rate = Byte();
			S.m_Time = Byte();
			S.m_Alpha = Byte();
			S.m_Glow = Byte();
			S.m_Share = Byte();
			if(S.m_Style >= Styles || ((S.m_Style < Wave) != Linear(i)) ||
				S.m_Size < 25 || S.m_Size > 200 || S.m_Rate > 100 || S.m_Time < 10 || S.m_Time > 200 ||
				S.m_Alpha > 100 || S.m_Glow > 100 || S.m_Share > 1)
				return false;
		}
		Out = Result;
		return true;
	}
	inline std::string Export()
	{
		constexpr const char *pDigits = "0123456789abcdef";
		std::string Code;
		for(unsigned char C : Encode(Local))
		{
			Code += pDigits[C >> 4];
			Code += pDigits[C & 15];
		}
		return Code;
	}
	inline bool Import(std::string_view Code)
	{
		if(Code.size() != 2 * (3 + Count * 13))
			return false;
		std::string Data;
		int Value = 0;
		int Index = 0;
		for(char C : Code)
		{
			int Digit = C >= '0' && C <= '9' ? C - '0' : C >= 'a' && C <= 'f' ? C - 'a' + 10 :
											    -1;
			if(Digit < 0)
				return false;
			Value = (Value << 4) | Digit;
			if(++Index % 2 == 0)
			{
				Data.push_back(static_cast<char>(Value));
				Value = 0;
			}
		}
		return Decode(Data, Local);
	}
}

#pragma once

#include <engine/shared/ex_peers.h>
#include <SDL3/SDL.h>
#include <opus.h>
#include <engine/shared/config.h>
#include <algorithm>
#include <cstdlib>
#include <map>
#include <memory>

namespace ExPeers
{
// A 20 ms mono frame. SDL performs device conversion and mixes the speakers.
class CVoice
{
	static constexpr int RATE = 24000, SAMPLES = RATE / 50;
	static constexpr SDL_AudioSpec SPEC{SDL_AUDIO_S16, 1, RATE};
	using Stream = std::unique_ptr<SDL_AudioStream, decltype(&SDL_DestroyAudioStream)>;
	struct CSpeaker
	{
		Stream m_Output{nullptr, SDL_DestroyAudioStream};
		std::unique_ptr<OpusDecoder, decltype(&opus_decoder_destroy)> m_Decoder{nullptr, opus_decoder_destroy};
	};
	std::map<Id, CSpeaker> m_Speakers;
	Stream m_Input{nullptr, SDL_DestroyAudioStream};
	std::unique_ptr<OpusEncoder, decltype(&opus_encoder_destroy)> m_Encoder{nullptr, opus_encoder_destroy};
	bool m_Attempted = false;

public:
	void Stop()
	{
		m_Input.reset();
		m_Encoder.reset();
		m_Attempted = false;
	}
	void Clear()
	{
		Stop();
		m_Speakers.clear();
	}
	void Remove(Id User) { m_Speakers.erase(User); }

	template<typename F>
	void Capture(bool Active, F SendFrame)
	{
		if(!Active)
		{
			Stop();
			return;
		}
		if(!m_Attempted)
		{
			m_Attempted = true;
			int Error;
			m_Encoder.reset(opus_encoder_create(RATE, 1, OPUS_APPLICATION_VOIP, &Error));
			if(!m_Encoder)
				return;
			m_Input.reset(SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_RECORDING, &SPEC, nullptr, nullptr));
			if(!m_Input || !SDL_ResumeAudioStreamDevice(m_Input.get()))
				m_Input.reset();
		}
		if(!m_Input)
			return;
		opus_encoder_ctl(m_Encoder.get(), OPUS_SET_BITRATE(g_Config.m_ExVoiceBitrate * 1000));
		opus_int16 aSamples[SAMPLES];
		if(SDL_GetAudioStreamAvailable(m_Input.get()) > 10 * (int)sizeof(aSamples))
			SDL_ClearAudioStream(m_Input.get());
		for(int i = 0; i < 5 && SDL_GetAudioStreamAvailable(m_Input.get()) >= (int)sizeof(aSamples); ++i)
		{
			if(SDL_GetAudioStreamData(m_Input.get(), aSamples, sizeof(aSamples)) != sizeof(aSamples))
				break;
			int Peak = 0;
			for(auto &Sample : aSamples)
			{
				Sample = static_cast<opus_int16>(std::clamp(Sample * g_Config.m_ExVoiceGain / 100, -32768, 32767));
				Peak = std::max(Peak, std::abs(static_cast<int>(Sample)));
			}
			if(Peak == 0 || Peak * 100 < g_Config.m_ExVoiceGate * 32767)
				continue;
			uint8_t aBuffer[1000];
			const int Length = opus_encode(m_Encoder.get(), aSamples, SAMPLES, aBuffer, sizeof(aBuffer));
			if(Length > 1)
				SendFrame(aBuffer, Length);
		}
	}

	void Play(Id User, const uint8_t *pBytes, int Size, float Gain)
	{
		if(Size < 2 || Size > 1000 || Gain <= 0.0f || opus_packet_get_nb_samples(pBytes, Size, RATE) != SAMPLES)
			return;
		auto &Speaker = m_Speakers[User];
		if(!Speaker.m_Decoder)
		{
			int Error;
			Speaker.m_Decoder.reset(opus_decoder_create(RATE, 1, &Error));
			if(!Speaker.m_Decoder)
				return;
		}
		opus_int16 aSamples[SAMPLES];
		if(opus_decode(Speaker.m_Decoder.get(), pBytes, Size, aSamples, SAMPLES, 0) != SAMPLES)
			return;
		if(!Speaker.m_Output)
		{
			Speaker.m_Output.reset(SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &SPEC, nullptr, nullptr));
			if(!Speaker.m_Output || !SDL_ResumeAudioStreamDevice(Speaker.m_Output.get()))
			{
				Speaker.m_Output.reset();
				return;
			}
		}
		auto *pOutput = Speaker.m_Output.get();
		if(SDL_GetAudioStreamQueued(pOutput) > 8 * (int)sizeof(aSamples))
			SDL_ClearAudioStream(pOutput);
		SDL_SetAudioStreamGain(pOutput, Gain);
		SDL_PutAudioStreamData(pOutput, aSamples, sizeof(aSamples));
	}
};
inline CVoice Voice;
}

/*!
 * @brief	音源クラス。
 */
#include "k2EngineLowPreCompile.h"
#include "SoundEngine.h"
#include "SoundSource.h"

namespace nsK2EngineLow {

	SoundSource::SoundSource()
	{
		memset(m_emitterAzimuths, 0, sizeof(m_emitterAzimuths));
		memset(m_matrixCoefficients, 0, sizeof(m_matrixCoefficients));
	}
	SoundSource::~SoundSource()
	{
		Release();
	}
	void SoundSource::InitCommon()
	{
		m_dspSettings.SrcChannelCount = INPUTCHANNELS;
		m_dspSettings.DstChannelCount = g_soundEngine->GetNumChannel();
		m_dspSettings.pMatrixCoefficients = m_matrixCoefficients;
		m_dspSettings.pDelayTimes = nullptr;
		m_dspSettings.DopplerFactor = 1.0f;
		m_dspSettings.LPFDirectCoefficient = 0.82142854f;
		m_dspSettings.LPFReverbCoefficient = 0.75f;
		m_dspSettings.ReverbLevel = 0.69114286f;
		m_dspSettings.EmitterToListenerAngle = 0.0f;
		m_dspSettings.EmitterToListenerDistance = 10.0f;
		m_dspSettings.EmitterVelocityComponent = 0.0f;
		m_dspSettings.ListenerVelocityComponent = 0.0f;
	}

	void SoundSource::Init(const int number, bool is3DSound)
	{
		/* 再利用で Init し直すとき、既存のソースボイスを破棄してリークを防ぐ。*/
		ReleaseVoice();

		m_waveFile = g_soundEngine->GetWaveFileBank().FindWaveFile(number);
		if (!m_waveFile) {
			//TODO ここにエラーメッセージ。

			return;
		}
		//サウンドボイスソースを作成。
		m_sourceVoice = g_soundEngine->CreateXAudio2SourceVoice(m_waveFile.get(), is3DSound);
		if (m_sourceVoice == nullptr) {
			return;
		}
		if (is3DSound) {
			g_soundEngine->Add3DSoundSource(this);
		}
		InitCommon();

		m_is3DSound = is3DSound;
		m_isAvailable = true;
	}

	void SoundSource::Play(bool isLoop)
	{
		Play(isLoop, 0.0f);
	}

	void SoundSource::Play(bool isLoop, float startSecond)
	{
		if (m_isAvailable == false) {
			return;
		}
		if (!m_isPlaying) {
			// 始める位置をサンプルの数にする（曲の長さを超えないように）。
			const WAVEFORMATEX* format = m_waveFile->GetFormat();
			m_startSecond = 0.0f;
			m_playBeginSample = 0;
			if (format != nullptr && format->nSamplesPerSec > 0 && format->nBlockAlign > 0 && startSecond > 0.0f) {
				const unsigned int totalSamples = m_waveFile->GetSize() / format->nBlockAlign;
				const unsigned int begin = static_cast<unsigned int>(startSecond * format->nSamplesPerSec);
				if (begin < totalSamples) {
					m_playBeginSample = begin;
					m_startSecond = static_cast<float>(begin) / static_cast<float>(format->nSamplesPerSec);
				}
			}
		}
		if (m_isPlaying) {
			//再生中のものを再開する。
			m_sourceVoice->Start(0);
		}
		else {
			m_sourceVoice->FlushSourceBuffers();
			m_sourceVoice->Start(0);
			Play(m_waveFile->GetReadBuffer(), m_waveFile->GetSize());
			m_isPlaying = true;
		}
		m_isLoop = isLoop;
	}

	void SoundSource::ReleaseVoice()
	{
		if (m_sourceVoice != nullptr) {
			m_sourceVoice->Stop();
			m_sourceVoice->DestroyVoice();
			m_sourceVoice = nullptr;
		}
		m_isPlaying = false;
		m_isAvailable = false;
		Remove3DSound();
	}

	void SoundSource::Release()
	{
		/* GO 破棄（DeleteGO）は所有側へ委ね、ここではボイスと3D登録の解放だけに徹する。*/
		ReleaseVoice();
	}
	void SoundSource::Play(char* buff, unsigned int bufferSize)
	{
		XAUDIO2_BUFFER buffer = { 0 };
		buffer.pAudioData = (BYTE*)buff;
		buffer.Flags = XAUDIO2_END_OF_STREAM;  // tell the source voice not to expect any data after this buffer
		buffer.AudioBytes = bufferSize;
		buffer.PlayBegin = m_playBeginSample;	// 途中から再生するときの始まり（サンプル）。0 なら頭から
		if (m_sourceVoice != nullptr && bufferSize > 0) {
			//再生開始。
			if (FAILED(m_sourceVoice->SubmitSourceBuffer(&buffer))) {
				Release();
				//TK_LOG("Failed m_sourceVoice->SubmitSourceBuffer");
				return;
			}

		}
	}

	void SoundSource::Remove3DSound()
	{
		if (m_is3DSound) {
			g_soundEngine->Remove3DSoundSource(this);
			m_is3DSound = false;
		}
	}
	void SoundSource::UpdateOnMemory()
	{
		if (!m_isPlaying) {
			return;
		}
		XAUDIO2_VOICE_STATE state;
		m_sourceVoice->GetState(&state);
		if (state.BuffersQueued <= 0) {
			m_isPlaying = false;
			if (m_isLoop) {
				//ループ。
				Play(m_isLoop);
			}
			else {
				/*
				 * Available を落とすと PlaySE 再利用ができず、
				 * 撃つたびに CreateSourceVoice して固まる。
				 */
				Remove3DSound();
			}
		}
	}
	void SoundSource::Update()
	{
		if (m_isAvailable == false) {
			return;
		}
		//オンメモリ再生中の更新処理。
		UpdateOnMemory();
		if (m_is3DSound == true) {
			//音源の移動速度を更新。
			m_velocity.Subtract(m_position, m_lastFramePosition);
			//TODO 1.0f/60.0fのところをフレーム時間に変更する。
			m_velocity.Div(g_gameTime->GetFrameDeltaTime());
			m_lastFramePosition = m_position;
		}

	}
}
/**
 * SoundManager.cpp
 * サウンド管理
 * 必要なサウンドファイルを読み込んだり再生したりなど管理する
 */
#include "stdafx.h"
#include "src/Sound/SoundManager.h"


namespace nsApp {

	namespace
	{
		constexpr int SOUND_GO_PRIORITY = 0;		//SoundSource生成時の優先度
		constexpr size_t STEAL_INDEX_STEP = 1;		//全枠再生中時の巡回増分
		constexpr const char* GO_NAME_BGM = "bgm";	//BGM用SoundSourceのオブジェクト名
		constexpr const char* GO_NAME_SE = "se";	//SE用SoundSourceのオブジェクト名
	}

	SoundManager* SoundManager::instance_ = nullptr;


	SoundManager::SoundManager()
	{
		//スロット配列と上書き巡回位置を初期化
		seSlots_.fill(SeSlot{});
		nextStealIndex_ = INITIAL_STEAL_INDEX;

		//サウンド波形をバンクへ事前登録
		for (int i = 0; i < ARRAYSIZE(soundInformation); ++i)
			g_soundEngine->ResistWaveFileBank(i, soundInformation[i].assetPath.c_str());
	}


	SoundManager::~SoundManager()
	{
		//SoundSourceはGameObjectManager所有のため、終了時の二重解放を避けて参照だけ手放す
		seSlots_.fill(SeSlot{});
		bgm_ = nullptr;
	}


	void SoundManager::DestroyInstance()
	{
		//未生成なら何もしない
		if (instance_ == nullptr)
			return;

		//シングルトンインスタンスを破棄
		delete instance_;
		instance_ = nullptr;
	}


	void SoundManager::Update()
	{
		//固定12枠の再利用プール運用のため、毎フレームの破棄走査は不要
	}


	void SoundManager::PlayBGM(const int kind)
	{
		//未生成なら作り、既存があれば止めてから差し替える
		if (bgm_ == nullptr)
			bgm_ = NewGO<SoundSource>(SOUND_GO_PRIORITY, GO_NAME_BGM);
		else
			bgm_->Stop();

		//指定BGMを初期化してループ再生する
		bgm_->Init(kind);
		bgm_->Play(true);
	}


	void SoundManager::StopBGM()
	{
		//BGM未生成なら何もしない
		if (bgm_ == nullptr)
			return;

		//再生中のBGMを停止
		bgm_->Stop();
	}


	SoundManager::SeSlot* SoundManager::FindSameKindIdleSlot(int kind, bool is3D)
	{
		//全スロットから同種・同3D設定で停止中の枠を探す
		for (SeSlot& slot : seSlots_)
		{
			//未生成または再生中の枠はスキップ
			if (slot.source_ == nullptr || slot.source_->IsPlaying())
				continue;

			//種別と3D設定が一致した枠を再利用候補として返す
			if (slot.kind_ == kind && slot.is3D_ == is3D)
				return &slot;
		}
		return nullptr;
	}


	SoundManager::SeSlot* SoundManager::AcquireSeSlot()
	{
		//未使用の空き枠があれば新規生成して埋める
		for (SeSlot& slot : seSlots_)
		{
			if (slot.source_ != nullptr)
				continue;

			slot.source_ = NewGO<SoundSource>(SOUND_GO_PRIORITY, GO_NAME_SE);
			return &slot;
		}

		//再生終了済みの枠があれば再利用する
		for (SeSlot& slot : seSlots_)
		{
			if (slot.source_ != nullptr && !slot.source_->IsPlaying())
				return &slot;
		}

		//全枠再生中なら巡回順で1枠を停止して奪う
		SeSlot& slot = seSlots_[nextStealIndex_];
		nextStealIndex_ = (nextStealIndex_ + STEAL_INDEX_STEP) % MAX_SE_VOICES;
		if (slot.source_ != nullptr)
			slot.source_->Stop();

		return &slot;
	}


	SoundHandle SoundManager::PlayOnSlot(SeSlot& slot, int kind, bool isLoop, bool is3D, bool needsInit)
	{
		//音源が未生成なら無効ハンドルを返す
		if (slot.source_ == nullptr)
			return INVALID_SOUND_HANDLE;

		//新しいユニークハンドルを払い出す
		slot.handle_ = soundHandleCount_++;

		//必要時のみ音源種別と3D設定を初期化し直す
		if (needsInit)
		{
			slot.kind_ = kind;
			slot.is3D_ = is3D;
			slot.source_->Init(kind, is3D);
		}

		//SEを再生してハンドルを返す
		slot.source_->Play(isLoop);
		return slot.handle_;
	}


	SoundHandle SoundManager::PlaySE(const int kind, const bool isLoop, const bool is3D)
	{
		//ハンドル上限に達していたら再生しない
		if (soundHandleCount_ == INVALID_SOUND_HANDLE)
		{
			K2_ASSERT(false, "サウンドの再生が多いです。\n");
			return INVALID_SOUND_HANDLE;
		}

		//同種・停止済みの枠があればボイスを作り直さずに再生する
		if (SeSlot* reuseSlot = FindSameKindIdleSlot(kind, is3D))
			return PlayOnSlot(*reuseSlot, kind, isLoop, is3D, false);

		//無ければ空き枠・別種停止枠・巡回上書きの順で確保して再生する
		return PlayOnSlot(*AcquireSeSlot(), kind, isLoop, is3D, true);
	}


	void SoundManager::StopSE(const SoundHandle handle)
	{
		auto* se = FindSE(handle);
		if (se == nullptr) {
			return;
		}
		se->Stop();
	}


	/******************************************************************************/


	SoundManagerObject::SoundManagerObject()
	{
	}


	SoundManagerObject::~SoundManagerObject()
	{
		SoundManager::DestroyInstance();
	}


	bool SoundManagerObject::Start()
	{
		SoundManager::CreateInstance();

		return true;
	}


	void SoundManagerObject::Update()
	{
		SoundManager::Get().Update();
	}
}

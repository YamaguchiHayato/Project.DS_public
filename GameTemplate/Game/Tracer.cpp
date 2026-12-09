#include "stdafx.h"
#include "Tracer.h"

namespace
{
	/*
	 * VolumePointLight を射程いっぱいに伸ばすと GPU が止まり、乱射がカクつく。
	 * 通常メッシュの球を細長くして線にする。
	 */
	constexpr const char* TRACER_MODEL_PATH = "Assets/modelData/zombie/Bite/vomit_sphere.tkm"; //! トレーサー用モデルパス。
	constexpr float TRACER_THICKNESS = 2.0f;				//! 通常時の太さ。
	constexpr float TRACER_THICKNESS_AWAKENED = 2.8f;		//! 解放時の太さ。
	constexpr float TRACER_LIFE_TIME = 0.035f;				//! 通常の表示時間(秒)。
	constexpr float TRACER_LIFE_TIME_AWAKENED = 0.05f;		//! 解放時の表示時間(秒)。
	constexpr float TRACER_MIN_LENGTH = 0.001f;				//! これ未満は描かない。
	constexpr float TRACER_MAX_LENGTH = 120.0f;				//! 見た目の長さ上限。
	constexpr int TRACER_POOL_MAX = 8;						//! 同時トレーサー上限。
	constexpr const char* GO_NAME_TRACER = "tracer";		//! トレーサーのオブジェクト名。
	constexpr float TRACER_SPAWN_MIN_INTERVAL = 0.045f;		//! 連射時の見た目間引き間隔(秒)。

	nsApp::nsWeapon::Tracer* aTracerPool[TRACER_POOL_MAX] = {}; //! トレーサーの再利用プール。
	int iTracerPoolCount = 0;									//! 生成済みのトレーサー数。
	int iOverwriteCursor = 0;									//! 全枠使用中時に上書きする添字。
	float fLastTracerSpawnTime = -1.0f;							//! 直前のトレーサー表示時刻(秒)。
}


namespace nsApp
{
	namespace nsWeapon
	{
		bool Tracer::Start()
		{
			/* モデルは初回だけ読む。以後は Setup / ApplyTransform だけ。*/
			if (!bIsModelReady_)
			{
				stModel_.Init(TRACER_MODEL_PATH, nullptr, 0, enModelUpAxisY);
				bIsModelReady_ = true;
			}

			/* 初期姿勢を反映して表示を有効化する。*/
			ApplyTransform();
			bIsActive_ = true;
			return true;
		}			


		void Tracer::Update()
		{
			/* プール待機中は何もしない。*/
			if (!bIsActive_)
				return;

			/* 表示時間が尽きたら非アクティブへ戻す（DeleteGO しない）。*/
			fLifeTimer_ -= g_gameTime->GetFrameDeltaTime();
			if (fLifeTimer_ <= 0.0f)
				bIsActive_ = false;
		}


		void Tracer::Render(RenderContext& rc)
		{
			/* プール待機中は描かない。*/
			if (!bIsActive_)
				return;

			/* モデルを描画する。*/
			stModel_.Draw(rc);
		}


		void Tracer::Setup(const Vector3& vStart, const Vector3& vEnd, bool bAwakened)
		{
			/* 始点・終点・解放状態を設定して、モデルの変形を反映する。*/
			vStart_ = vStart;
			vEnd_ = vEnd;
			bAwakened_ = bAwakened;

			/* Start 済みならすぐ変形を載せ、寿命を入れ直して再表示する。*/
			if (bIsModelReady_)
			{
				ApplyTransform();
				bIsActive_ = true;
			}
		}


		void Tracer::ApplyTransform()
		{
			/* 始点→終点のベクトルから、長さと向きと中点を求める。*/
			Vector3 vDiff = vEnd_ - vStart_;
			float fLength = sqrtf(vDiff.x * vDiff.x + vDiff.y * vDiff.y + vDiff.z * vDiff.z);

			/* 長さが極端に短ければ非表示にして終える。*/
			if (fLength < TRACER_MIN_LENGTH)
			{
				bIsActive_ = false;
				fLifeTimer_ = 0.0f;
				stModel_.SetScale(Vector3::Zero);
				stModel_.Update();
				return;
			}

			/* 長すぎると描画コストが跳ねるので見た目だけ短くする。*/
			if (fLength > TRACER_MAX_LENGTH)
			{
				vDiff *= TRACER_MAX_LENGTH / fLength;
				fLength = TRACER_MAX_LENGTH;
			}

			/* 進行方向を正規化する。*/
			Vector3 vDir = vDiff;
			vDir.Normalize();

			/* 始点と終点の中点へモデルを配置する。*/
			const Vector3 vVisualEnd = vStart_ + vDiff;
			Vector3 vMid = vStart_ + vVisualEnd;
			vMid *= 0.5f;
			stModel_.SetPosition(vMid);

			/* 水平ヨーと上下ピッチから向き回転を組み立てて適用する。*/
			Quaternion qRotation;
			qRotation.SetRotationY(atan2f(vDir.x, vDir.z));
			{
				float fSin = vDir.y;
				if (fSin > 1.0f) fSin = 1.0f;
				else if (fSin < -1.0f) fSin = -1.0f;
				qRotation.AddRotationX(-asinf(fSin));
			}
			stModel_.SetRotation(qRotation);

			/* 解放状態に応じた太さ・リムライト・寿命を適用してモデルを更新する。*/
			const float fThickness = bAwakened_ ? TRACER_THICKNESS_AWAKENED : TRACER_THICKNESS;
			stModel_.SetScale(Vector3(fThickness, fThickness, fLength));
			if (bAwakened_)
				stModel_.SetRimLight(1.9f, 1.6f, Vector3(0.68f, 0.32f, 1.0f));
			else
				stModel_.SetRimLight(0.85f, 1.4f, Vector3(1.0f, 0.85f, 0.35f));
			stModel_.Update();
			fLifeTimer_ = bAwakened_ ? TRACER_LIFE_TIME_AWAKENED : TRACER_LIFE_TIME;
		}


		void Tracer::Spawn(const Vector3& vStart, const Vector3& vEnd, bool bAwakened)
		{
			/* 乱射では見た目の線を間引き、同時描画を抑える。*/
			const float fNow = g_gameTime->GetTotalTime();
			if (fLastTracerSpawnTime >= 0.0f && (fNow - fLastTracerSpawnTime) < TRACER_SPAWN_MIN_INTERVAL)
				return;
			fLastTracerSpawnTime = fNow;

			/* 空きスロットがあれば再利用する。*/
			for (int i = 0; i < iTracerPoolCount; ++i)
			{
				Tracer* pTracer = aTracerPool[i];
				if (pTracer == nullptr || pTracer->IsActive())
					continue;

				pTracer->Setup(vStart, vEnd, bAwakened);
				return;
			}

			/* 上限に達していればリング順で既存枠を上書きする。*/
			if (iTracerPoolCount >= TRACER_POOL_MAX)
			{
				Tracer* pOverwrite = aTracerPool[iOverwriteCursor];
				iOverwriteCursor = (iOverwriteCursor + 1) % TRACER_POOL_MAX;
				if (pOverwrite != nullptr)
					pOverwrite->Setup(vStart, vEnd, bAwakened);
				return;
			}

			/* 未満なら新規生成してプールへ登録する。*/
			Tracer* pNew = NewGO<Tracer>(0, GO_NAME_TRACER);
			aTracerPool[iTracerPoolCount] = pNew;
			++iTracerPoolCount;
			pNew->Setup(vStart, vEnd, bAwakened);
		}


		void Tracer::ClearPool()
		{
			/* 生成済みの全トレーサーを破棄して配列を空にする。*/
			for (int i = 0; i < iTracerPoolCount; ++i)
			{
				/* 既に破棄済みの枠は nullptr なので、DeleteGO しない。*/
				if (aTracerPool[i] != nullptr)
				{
					DeleteGO(aTracerPool[i]);
					aTracerPool[i] = nullptr;
				}
			}

			/* プール管理用のカウンタと時刻を初期化する。*/
			iTracerPoolCount = 0;
			iOverwriteCursor = 0;
			fLastTracerSpawnTime = -1.0f;
		}
	}
}

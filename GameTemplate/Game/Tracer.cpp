#include "stdafx.h"
#include "Tracer.h"

namespace
{
	const char* sTracerModelPath_ = "Assets/modelData/preset/VolumePointLight.tkm";	//! トレーサーのモデル(仮の球を細長く伸ばして線にする)。
	const float fTracerThickness_ = 3.0f;	//! トレーサーの太さ。
	const float fTracerLifeTime_ = 0.05f;	//! 表示時間(秒)。一瞬だけ見せる。
	constexpr int iTracerPoolMax_ = 32;		//! 同時に持てるトレーサー上限。
	constexpr const char* sTracerGoName_ = "tracer";	//! ゲームオブジェクト名。

	nsApp::nsWeapon::Tracer* aTracerPool_[iTracerPoolMax_] = {};	//! 再利用用スロット。
	int iTracerPoolCount_ = 0;	//! プールに登録済みの数。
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
				stModel_.Init(sTracerModelPath_, nullptr, 0, enModelUpAxisY);
				bIsModelReady_ = true;
			}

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
			if (!bIsActive_)
				return;

			stModel_.Draw(rc);
		}


		void Tracer::Setup(const Vector3& vStart, const Vector3& vEnd, bool bAwakened)
		{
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
			const float fLength = sqrtf(vDiff.x * vDiff.x + vDiff.y * vDiff.y + vDiff.z * vDiff.z);

			Vector3 vDir = vDiff;
			vDir.Normalize();

			Vector3 vMid = vStart_ + vEnd_;
			vMid *= 0.5f;

			/* 中点に置き、モデルのローカル Z 軸を射線方向へ向ける。*/
			stModel_.SetPosition(vMid);

			Quaternion qRotation;
			qRotation.SetRotationY(atan2f(vDir.x, vDir.z));
			{
				float fSin = vDir.y;
				if (fSin > 1.0f) fSin = 1.0f;
				else if (fSin < -1.0f) fSin = -1.0f;
				qRotation.AddRotationX(-asinf(fSin));
			}
			stModel_.SetRotation(qRotation);

			const float thickness = bAwakened_ ? fTracerThickness_ * 1.6f : fTracerThickness_;
			stModel_.SetScale(Vector3(thickness, thickness, fLength));
			if (bAwakened_)
				stModel_.SetRimLight(1.9f, 1.6f, Vector3(0.68f, 0.32f, 1.0f));
			else
				stModel_.SetRimLight(0.0f, 1.0f, Vector3::Zero);
			stModel_.Update();

			fLifeTimer_ = bAwakened_ ? 0.075f : fTracerLifeTime_;
		}


		void Tracer::Spawn(const Vector3& vStart, const Vector3& vEnd, bool bAwakened)
		{
			/* 空きスロットを再利用する。*/
			for (int i = 0; i < iTracerPoolCount_; ++i)
			{
				Tracer* pTracer = aTracerPool_[i];
				if (pTracer == nullptr || pTracer->IsActive())
					continue;

				pTracer->Setup(vStart, vEnd, bAwakened);
				return;
			}

			/* 上限なら最も古いアクティブを上書きする。*/
			if (iTracerPoolCount_ >= iTracerPoolMax_)
			{
				Tracer* pOldest = aTracerPool_[0];
				if (pOldest != nullptr)
					pOldest->Setup(vStart, vEnd, bAwakened);
				return;
			}

			/* 新規。NewGO 後に Setup（Start はエンジン側のタイミングで、モデル Init は1回）。*/
			Tracer* pNew = NewGO<Tracer>(0, sTracerGoName_);
			aTracerPool_[iTracerPoolCount_] = pNew;
			++iTracerPoolCount_;
			pNew->Setup(vStart, vEnd, bAwakened);
		}


		void Tracer::ClearPool()
		{
			for (int i = 0; i < iTracerPoolCount_; ++i)
			{
				if (aTracerPool_[i] != nullptr)
				{
					DeleteGO(aTracerPool_[i]);
					aTracerPool_[i] = nullptr;
				}
			}
			iTracerPoolCount_ = 0;
		}
	}
}

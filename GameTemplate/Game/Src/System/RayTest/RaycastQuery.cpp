#include "stdafx.h"
#include "RaycastQuery.h"

namespace
{
	struct StaticRayResult : btCollisionWorld::ClosestRayResultCallback
	{
		using ClosestRayResultCallback::ClosestRayResultCallback;

		//! 衝突応答のある静的コライダーだけをレイの候補にする。
		bool needsCollision(btBroadphaseProxy* proxy) const override
		{
			const auto* object = static_cast<const btCollisionObject*>(proxy->m_clientObject); // 静的で衝突応答のある物体かを照合する候補。
			const bool bSolidStatic = object->isStaticObject() && object->hasContactResponse(); // 壁や床としてレイを止める物体か。
			return bSolidStatic && ClosestRayResultCallback::needsCollision(proxy);
		}
	};
}

namespace nsApp
{
	namespace nsSystem
	{
		RaycastHit RaycastQuery::Trace(const Vector3& vFrom, const Vector3& vTo) const
		{
			/* レイキャストを実施する。*/
			RaycastHit stHit;

			/* レイキャストを実施する。*/
			stHit.bHit_ = nsK2EngineLow::PhysicsWorld::GetInstance()->RayTest(vFrom, vTo, stHit.vHitPos_);

			/* ヒットした場合は距離を計算する。*/
			if (stHit.bHit_)
				stHit.fDistance_ = (stHit.vHitPos_ - vFrom).Length();

			/* 結果を返す。*/
			return stHit;
		}

		RaycastHit RaycastQuery::TraceStatic(const Vector3& vFrom, const Vector3& vTo) const
		{
			const btVector3 from(vFrom.x, vFrom.y, vFrom.z); // 物理ワールドで使うレイの始点。
			const btVector3 to(vTo.x, vTo.y, vTo.z); // 物理ワールドで使うレイの終点。
			StaticRayResult result(from, to); // 最も近い静的コライダーの衝突結果。
			nsK2EngineLow::PhysicsWorld::GetInstance()->GetDynamicWorld()->rayTest(from, to, result);
			if (!result.hasHit())
				return {};

			const Vector3 point{result.m_hitPointWorld.x(), result.m_hitPointWorld.y(), result.m_hitPointWorld.z()}; // ワールド空間での衝突点。
			return {true, point, (point - vFrom).Length()};
		}
	}
}

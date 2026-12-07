#include "stdafx.h"
#include "RaycastQuery.h"

namespace
{
	struct StaticRayResult : btCollisionWorld::ClosestRayResultCallback
	{
		using ClosestRayResultCallback::ClosestRayResultCallback;

		bool needsCollision(btBroadphaseProxy* proxy) const override
		{
			const auto* object = static_cast<const btCollisionObject*>(proxy->m_clientObject);
			return object->isStaticObject() && object->hasContactResponse() &&
				ClosestRayResultCallback::needsCollision(proxy);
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
			const btVector3 from(vFrom.x, vFrom.y, vFrom.z);
			const btVector3 to(vTo.x, vTo.y, vTo.z);
			StaticRayResult result(from, to);
			nsK2EngineLow::PhysicsWorld::GetInstance()->GetDynamicWorld()->rayTest(from, to, result);
			if (!result.hasHit())
				return {};

			const Vector3 point{result.m_hitPointWorld.x(), result.m_hitPointWorld.y(), result.m_hitPointWorld.z()};
			return {true, point, (point - vFrom).Length()};
		}
	}
}

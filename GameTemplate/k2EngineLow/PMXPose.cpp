#include "k2EngineLowPreCompile.h"
#include "PMXPose.h"
#include "pmxLoader.h"
#include "VPDLoader.h"

using namespace DirectX;
using namespace nsK2EngineLow;

namespace
{
    const float GRANT_WEIGHT_EPSILON = 0.0001f; // PMXRender::ApplyGrant と同じく、これ以下の付与率は無視する

    /// 回転か移動の付与を受けるボーンか（付与のフラグが無いボーンは付与親の番号が入っていない）
    bool HasGrant(const PMXBone& bone, size_t boneCount)
    {
        if ((bone.boneFlag & (PMXBoneFlags::RotGrant | PMXBoneFlags::MoveGrant)) == 0) return false;
        return bone.grantParentIndex >= 0 && bone.grantParentIndex < (int)boneCount
            && bone.grantWeight > GRANT_WEIGHT_EPSILON;
    }

    /// pmxLoader と同じく、全角の「ＩＫ」を半角へそろえる（VPD は全角で書かれている）
    std::string NormalizeBoneName(std::string name)
    {
        const char* pairs[][2] = { { u8"ＩＫ", "IK" }, { u8"Ｉ", "I" }, { u8"Ｋ", "K" } };
        for (const auto& pair : pairs) {
            const std::string from = pair[0];
            size_t pos = 0;
            while ((pos = name.find(from, pos)) != std::string::npos) {
                name.replace(pos, from.size(), pair[1]);
                pos += strlen(pair[1]);
            }
        }
        return name;
    }
}

void PMXPose::Init(const PMXModel& model)
{
    m_model = &model;
    const size_t count = model.bones.size();
    m_localRotation.assign(count, XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f));
    m_localTranslation.assign(count, XMFLOAT3(0.0f, 0.0f, 0.0f));
    m_effectiveRotation.assign(count, XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f));
    m_effectiveTranslation.assign(count, XMFLOAT3(0.0f, 0.0f, 0.0f));
    m_globalRotation.assign(count, XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f));
    m_globalPosition.assign(count, XMFLOAT3(0.0f, 0.0f, 0.0f));
    Update();
}

void PMXPose::Reset()
{
    for (auto& q : m_localRotation) q = XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f);
    for (auto& t : m_localTranslation) t = XMFLOAT3(0.0f, 0.0f, 0.0f);
}

void PMXPose::Blend(const VPDLoader& vpd, float rate)
{
    if (!m_model || rate <= 0.0f) return;
    if (rate > 1.0f) rate = 1.0f;

    // VPD に書かれているかどうかを控える（書かれていないボーンは基準姿勢へ寄せる）
    std::vector<char> written(m_localRotation.size(), 0);
    for (const VPDBonePose& pose : vpd.GetBones()) {
        const int bone = FindBone(pose.name);
        if (bone < 0) continue;
        written[bone] = 1;
        XMVECTOR from = XMLoadFloat4(&m_localRotation[bone]);
        XMVECTOR to = XMQuaternionNormalize(XMLoadFloat4(&pose.rotation));
        XMStoreFloat4(&m_localRotation[bone], XMQuaternionNormalize(XMQuaternionSlerp(from, to, rate)));
        XMVECTOR t0 = XMLoadFloat3(&m_localTranslation[bone]);
        XMVECTOR t1 = XMLoadFloat3(&pose.position);
        XMStoreFloat3(&m_localTranslation[bone], XMVectorLerp(t0, t1, rate));
    }
    for (size_t bone = 0; bone < written.size(); ++bone) {
        if (written[bone]) continue;
        XMVECTOR from = XMLoadFloat4(&m_localRotation[bone]);
        XMStoreFloat4(&m_localRotation[bone], XMQuaternionNormalize(XMQuaternionSlerp(from, XMQuaternionIdentity(), rate)));
        XMVECTOR t0 = XMLoadFloat3(&m_localTranslation[bone]);
        XMStoreFloat3(&m_localTranslation[bone], XMVectorLerp(t0, XMVectorZero(), rate));
    }
}

void PMXPose::Update()
{
    if (!m_model) return;
    const auto& bones = m_model->bones;
    const auto& order = m_model->sortedBoneIndices;
    const bool useSort = !order.empty();
    const size_t count = bones.size();

    // 付与（PMXRender::ApplyGrant と同じ）。親→子の順に、付与元の付与後の値を使う
    m_effectiveRotation = m_localRotation;
    m_effectiveTranslation = m_localTranslation;
    for (size_t k = 0; k < count; ++k) {
        const int i = useSort ? order[k] : (int)k;
        const PMXBone& bone = bones[i];
        if (!HasGrant(bone, count)) continue;
        const int source = bone.grantParentIndex;
        if (!bone.isTranslationGrant) {
            XMVECTOR grant = XMQuaternionSlerp(XMQuaternionIdentity(), XMLoadFloat4(&m_effectiveRotation[source]), bone.grantWeight);
            XMVECTOR self = XMLoadFloat4(&m_effectiveRotation[i]);
            XMStoreFloat4(&m_effectiveRotation[i], XMQuaternionNormalize(XMQuaternionMultiply(grant, self)));
        }
        else {
            XMVECTOR add = XMLoadFloat3(&m_effectiveTranslation[source]) * bone.grantWeight;
            XMStoreFloat3(&m_effectiveTranslation[i], XMLoadFloat3(&m_effectiveTranslation[i]) + add);
        }
    }

    // ローカル → グローバル（PMXRender::BuildGlobals と同じ）
    for (size_t k = 0; k < count; ++k) {
        const int i = useSort ? order[k] : (int)k;
        const PMXBone& bone = bones[i];
        XMVECTOR q = XMQuaternionNormalize(XMLoadFloat4(&m_effectiveRotation[i]));
        XMVECTOR offset = XMVectorSet(
            bone.localOffset.x + m_effectiveTranslation[i].x,
            bone.localOffset.y + m_effectiveTranslation[i].y,
            bone.localOffset.z + m_effectiveTranslation[i].z, 0.0f);
        if (bone.parentIndex >= 0 && bone.parentIndex < (int)count) {
            XMVECTOR parentRotation = XMLoadFloat4(&m_globalRotation[bone.parentIndex]);
            XMVECTOR parentPosition = XMLoadFloat3(&m_globalPosition[bone.parentIndex]);
            XMStoreFloat3(&m_globalPosition[i], parentPosition + XMVector3Rotate(offset, parentRotation));
            XMStoreFloat4(&m_globalRotation[i], XMQuaternionNormalize(XMQuaternionMultiply(q, parentRotation)));
        }
        else {
            XMStoreFloat3(&m_globalPosition[i], offset);
            XMStoreFloat4(&m_globalRotation[i], q);
        }
    }
}

int PMXPose::FindBone(const std::string& utf8Name) const
{
    if (!m_model) return -1;
    auto it = m_model->boneIndexByName.find(NormalizeBoneName(utf8Name));
    return it == m_model->boneIndexByName.end() ? -1 : it->second;
}

XMFLOAT3 PMXPose::GetRestPosition(int bone) const
{
    const auto& p = m_model->bones[bone].position;
    return XMFLOAT3(p.x, p.y, p.z);
}

void PMXPose::SetGlobalRotation(int bone, const XMFLOAT4& rotation)
{
    if (!m_model || bone < 0 || bone >= (int)m_localRotation.size()) return;
    const PMXBone& b = m_model->bones[bone];

    // グローバル = ローカル(付与後) のあとに親のグローバル → ローカル(付与後) = グローバル のあとに 親の逆
    XMVECTOR parentRotation = XMQuaternionIdentity();
    if (b.parentIndex >= 0 && b.parentIndex < (int)m_globalRotation.size()) {
        parentRotation = XMLoadFloat4(&m_globalRotation[b.parentIndex]);
    }
    XMVECTOR effective = XMQuaternionMultiply(XMLoadFloat4(&rotation), XMQuaternionInverse(parentRotation));

    // 回転の付与を受けるボーンなら、付与ぶんを外したものが自身の回転
    if (HasGrant(b, m_localRotation.size()) && !b.isTranslationGrant) {
        XMVECTOR grant = XMQuaternionSlerp(XMQuaternionIdentity(), XMLoadFloat4(&m_effectiveRotation[b.grantParentIndex]), b.grantWeight);
        effective = XMQuaternionMultiply(XMQuaternionInverse(grant), effective);
    }
    XMStoreFloat4(&m_localRotation[bone], XMQuaternionNormalize(effective));
    Update();
}
